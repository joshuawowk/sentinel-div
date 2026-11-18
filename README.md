# Sentinel DIV

cifertech's [**ESP32-DIV**](https://github.com/cifertech/ESP32-DIV) wireless multitool
(Wi-Fi, BLE, 2.4 GHz, Sub-GHz), ported to the M5Stack Tab5 running under
[Sentinel Bootloader](https://github.com/joshuawowk/sentinel-bootloader). The Tab5 is the
on-screen UI; the radios run on a **JanOS ESP32-C5** companion board reached over its console.

> Dual-use security-research / education tool. Use only on networks, devices and spectrum you
> own or are authorized to test. The transmit features are region-regulated.

Reverse-engineered from ESP32-DIV and the JanOS companion; see [docs/](docs/design.md) for the
architecture, the companion [protocol](docs/protocol.md), and the ESP32-DIV → JanOS feature
ledger. Verified end to end on hardware (JanOS 1.7.6 over USB-A host CDC) — see
[docs/testing.md](docs/testing.md).

## Layout

| Path | What |
|---|---|
| `main/` | The app: LVGL menu, companion link (USB-A CDC / UART), `[TOKEN]` parser, tool screens |
| `components/` | **git submodule** → [sentinel-components](https://github.com/joshuawowk/sentinel-components) (sapp_*, tab5_board) |
| `docs/` | [design](docs/design.md), [protocol](docs/protocol.md), [testing](docs/testing.md) |
| `tests/host/` | PC unit tests for the pure-C protocol parser |

## Building

ESP-IDF **v5.4.1** (v6.x does not work for the Tab5's ESP32-P4). Clone with submodules:

```bash
git clone --recurse-submodules https://github.com/joshuawowk/sentinel-div
# or, after a plain clone:
git submodule update --init

source ~/esp/esp-idf-v5.4.1/export.sh
idf.py build                      # -> build/sentinel-div.bin
```

## Host tests

```bash
cmake -S tests/host -B build/host && cmake --build build/host && ctest --test-dir build/host
```

## Installing

With Sentinel Bootloader on the Tab5, install the bare app image like any firmware (SD card,
GitHub release, or over USB-C):

```bash
python3 ~/Repos/sentinel-bootloader/tools/sentinelctl.py install build/sentinel-div.bin "Sentinel DIV"
```

## License

MIT. Shared components keep their notices in the
[sentinel-components](https://github.com/joshuawowk/sentinel-components) repo.
