# Sentinel DIV

`apps/div` — cifertech's **ESP32-DIV** wireless multitool, ported to the M5Stack Tab5 under
Sentinel Bootloader. The Tab5 is the on-screen UI; the radios run on a **JanOS ESP32-C5**
companion board reached over a UART console.

> Dual-use security-research / education tool. Use only on networks, devices and spectrum you
> own or are authorized to test. The transmit features are region-regulated.

- [design.md](design.md) — architecture, the reliability rationale for the companion split,
  and the full ESP32-DIV → JanOS feature reconstruction ledger.
- [protocol.md](protocol.md) — the UART `[TOKEN]` console protocol, settings, the parser, and
  the `comp` / `complink` console commands for headless testing.
- [testing.md](testing.md) — how to build, host-test the parser, and exercise it on a Tab5
  with a JanOS companion.

Reverse-engineered from ESP32-DIV's source and shipped binary (`~/Repos/_examples/esp32`) and
from JanOS (`~/Repos/JanOS`); see the ledger in [design.md](design.md).
