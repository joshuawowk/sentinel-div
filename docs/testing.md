# Sentinel DIV — testing

## Host (no hardware)

The companion protocol parser is pure C and is unit-tested on the PC under ASan/UBSan:

```bash
cmake -S tests/host -B build/host
cmake --build build/host
ctest --test-dir build/host -R test_janos_proto --output-on-failure
```

`tests/host/test_janos_proto.c` covers line classification (`[TOKEN]` vs text), `key=val`
extraction (whole-key, truncation, hex ints), the error/busy markers, and the line splitter
(CRLF, chunk boundaries, ANSI-escape stripping, overflow).

## Target build

```bash
source ~/esp/esp-idf-v5.4.1/export.sh
cd apps/div
idf.py build            # -> build/sentinel-div.bin  (~1.3 MB)
```

## Verified on hardware (2026-11-18)

Installed through Sentinel on the shared Tab5 with a JanOS 1.7.6 companion on a CH343 bridge
(USB-A). End-to-end:

```
complink     -> link: USB-CDC 1a86:55d3 itf=1 @115200
comp version -> JanOS version: 1.7.6
comp radio   -> [RADIO_STATUS] active=none   (no CC1101/nRF24 module socketed)
comp ping    -> pong
```

App installs, boots, runs stably, console + Return-to-Sentinel + launcher work. Two traps the
bring-up surfaced, both fixed and documented here and in the sdkconfig: the Tab5's USB-A VBUS
is gated off by default (power it via `board_set_usb_a_5v`), and
`CONFIG_USB_HOST_ENABLE_ENUM_FILTER_CALLBACK` must stay off (with no filter set it rejects
every device at enumeration).

## Presence heartbeat fix (2026-11-20)

The home grid and About page always showed "No companion — attach the C5" even with a working
companion: `comp version`/`comp ping` answered and tools ran, but `complink` reported
`present: no (last rx 4294967295 ms ago)`. Cause: `janos_present()` needs an RX byte within
4 s, JanOS only speaks when spoken to, and the home/About screens have no reader — so nothing
ever refreshed the last-RX timestamp. The documented `ping`/`pong` presence probe had never
been implemented. Fixed by a 1 Hz idle heartbeat in `janos.c` that pings and reads the reply
when no screen reader owns the stream; the three RX consumers now share one RX arbiter.
Verified on the bench (JanOS 1.7.6 over USB-A CDC, bridge `1a86:55d3`): on a fresh boot, with
no manual command issued, `complink` reports `present: yes (last rx ~350 ms ago)` and the home
footer shows "✓ Companion linked" in green.

## On a Tab5 (with a JanOS companion)

The Tab5 and a JanOS ESP32-C5 are a shared bench; coordinate device-lock turns with the
other sessions before any flashing or console I/O. Install and smoke-test through Sentinel:

```bash
tools/devrun.py apps/div/build/sentinel-div.bin "Sentinel DIV" -- \
    bash -c 'tools/sappctl.py wait 20 && tools/sappctl.py info && tools/sappctl.py launcher'
```

### Exercising the companion headlessly

With the companion's USB-serial bridge (CH343, 1A86:55D3) on the Tab5's USB-A port — the
default `comp_link=usb` — use the console passthrough; no screen interaction needed:

```bash
PW=... # the app password (shown on screen / `password` on a USB console)
tools/sappctl.py -n sentinel-div.local --password "$PW" complink      # link + presence
tools/sappctl.py -n sentinel-div.local --password "$PW" comp version  # companion version
tools/sappctl.py -n sentinel-div.local --password "$PW" comp radio    # active radio header
tools/sappctl.py -n sentinel-div.local --password "$PW" comp ping      # expect pong
```

If `complink` shows the companion is not present: confirm the USB-serial bridge is on the
Tab5's USB-A port (the device log should show `vid=0x1A86 pid=0x55D3`), that the C5 is powered
and running JanOS, and that `comp_link` is `usb` (default). For a companion wired to a
hardware UART instead, set `cfg comp_link uart` (Grove TX53/RX54 by default) and restart.

### On-screen

Tap a category → a tool. Most tools open a live-output log: the companion's reply lines
stream in (token lines highlighted, errors red, a radio-lease "busy" amber). Stop pauses the
op; Back (or the keyboard **Esc**) leaves the screen and stops the op. The home screen's
footer shows companion-link status; "Return to launcher" goes back to Sentinel.

### What needs what

- Wi-Fi / BLE tools: the C5's own radio — no extra module.
- Sub-GHz tools: a CC1101 on the companion's swappable header.
- 2.4 GHz / nRF24 tools: an nRF24L01+ on the header (one of CC1101/nRF24 at a time).
- GPS tools: a GPS module on the companion.
- IR and RFID/NFC: not available (see [design.md](design.md)).
