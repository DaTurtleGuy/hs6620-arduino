# Arduino Core for FitPro LH716 (`HS6620C` Cortex-M3)

A lean, bare-metal (no RTOS) **Arduino core** for cheap FitPro-class smartwatches built around the **HunterSun / OnMicro HS6620C** ARM Cortex-M3 BLE 4.2 SoC (`LH716-MB-V9.6` PCB with 80×160 `JD9850` TFT display).

**Author:** [DaTurtleGuy](https://github.com/DaTurtleGuy) · MIT licensed

> **A note up front:** I built this for myself, to hack one specific ~$4 watch I happened to buy. It is published because the reverse-engineering notes might save someone else the same weeks — not because it is a polished, general-purpose Arduino core. Expect rough edges, single-board assumptions, and things that are verified on exactly one unit of `LH716-MB-V9.6` and nowhere else. Read [docs/HARDWARE.md](docs/HARDWARE.md) before wiring anything up.

## The Hardware

A ~$4 no-name "FitPro" fitness watch. `LH716-MB-V9.6` PCB (`20250513`), `HS6620C` QFN32 BLE SoC, `JD9850` 80×160 TFT. Nothing is silkscreened except the test pads — everything below was traced by hand and confirmed with a multimeter, a scope, and SWD. *(Click any photo for full resolution.)*

| | |
| :---: | :---: |
| [<img src="docs/images/lh716_v96/web/hs6620c_soc_qfn32.jpg" width="440">](docs/images/lh716_v96/hs6620c_soc_qfn32.jpg) | [<img src="docs/images/lh716_v96/web/swd_pads_res_gpio00.jpg" width="440">](docs/images/lh716_v96/swd_pads_res_gpio00.jpg) |
| **`HS6620C` QFN32** (`114XSDM / 2510203`) — Cortex-M3, 128 KB SRAM, 256 KB ROM, 512 KB SPI flash. 24 MHz crystal at left, `J3Y` NPN vibration-motor driver top right. | **SWD pads** beside the LCD FPC: `GPIO00` (`GPIO0` / `SWCLK`) and `RES` (`GPIO1` / `SWDIO` + `PIN_LCD_RST`). These two pads are the whole recovery path. |
| [<img src="docs/images/lh716_v96/web/boot_vbat_uart_pads_top.jpg" width="440">](docs/images/lh716_v96/boot_vbat_uart_pads_top.jpg) | [<img src="docs/images/lh716_v96/web/uart_power_pads_bottom.jpg" width="440">](docs/images/lh716_v96/uart_power_pads_bottom.jpg) |
| **`BOOT` (`GPIO4`), `GND`, `VBAT`, `RX`, `TX`.** Holding `BOOT` low across a cold power-on forces Boot ROM with SWD and UART unlocked — this is what makes the watch effectively unbrickable. | **`RX` (`GPIO6`), `TX` (`GPIO5`), `3V3`, `GND`** — the UART1 header at 115200 8N1, plus the `20250513` date code and `-MB-V9.6` silkscreen. |
| [<img src="docs/images/lh716_v96/web/vbus_bt_antenna_pads.jpg" width="440">](docs/images/lh716_v96/vbus_bt_antenna_pads.jpg) | |
| **`VBUS`** charger input pad and **`BT`** 2.4 GHz antenna pad. The SoC has an on-die charger (35 mA trickle / 100 mA fast) — no external charge IC on this board. | |

> And yes, my microscope is trash. Shut up.

> Full annotated pinout, register map, and flash layout: [docs/HARDWARE.md](docs/HARDWARE.md)

---

## Highlights
- **Always-On Wireless BLE OTA (Enabled by Default):**
  - Every compiled sketch automatically advertises **`FitPro-OTA`** over 2.4 GHz BLE (using the Boot ROM's built-in Nordic SoftDevice S130/S132 v2-compatible BLE 4.2 stack) with zero OTA boilerplate required in your `.ino`.
  - Streams updates wirelessly into **A/B SPI Flash slots** (`0x030000` / `0x050000`, 96 KB each) while rendering a **flicker-free animated cyan shimmer progress bar** directly on the watch screen, verifying `CRC-16/XMODEM` + `vec[13] == 0x66200400` via flash read-back, then committing by **updating both MBR copies** (primary `0x001000` + backup `0x002000`, which the Boot ROM uses as a fallback). Not power-fail atomic — a blip exactly during the MBR sector erase could still blank it — but with both copies synced the ROM's own fallback covers the realistic cases.
  - **Unbrickable Rescue Mode:** Holding the touch button (`GPIO14`) for 1.5 s on boot — or hitting a `HardFault` / `BusFault` / `UsageFault` in user code — boots straight into **`OTA RESCUE`** mode without running user `setup()`/`loop()`.
  - **Opt-Out:** Select `ota=disabled` (`-DDISABLE_OTA`) in `arduino-cli` or add `HS6620_DISABLE_OTA();` in your sketch to reclaim the 16 KB BLE ROM heap.
- **Verified Hardware Drivers:**
  - **`HS6620Display` (`JD9850` + `OTAProgressUI`):** 24 MHz hardware SPI (`HS_SPI0`), 80×160 RGB565, built-in 5×7 font, `Print` inheritance, graphics primitives, automatic standalone `PIN_LCD_RST` (`GPIO1`) reset vs SWD-safe mode.
  - **`HS6620Power` (`WatchPower`):** ~5 µA hardware deep sleep (`rom_pmu_lowpower_enter(0)` + `rom_co_cpu_suspend()`) with invisible 40 ms glitch-filtered capacitive touch wakeup, charger detect, and software ISP reboot.
  - **`HS6620BLE` (`BLE`):** C++ peripheral wrapper around the Boot ROM BLE 4.2 stack + Nordic UART Service (for custom BLE apps compiled with `ota=disabled`).
  - **Standard Arduino APIs:** `pinMode`, `digitalWrite`, `digitalRead`, `attachInterrupt`, 1 kHz SysTick `millis`/`micros`/`delay`, `Serial` (`HS_UART1` @ 115200), `SPI`, `Wire` (software I2C), `Print`, `Stream`, `String`, `PROGMEM`/`F()`/`dtostrf` shims (compatible with third-party ARM libraries such as `ArduinoJson`). **`analogRead(A0/PIN_VBAT)` is LIVE** (GP-ADC sequence RE'd from stock `app 0x7624` — see `cores/hs6620/hs6620_adc.c` + `examples/07_BatteryTest`). Other pins return 0 (only GPIO2 is wired to the battery divider on LH716). `mV` fit is uncalibrated — verify with a meter and use `hs6620_battery_calibrate()`.

---

## Requirements (Linux)
- `arduino-cli` (tested with v1.2.2)
- `arm-none-eabi-gcc` / `arm-none-eabi-g++` (system package `gcc-arm-none-eabi`)
- `openocd` (for initial ST-Link V2 SRAM bootstrap)
- `python3` with `python3-dbus` and `python3-gi` (for wireless BlueZ BLE OTA uploads via `tools/ble_ota_upload.py`)
- `python3-pil` (optional, for `tools/img2rgb565.py`)

## Installation
Clone or symlink this repository into your Arduino sketchbook's `hardware` directory:
```bash
mkdir -p ~/Arduino/hardware/fitpro
ln -s /path/to/arduino-hs6620 ~/Arduino/hardware/fitpro/hs6620
arduino-cli board listall fitpro
```
You should see:
```text
Board Name             FQBN
FitPro LH716 (HS6620C) fitpro:hs6620:lh716
```

---

## First-Time Bootstrap (ST-Link V2 -> Wireless BLE OTA Forever)

> **Important:** Always back up your watch's 512 KB SPI Flash before writing anything, and **never erase `0x07C000..0x07FFFF`** (contains NVDS & `CPFT` factory RF/crystal calibration). Core OTA only touches `0x001000` (MBR), `0x030000..0x047FFF` (Slot A), and `0x050000..0x067FFF` (Slot B).

1. **Enter Boot ROM SWD mode:** Remove all power (unplug ST-Link too), hold **`BOOT` (`GPIO4`) to `GND`**, then apply power.
2. **Load any sketch into SRAM (zero flash writes):**
   ```bash
   arduino-cli compile --upload --fqbn fitpro:hs6620:lh716 examples/05_ShowImage
   ```
   The watch boots from SRAM and immediately starts advertising **`FitPro-OTA`**.
3. **Flash your first persistent sketch wirelessly over BLE:**
   ```bash
   arduino-cli compile --upload --fqbn fitpro:hs6620:lh716:boot=flash,upload=ble examples/05_ShowImage
   ```
4. **Unplug ST-Link and reassemble the watch!** From now on, every sketch flashes 100% wirelessly using the exact same `boot=flash,upload=ble` command.

---

## Board Options (`FQBN`)

| Option | Values | Description |
| :--- | :--- | :--- |
| `boot` | `sram` *(default)*, `flash` | Link at `0x20000000` (SRAM SWD) or `0x00000000` (persistent SPI Flash via `sf_boot`). |
| `ota` | `enabled` *(default)*, `disabled` | Always-on background BLE OTA + Rescue Mode vs `-DDISABLE_OTA` (saves 16 KB RAM). |
| `upload` | `sram` *(default)*, `ble` | Upload via ST-Link SWD to SRAM (`upload_sram.py`) or wirelessly via BLE OTA (`ble_ota_upload.py`). |

### Example Commands
```bash
# Wireless BLE OTA flash (standard workflow once bootstrapped)
arduino-cli compile --upload --fqbn fitpro:hs6620:lh716:boot=flash,upload=ble examples/02_WatchDemo

# SRAM-only test via ST-Link (zero flash writes)
arduino-cli compile --upload --fqbn fitpro:hs6620:lh716 examples/04_OTAProgressDemo

# Compile custom BLE app with core OTA disabled
arduino-cli compile --fqbn fitpro:hs6620:lh716:ota=disabled examples/03_BLEUart

# Convert any PNG/JPG to an 80x160 RGB565 header
python3 tools/img2rgb565.py my_image.png examples/05_ShowImage/image_data.h
```

---

## Examples
- [`examples/01_SerialBlink`](examples/01_SerialBlink/01_SerialBlink.ino) — Minimal `Serial` uptime ticker + backlight blink.
- [`examples/02_WatchDemo`](examples/02_WatchDemo/02_WatchDemo.ino) — Interactive `JD9850` clock/color-bar demo with touch button, motor pulse, and charger status.
- [`examples/03_BLEUart`](examples/03_BLEUart/03_BLEUart.ino) — Standalone `HS6620BLE` + `HS6620Power` prototype (compile with `ota=disabled`).
- [`examples/04_OTAProgressDemo`](examples/04_OTAProgressDemo/04_OTAProgressDemo.ino) — Offline demo of the animated `OTAProgressUI` loading bar.
- [`examples/05_ShowImage`](examples/05_ShowImage/05_ShowImage.ino) — Displays an embedded 80×160 RGB565 image + 1 Hz active-LOW HR LED blink + single-tap 2 s countdown into glitch-filtered ~5 µA deep sleep.
- [`examples/06_BLEOTAReceiver`](examples/06_BLEOTAReceiver/06_BLEOTAReceiver.ino) — Standalone reference BLE OTA receiver (compile with `ota=disabled`).

## Technical Documentation & Hardware Reference
- [docs/HARDWARE.md](docs/HARDWARE.md) — `LH716-MB-V9.6` verified pinout, microscope PCB/pad photos ([`docs/images/lh716_v96/`](docs/images/lh716_v96/)), `HS6620C` memory/flash map, pinmux XOR-3 quirk, SWD recovery.
- [docs/ROM_AND_SLEEP.md](docs/ROM_AND_SLEEP.md) — Boot ROM `sf_boot` format, cold-POR `XTAL24M` + `calib_rf()`, deep sleep internals, and ROM hazards.
- [docs/OTA_PROTOCOL.md](docs/OTA_PROTOCOL.md) — Always-on BLE OTA wire protocol, A/B slots, and Rescue Mode.
- [dumps/README.md](dumps/README.md) — Reference 256 KB Boot ROM, 512 KB stock SPI Flash, 128 KB SRAM, and stock app dumps (`HS6620 A4`).

## Credit Where It's Due

This project exists because of one video: **[Porting Python to a terrible $3 smartwatch](https://www.youtube.com/watch?v=sv58aPvIonw)** by **[Poking Technology](https://www.youtube.com/@hjalfi)**.

That's the watch I actually bought — the same white FitPro-style shell with the same 80×160 panel. He got MicroPython running on a **Telink TLSR8232** with a closed, undocumented TC32 core and **16 KB of SRAM**, and made it look almost routine. Watching that, the obvious question became: *if that's possible, what's under the lookalike watch I can buy for four dollars?*

**The hardware turned out to be nothing alike.** Different vendor, different core, different architecture — and about **8× the SRAM**:

| | His (`LT716`) | This repo (`LH716-MB-V9.6`) |
| :--- | :--- | :--- |
| SoC | Telink `TLSR8232` | HunterSun / OnMicro `HS6620C` |
| Core | TC32 (proprietary; gcc is a reskinned ARM backend) | ARM Cortex-M3 r2p1 |
| Clock | 24 MHz | 24 MHz crystal / max 48 MHz core |
| SRAM | 16 KB | 128 KB |
| Flash | 512 KB | 512 KB |
| Panel | 80×160 | 80×160 (`JD9850`) |
| Debug | SWS (custom single-wire) | Standard SWD (`DPIDR 0x2ba01477`) |
| Toolchain | `tc32-elf-gcc` 4.5.1 | stock `arm-none-eabi-gcc` |

So: **physical resemblance only.** Everything below the plastic is different, and none of his techniques transfer. But the *idea* — that a four-dollar watch is a real computer with a debug port if you're stubborn enough — is entirely his. Go watch the video.

## The Same Watch, Three Different Chips

I watched that video and thought *I have the same watch.* I did not. Finding one took over a year — long enough that I'd stopped expecting to — and when it finally arrived, the chip inside was a no-name part with ARM-style SWD pads, not a Telink. Every tool and technique from the video was useless on it.

So I bought two more of the same watch, hoping to land one that matched. Both were different again. Three watches now, three different SoCs:

| Board | SoC | Status |
| :--- | :--- | :--- |
| `LM716-MB-V1.1` (2018) | marking `2657B1` — never positively identified | Dead. |
| `LH716-MB-V9.6` (2025) | HunterSun / OnMicro `HS6620C` (Cortex-M3) | **This repo.** |
| `HBS3526` | OnChip / Guangzhou Honor Micro `HBS3526` (Cortex-M4+) | Dead. |

Same plastic shell, same 80×160 panel, same companion **FitPro** phone app, same UI — three different vendors inside, running three completely different firmwares.

**There is no reliable count of how many variants exist, and no way to buy a specific one.** These aren't a product with revisions; they're a shell and a commodity panel wrapped around whichever BOM was cheapest the week the batch ran. The vendor's own app ships **JieLi, Realtek, OnMicro and Yichip** OTA SDKs in a single binary — four silicon families supported at once, because at any given moment the same case is being built with all of them. Nothing on the outside tells you which you got.

So the working title of this repo is "the one that happened to be tractable." The other two are now dead, and this saga is parked until I buy more of these watches.

## License
MIT License — see [LICENSE](LICENSE).
