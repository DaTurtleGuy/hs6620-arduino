# Boot ROM, BLE 4.2 Stack & Deep Sleep Internals (`HS6620 A4`)

All ROM entry points are packaged in [cores/hs6620/hs6620_rom.h](../cores/hs6620/hs6620_rom.h).

## 1. Execution Model (`sf_boot` -> SRAM Remap)
The HS6620C does **not** execute user code directly from SPI Flash (no XIP):
1. On boot, the 256 KB mask Boot ROM (`0x08000000`) reads the MBR at flash `0x001000`, validates `0x55 0xAA` at `+0x1FE`, and reads the 16-byte Partition `0x60` entry at `+0x180`:
   ```text
   Offset  Size  Field
   +0x00   2 B   0xFF 0xFF (padding)
   +0x02   2 B   0x60 0xFF (Partition ID 0x60 = APP)
   +0x04   2 B   CRC-16/XMODEM (poly 0x1021, init 0x0000, LE)
   +0x06   4 B   Start sector in 4 KB units (e.g. 0x30 -> 0x030000, 0x50 -> 0x050000)
   +0x0A   4 B   Image length in bytes (LE)
   +0x0E   2 B   0xFF 0xFF (padding)
   ```
2. `sf_boot` copies the image into SRAM (`0x20000000`), checks:
   - `CRC-16/XMODEM(image) == mbr.crc16`
   - `*(uint32_t *)(image + 0x34) == 0x66200400` (`vec[13]` must match ROM version at `0x08000034`)
3. No cryptographic signature or encryption is enforced. `sf_boot` remaps SRAM to `0x00000000` and boots `Reset_Handler`.
4. The top 8 KB of SRAM (`0x2001E000`–`0x2001FFFF`) is reserved for Boot ROM static data, BLE state, and deep-sleep resume context (`0x2001F490`). The linker scripts cap user SRAM at `120 KB - 16 B` (`_estack = ORIGIN + 120K - 16`), leaving `0x2001DFF0`–`0x2001DFFF` for the retained fault-rescue flag (`0x2001DFFC`).

---

## 2. Cold Power-On Clock & BLE 4.2 Stack Bring-Up
The Boot ROM exposes a **Nordic SoftDevice S130/S132 v2-compatible** BLE 4.2 API (`sd_ble_gap_*`, `sd_ble_gatts_*`), saving tens of kilobytes of SRAM.

On a **cold power-on reset (POR)** from SPI Flash, two steps are mandatory before BLE will transmit over 2.4 GHz:
1. **External 24 MHz Crystal (`XTAL24M`) & 32 kHz BLE Timer (`wiring.c` -> `hs6620_system_clock_init()`):**
   - Enables `XTAL24M` via `HS_PMU` (`0x400E0000`), waits for ready (`0x400E000C & 0x40000`), switches system clock (`0x400E0024`), and starts the 32 kHz BLE sleep/tick timer (`0x400F000C`).
2. **ROM BLE Core + RF/VCO/PLL Calibration (`hs6620_ota.cpp` / `HS6620BLE.cpp`):**
   - Supplies a 16 KB aligned heap via `rom_co_allocator_init(NULL, get_heap_cb)` + `rom_co_mem_init()`.
   - Loads factory `CPFT` RF calibration (`0x07F000`) & NVDS (`0x07C000`) via `rom_sf_open()` + `rom_sf_detect(0,0,0)` + `rom_cfg_init(0,0)` + `rom_pmu_calib_init()`.
   - Registers `co_power` callbacks (`rom_co_power_register_sleep_hdlr`, `rom_co_power_register_user_status` returning `POWER_IDLE` — returning `POWER_ACTIVE` triggers a ROM assert in `co_power.c:274`!).
   - Runs `rom_ble_init_1..6`, **`rom_ble_gap_init()` (`0x08003B41`)** (mandatory to initialize GAP `co_list` heads at `0x2001F778`), `rom_ble_init_7`, and the cold-POR RF calibration sequence (`rom_pmu_ana_enable(1, 8)`, `rom_calib_rf_temp(20)`, `rom_calib_rf_1..4`, `rom_pmu_ana_enable(0, 8)`).
   - **Vector table:** External `IRQ 0` (`vec[16]`) must point to ROM `BT_IRQHandler` (`0x08019291`) and `IRQ 1` (`vec[17]`) to `0x080193FB`.
   - **Non-blocking polling:** `rom_sd_app_evt_wait()` (`0x0800F4D3`) loops forever; use **`rom_co_sche_once()` (`0x08000C93`)** to pump BLE events once and return immediately to `loop()` / `yield()`.

---

## 3. Hardware Deep Sleep (~5 µA) & Glitch-Filtered Wakeup
Implemented in `WatchPower.deepSleep()` ([libraries/HS6620Power/src/HS6620Power.cpp](../libraries/HS6620Power/src/HS6620Power.cpp)):
1. **`Reset_Handler` requirement:** [startup_hs6620.c](../cores/hs6620/startup_hs6620.c) uses a naked `Reset_Handler` that calls **`rom_co_cpu_resume_check()` (`0x08001E9D`)** as its very first instruction (zero stack/RAM writes beforehand).
2. **Before sleeping:**
   - Latch external pin states via PMU pulls so peripherals don't leak current while `HS_GPIO` is powered down (e.g., `PMU_PIN_MODE_PU` on active-LOW HR LEDs `GPIO7`/`GPIO8`, `PMU_PIN_MODE_PD` on active-HIGH backlight `GPIO3`).
   - Stop SysTick (`SYST_CSR = 0`) and mask all non-PMU NVIC IRQs.
   - Arm `GPIO14` (`PIN_TOUCH`) with `rom_pmu_pin_mode_set(..., PMU_PIN_MODE_PU)` and `rom_pmu_wakeup_pin_set(..., PMU_PIN_WAKEUP_LOW_LEVEL)`.
3. **Sleep & invisible 40 ms debounce:**
   - Sets `SCB->SCR |= SLEEPDEEP (4)`, calls `rom_pmu_lowpower_enter(0)`, then `rom_co_cpu_suspend()`.
   - Because PMU GPIO wakeup is asynchronous level-triggered (no hardware debounce), shaking the board can cause brief capacitive glitches. Upon wakeup, `WatchPower.deepSleep()` calls `rom_pmu_lowpower_leave(0)` + `rom_gpio_open()` and verifies the touch button stays continuously `LOW` for `debounceMs` (default `40 ms`) with the LCD still off. If it was a brief glitch, it loops straight back into ~5 µA deep sleep; if it's a real touch, it calls `rom_pmu_force_reboot()` for a clean, instant wake with fresh LCD & BLE OTA.

---

## 4. Critical ROM Hazards (Documented Here So You Don't Hit Them!)
- **`rom_sf_erase(addr, 0, ...)` erases the ENTIRE 512 KB SPI Flash** (including `CPFT` RF calibration!). Never pass `len == 0`.
- **`rom_wdt_keepalive()` (`0x08017537`) without `rom_wdt_enable()`** loads an uninitialized timeout of `0` and enables the watchdog, causing an immediate hardware reset. Do not call it unless you first called `rom_wdt_enable(timeout_s)`.
- **`SCB->AIRCR.SYSRESETREQ` does not reset the HS6620C while halted over SWD.** Use `rom_pmu_force_reboot()` (`0x08010A43`) or `rom_pmu_force_into_ota_isp_mode()` (`0x08010AA7`) for real PMU resets.
