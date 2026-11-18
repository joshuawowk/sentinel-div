# Sentinel DIV — companion link protocol

How `apps/div` (Tab5/ESP32-P4) talks to the JanOS ESP32-C5 companion radio board. The
reverse-engineered JanOS side is summarised here; the authority is JanOS's own
`docs/command-manual.md` and source.

## Transport

- A hardware UART, **115200 8N1**, no flow control.
- Default pins: the Tab5 **Grove** port, **TX = GPIO53, RX = GPIO54** (TX→companion RX,
  RX←companion TX). These are the pins MonsterC5 uses for the C5.
- Pins, baud and UART peripheral are run-time **settings** so the header can be re-wired
  without a rebuild:

  | setting | default (Kconfig) | meaning |
  |---|---|---|
  | `comp_uart` | 1 | P4 UART peripheral number (0 is the console) |
  | `comp_tx` | 53 | Tab5 TX GPIO → companion console RX |
  | `comp_rx` | 54 | Tab5 RX GPIO ← companion console TX |
  | `comp_baud` | 115200 | console baud |

  Set them like any Sentinel setting (console `cfg`, or `sentinel/div.ini` on the SD card).
- A 64 KiB PSRAM-backed RX ring absorbs bursts (file transfers, dense scan output).

JanOS's console is an `esp_console` line REPL on its UART0. Its USB-Serial-JTAG console is
disabled in that build, so the Tab5 drives UART0 directly (over the Grove wires or a USB
serial bridge, per the setting).

## Wire format

- **Commands**: one line, terminated with `\r\n`.
- **Replies**: line-based text, no global framing. Three idioms coexist:
  - human lines (`SUCCESS: ...`, a bare `>` prompt);
  - **token lines** `[TOKEN] key=val key=val ...` (and terminator lines like `[ZIG] END`);
  - the failure marker `Command returned non-zero error code: 0x1 (ERROR)`.
- The REPL (linenoise) echoes input and may emit ANSI escapes; the parser strips them.

### Parser (`janos_proto.c`, host-tested)

- `janos_parse_line()` classifies a line as `[TOKEN]` (token + `key=val` remainder) or text.
- `janos_kv()` / `janos_kv_int()` pull a whole-key value from a remainder (hex via base 0).
- `janos_linebuf_feed()` splits a byte stream into lines, stripping `\r`, ANSI CSI/escape
  sequences and other control bytes; it truncates (and flags) an over-long line but still
  delivers it once.
- `janos_is_error_line()` / `janos_is_busy_line()` recognise the failure marker and the
  radio-lease `"code":"busy"` refusal.

Scan results that are CSV (e.g. `scan_networks`) are shown as text in the log; richer parsed
views are a per-screen concern.

## Command lifecycle

- Synchronous commands print and return.
- Background ops (scanners, sniffers, attacks, jammers) run until stopped:
  - **`stop`** — Wi-Fi / nRF24 / BLE / 802.15.4 ops;
  - **`subghz_stop`** — CC1101 ops.
  A tool screen sends the right stop when it closes (and on its Stop button).
- **Radio ownership.** JanOS admits one mutating radio command at a time. On a refusal:
  ```
  [WFACTL1] {"v":1,"type":"error","command":"console","code":"busy","reason":"radio_lease"}
  Command returned non-zero error code: 0x1 (ERROR)
  ```
  a tool surfaces it (the line is amber) and marks itself stopped so the user can Re-run; it
  does not auto-retry in a loop and never reboots. Status/read commands are always admitted.
- The CC1101 and nRF24 share a swappable header (one present at a time, auto-detected at
  companion boot). `radio` reports which is active; `init_nrf24` probes the nRF24.

## On-device UI mapping

Most tools use the shared **logview** screen: it runs the command(s), streams reply lines
into a scrolling on-screen log (token lines highlighted, errors red, busy amber), and sends
the stop command on exit. Spectrum/scan tools can additionally feed the `waterfall` widget.
The full ESP32-DIV → JanOS mapping is in [design.md](design.md).

## Console commands (headless testing)

Over the Sentinel console (`sappctl.py`, USB or network), without the screen:

- `comp <words...>` — send a line to the companion and print its reply lines for ~1.5 s.
- `complink` — show the link (UART/pins/baud) and whether the companion has been heard from.

These read the UART directly and are meant for use when no on-screen tool owns it (the home
screen has no reader), e.g. `sappctl.py -n sentinel-div.local --password "$PW" comp version`.
