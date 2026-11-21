# Sentinel DIV — design

`apps/div` ports [cifertech's **ESP32-DIV**](https://github.com/cifertech/ESP32-DIV) — an
open-source multi-band wireless research multitool (Wi-Fi, BLE, 2.4 GHz/nRF24, Sub-GHz,
IR, RFID, GPS) — to the M5Stack Tab5 running under Sentinel Bootloader.

> Dual-use security-research / education tool. Use only on networks, devices and spectrum
> you own or are authorized to test. The transmit features (deauth, beacon/BLE spam,
> jammers, brute force) are region-regulated.

This document is the reverse-engineering-grounded design. ESP32-DIV was reconstructed from
its source (`~/Repos/_examples/esp32/ESP32-DIV`) and shipped binary; the companion-radio
protocol from JanOS (`~/Repos/JanOS/ESP32C5`). The per-feature reconstruction ledger is at
the end.

## The platform gap, and the decision

ESP32-DIV is a monolithic Arduino firmware for an **ESP32-S3** with every radio bolted
directly to that one chip: the on-chip Wi-Fi/BLE radio for the Wi-Fi and BLE tools, and
external **nRF24L01+** (2.4 GHz), **CC1101** (Sub-GHz), **IR** LED/receiver, **PN532**
(RFID/NFC) and **Neo-6M** (GPS) modules on shared SPI/UART. Its UI is a 240×320 TFT_eSPI
screen with XPT2046 touch and PCF8574 buttons.

The Tab5 is an **ESP32-P4** with **no radio of its own**. Its only wireless is an on-board
**ESP32-C6** reached over esp_hosted (SDIO), and that is a managed, shared resource: it is
the Tab5's network uplink, and raw 802.11 injection / promiscuous capture over the
esp_hosted link is unproven and at-risk. The P4 also has none of ESP32-DIV's bolt-on
modules.

What the fleet *does* have is **JanOS** — a mature ESP-IDF firmware for an **ESP32-C5**
"swappable radio header" board that already implements almost the entire ESP32-DIV feature
set on a dedicated radio: the full Wi-Fi attack/monitor suite on the C5's own radio (true
monitor mode and injection), plus CC1101 Sub-GHz, nRF24 2.4 GHz, native-BLE and 802.15.4
tools. JanOS exposes every capability as an `esp_console` command and answers with
`[TOKEN] key=val` lines. A Tab5 UI host driving a C5 this way is a proven pattern
(MonsterC5-Tab5).

**Decision: `apps/div` is a Sentinel-native LVGL UI host that drives a JanOS ESP32-C5
companion over a UART console for every wireless tool.** The Tab5's own C6 is used only for
the app's management plane (network console, mDNS), never for the tools.

Rationale, against the user's stated priority of *performance and reliability*:

- **Reliability.** The C5 drives its radios natively — real monitor/inject for Wi-Fi, real
  SPI for CC1101/nRF24. This sidesteps the single biggest unknown (esp_hosted raw inject),
  which the RE of ESP32-DIV flagged as the feature class most likely to be blocked.
- **Faithfulness.** JanOS already implements the ESP32-DIV tools, so the port is a faithful
  reproduction of the menu and behaviour, not a reimplementation of radio stacks.
- **One surface.** A single UART link with one line protocol, rather than two radio
  backends (C6 for Wi-Fi + C5 for the rest) to arbitrate and two code paths to maintain.
- **Sentinel fit.** The C6 stays free for the Sentinel console/web the other apps use, so
  the tool never fights the uplink for the radio.

The alternative — Wi-Fi/BLE native on the C6, only Sub-GHz/nRF24 on the C5 — was rejected:
it buys a little scan latency at the cost of the esp_hosted-inject gamble and a split,
harder-to-test architecture.

## Hardware and transport

```
 ┌───────────────────────┐  USB-A host CDC-ACM   ┌───────────────┐  UART0   ┌───────────────┐
 │  M5Stack Tab5 (P4)     │  (to a USB-serial     │ USB-serial    │ 115200   │ JanOS (C5)    │
 │  apps/div — LVGL UI    │   bridge, e.g. CH343) │ bridge        │ 8N1      │ esp_console   │
 │  Sentinel app          │ ────────────────────▶ │ 1A86:55D3     │ ───────▶ │ CC1101/nRF24/ │
 │  C6 = mgmt plane only  │ ◀──────────────────── │ (on USB-A)    │ ◀─────── │ BLE/Wi-Fi/802 │
 └───────────────────────┘   [TOKEN] key=val      └───────────────┘          └───────────────┘
```

- **Link (default): USB-A host CDC-ACM.** The companion's USB-serial bridge (a CH343,
  `1A86:55D3`) plugs into the Tab5's USB-A port; JanOS's console (UART0) is bridged to it.
  `janos_usb.c` installs the USB host (via `iot_usbh_cdc`), finds the CDC data interface, and
  — because the bridge powers up at 9600 — sends CDC `SET_LINE_CODING` 115200 8N1 on the comm
  interface. The bulk-IN transfer is pinned to one 64-byte max packet (a CH343's endpoint),
  since ESP-IDF rejects an IN transfer that is not a whole number of packets. This matches
  M5MonsterC5's proven USB path.
- **Link (fallback): a hardware UART.** `comp_link=uart` uses a Tab5 UART instead (Grove
  TX=GPIO53/RX=GPIO54 by default, 115200), for a companion wired to the header rather than
  over USB. Pins/baud/UART are run-time settings (`comp_tx`/`comp_rx`/`comp_baud`/`comp_uart`).
- The transport is chosen at start from the `comp_link` setting (`usb` default, or `uart`);
  both sit behind one facade (`janos.c`), so screens and the parser are transport-agnostic.
- **Presence.** JanOS never speaks unprompted, so a background heartbeat (`janos.c`) pings
  the companion once a second whenever the RX stream is idle and reads the `pong`; the home
  grid and About page show "Companion linked" while a reply has been heard within the last
  few seconds (`janos_present()`), and "attach the C5" otherwise. The heartbeat stands down
  while a tool screen's reader owns the stream — that reader's own traffic keeps presence
  fresh — and all three RX consumers (screen reader, heartbeat, console `comp`) take turns on
  one RX arbiter so none steals another's bytes.
- **Framing.** Plain newline (`\r\n`) terminated commands; replies are line-based text.
  `janos_proto.c` (host-tested) classifies each line into a `[TOKEN]` machine line (token +
  `key=val` payload) or human text, strips the REPL's echo/ANSI, and recognises the
  `Command returned non-zero error code` failure marker and the radio-lease `"code":"busy"`
  refusal.
- **Radio ownership.** JanOS arbitrates its own radios. Two rules the host obeys: (1) issue
  one mutating radio command at a time; on a `busy`/`radio_lease` refusal a tool surfaces it
  (the line is amber) and marks itself stopped so the user can Re-run — it never auto-retries
  in a loop and never reboots. (2) Background ops are stopped with `stop` (Wi-Fi, nRF24, BLE,
  802.15.4) or `subghz_stop` (CC1101). A screen always stops its op on exit.

## UI

The menu reproduces ESP32-DIV's structure: a home grid of eight categories, each opening a
submenu of tools; selecting a tool opens a full-screen page. Palette and widgets follow the
repo's other apps (GitHub-dark, LVGL 9, Montserrat fonts).

Framework (`ui_div.*`, `screen.*`, `waterfall.*`):

- **Screen lifecycle.** Each tool page is a `div_screen_t` with `open`/`cleanup` and a title.
  `cleanup()` runs at the top of `open()` too, so re-entry is safe; it stops the companion op
  and poll-joins the page's reader task before deleting LVGL objects.
- **Concurrency.** Byte→line reading runs on a background FreeRTOS task; it parses lines and
  writes shared state under a `portMUX` with `volatile` dirty flags. An `lv_timer` on the UI
  thread is the *only* code that touches LVGL: it reads the flags and repaints. (This is the
  MonsterC5 idiom; it is the correct answer to LVGL not being thread-safe, and avoids holding
  the LVGL lock from the reader.)
- **Every screen has a way out** — a visible Back button *and* the keyboard Esc key (HID
  usage 0x29) — per the standing rule; the home screen's "Return to launcher" erases otadata
  and restarts into Sentinel.
- **Spectrum/waterfall** tools use a PSRAM RGB565 scrolling `lv_canvas` widget fed from the
  UI timer (no `lv_chart` in the build).

## Reconstruction ledger — ESP32-DIV feature → JanOS command → status

Status: **ported** (a JanOS command implements it and this app drives it), **adapted** (works
but differs from DIV — noted), **unavailable** (no companion support / no hardware; shown in
the UI as unavailable rather than hidden, so the map to ESP32-DIV stays legible).

### Wi-Fi  (DIV: on-chip Wi-Fi → JanOS: C5 native radio)
| ESP32-DIV | JanOS command | Status |
|---|---|---|
| Packet Monitor | `packet_monitor <ch>` / `start_pcap` | ported |
| Wi-Fi Scanner | `scan_networks` → `show_scan_results` | ported |
| Beacon Spammer | `start_beacon_spam` / `start_beacon_spam_ssids` | ported |
| Deauth Attack | `start_deauth` (+ `select_networks`) | ported |
| Deauth Detector | `deauth_detector` | ported |
| Captive Portal | `start_portal` / `start_admin_portal` | ported |
| Probe Flood | part of `start_blackout` / beacon tooling | adapted |
| Hidden SSID Revealer | `inspect_network` + scan | adapted |
| WPS Scanner | `wps status` / `jwps` / `scan_networks` WPS flags | adapted |
| ARP Scanner | `wifi_connect` → `list_hosts` | ported |
| Karma Attack | `start_karma` | ported |

### Bluetooth  (DIV: NimBLE on-chip, except the nRF24 jammer)
| ESP32-DIV | JanOS command | Status |
|---|---|---|
| BLE Scanner | `scan_bt` | ported |
| BLE Sniffer | `scan_bt` (+ `start_antisurveillance`) | adapted (no Classic BT on C5) |
| BLE Spoofer / Sour Apple | `ble_spam apple\|…` / `start_blespam` | ported |
| AirTag Sniffer / Skimmer Detect | `ble_detect` / `scan_airtag` | ported |
| AirTag Spoofer | `ble_spam` family | adapted |
| BLE Jammer | `start_jammer24 ble\|ble-adv\|bt` (nRF24) | ported |
| BLE Rubber Ducky | — | unavailable (use `apps/evilduck`) |

### 2.4 GHz / nRF24
| ESP32-DIV | JanOS command | Status |
|---|---|---|
| 2.4 GHz Scanner / Spectrum | `init_nrf24` + `nrf_scan [lo hi]` | ported (waterfall) |
| Protokill | `start_jammer24 wifi\|bt\|zigbee\|drone\|all` | ported |
| ESB Sniffer | `nrf_esb_scan` | ported |
| ESB Replay | `nrf_esb_replay` | ported |
| MouseJack Scan | folded into `nrf_esb_scan` fingerprint | adapted |
| MouseJack Inject | `nrf_mj_inject <addr> <ch> <text>` / `… last` | ported |

### Sub-GHz / CC1101
| ESP32-DIV | JanOS command | Status |
|---|---|---|
| Replay Attack | `subghz_rx` + `subghz_save` → `subghz_tx <idx> mem\|sd` | ported |
| Sub-GHz Jammer | `subghz_jam` / `subghz_jam_sweep` / `subghz_jam_keyfob` | ported |
| De Bruijn / Brute | `subghz_brute <proto> [bits= reps=]` | ported |
| Jamming Detector | `subghz_jamdet [freq]` | ported |
| Saved Profiles | `subghz_list` / `subghz_rename` / `subghz_delete` | ported |
| (bonus) Spectrum, Weather, TX presets | `subghz_spectrum`, `subghz_weather`, `subghz_tx <preset>` | ported |

### More (IR / RFID / GPS) and Tools / About
| ESP32-DIV | JanOS command | Status |
|---|---|---|
| IR (replay / profiles / universal) | — | unavailable (no IR on JanOS) |
| RFID / NFC | — | unavailable (declared infeasible on the C5 header; no PN532) |
| GPS wardriver / sat scanner | `start_wardrive*`, `start_gps_raw`, `gps_set` | adapted (needs GPS module on the C5) |
| Tools: Serial Monitor | a raw console passthrough to the companion | ported |
| Tools: SD File Manager | `list_sd` / `send_file` (companion SD) | adapted |
| Tools: Firmware Update / Touch Calibrate | Sentinel handles updates; `rot`/touch via board | adapted |
| About | app + companion `version` | ported |

Unavailable tools are shown with an explanation rather than removed, so the port remains a
faithful map of ESP32-DIV and the companion can grow into them later (IR especially is on
JanOS's backlog).

## Testing

- **Host.** `tests/host/test_janos_proto.c` covers the line classifier, `key=val`
  extraction and the echo/ANSI/CRLF line splitter under ASan/UBSan.
- **Device.** `tools/devrun.py` installs the build through Sentinel under the shared device
  lock and drives the console; with a JanOS companion on the Grove UART the tool commands are
  exercised end-to-end. Device runs are coordinated with the other bench sessions.

## Build and size

ESP-IDF v5.4.1, target esp32p4. `set(COMPONENTS main)` keeps the KVM capture components out.
No TinyUSB/USB-HID (USB-C stays the console). The image must fit Sentinel's free pool; CI
reports the size.
