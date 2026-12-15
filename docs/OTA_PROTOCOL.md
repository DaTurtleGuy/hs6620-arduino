# Wireless BLE OTA Protocol & Rescue Architecture

Every sketch compiled with this core includes **always-on background BLE OTA** by default (zero extra code required in your `.ino` sketch), so you can reassemble the watch and update firmware wirelessly without SWD wires.

## 1. Architecture Overview
- **BLE Advertised Name:** `FitPro-OTA` by default, customizable (see §5).
  Rescue/normal mode both advertise the same name so one uploader works everywhere.
- **GATT Service (Nordic UART Service / NUS):**
  - Service UUID: `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`
  - RX Characteristic (Write / Write Without Response, 20 B): `6E400002-B5A3-F393-E0A9-E50E24DCCA9E`
  - TX Characteristic (Notify, 20 B): `6E400003-B5A3-F393-E0A9-E50E24DCCA9E`
- **A/B Flash Ping-Pong Slots:**
  - **Slot A:** `0x030000`–`0x047FFF` (sector `0x30`, 96 KB max)
  - **Slot B:** `0x050000`–`0x067FFF` (sector `0x50`, 96 KB max)
  - On `START`, the watch reads MBR `+0x186` and writes to whichever slot is **not** currently active. Stock firmware (`0x003000`–`0x02FFFF`) and factory RF calibration (`0x07C000`–`0x07FFFF`) are never modified.
- **Background Polling:** `yield()` (and `delay()` + end of `loop()`) calls `hs6620_ota_poll()` (`rom_co_sche_once()`). The moment a `START` packet arrives, the core takes over the JD9850 display, renders a flicker-free animated shimmer progress bar (`0% → 100%`), writes incoming pages to SPI Flash, verifies CRC-16/XMODEM by reading back from flash, updates MBR `0x001000`, displays **`UPDATED!`**, and reboots.

---

## 2. Binary Wire Protocol (over NUS RX `0x0002`)

| Command | Payload Layout | Watch Behavior & TX Notification (`0x0003`) |
| :---: | :--- | :--- |
| `0x01` **START** | `[0x01][uint32_t len LE][uint16_t crc16 LE]` (7 bytes) | Validates `64 <= len <= 98304`, picks inactive A/B slot, erases `align4k(len)` bytes, draws OTA UI, replies `"OK\n"` (or `"ERR_LEN\n"` / `"ERR\n"`). |
| `0x02` **DATA** | `[0x02][1..19 firmware bytes]` (2–20 bytes) | Buffers into 256-byte pages, flushes each full page to SPI Flash, updates animated shimmer bar & percentage. |
| `0x03` **COMMIT** | `[0x03]` (1 byte) | Flushes final partial page, reads back `len` bytes from SPI Flash, verifies `vec[13] == 0x66200400` and `CRC-16/XMODEM == crc16`. Updates MBR `0x001000` (`+0x180`), replies `"DONE\n"` (or `"ERR\n"`), waits briefly for TX flush, then calls `rom_pmu_force_reboot()`. |

Typical sustained throughput with 15 ms host pacing (19 payload bytes/packet): **~1.15 KiB/s** (~34 s for a 40 KB sketch with embedded 80×160 bitmap).

---

## 3. Unbrickable Rescue Mode
Two independent safety nets prevent a buggy sketch from locking out BLE OTA on an assembled watch:
1. **Touch-Hold Rescue on Boot:** Hold the capacitive touch button (`GPIO14`) continuously for **1.5 seconds** during power-on/boot. The core enters **`OTA RESCUE`** mode before user `setup()` ever runs and stays advertising indefinitely.
2. **Automatic Fault Recovery:** `HardFault_Handler`, `MemManage_Handler`, `BusFault_Handler`, and `UsageFault_Handler` write magic `0x4F544152` (`"OTAR"`) to retained SRAM `0x2001DFFC` and trigger `rom_pmu_force_reboot()`, automatically landing in **`OTA RESCUE`** mode on the next boot.
3. **Hold-to-Exit (no power-cycle):** Hold touch **3 seconds** while in `OTA RESCUE` (`Exit 3s/2s/1s` countdown, then `Release btn!` → `REBOOTING`). Release first — rebooting while still held would re-enter rescue via the 1.5 s boot check. Ignored mid-transfer (`RECEIVING`/`COMMIT`).

---

## 5. Custom OTA Name & Multiple Watches

Two watches in range both advertising `FitPro-OTA` collide — give each its own name.

**Firmware side (pick one):**
- **Tools menu (Arduino IDE):** `Tools -> OTA Name -> FitPro-OTA-A/B/C/D`.
- **arduino-cli:** append `:otaname=A` to the FQBN, or `--build-property build.otaname=FitPro-OTA-A` for a fully custom name (max 28 chars):
  ```bash
  arduino-cli compile --fqbn 'fitpro:hs6620:lh716:boot=flash,upload=ble,otaname=A' examples/05_ShowImage
  arduino-cli compile --fqbn 'fitpro:hs6620:lh716:boot=flash,upload=ble' \
    --build-property build.otaname=FitPro-OTA-Z9 examples/05_ShowImage
  ```
- **Sketch (per-watch in code):** in `initVariant()` (runs before OTA bring-up):
  ```cpp
  void initVariant() {
    pinMode(PIN_TOUCH, INPUT_PULLUP);
    hs6620_ota_set_name("FitPro-OTA-A");
  }
  ```

**Uploader side (pick target):**
- `Tools -> Port` doubles as the picker, or `arduino-cli upload --port <name|mac>`:
  ```bash
  arduino-cli upload --fqbn 'fitpro:hs6620:lh716:boot=flash,upload=ble' \
    --port FitPro-OTA-A examples/05_ShowImage
  python3 tools/ble_ota_upload.py firmware.bin FitPro-OTA-A
  python3 tools/ble_ota_upload.py firmware.bin 01:BF:66:24:5B:05
  python3 tools/ble_ota_upload.py firmware.bin OTA-B   # substring also works
  OTA_NAME=FitPro-OTA-A python3 tools/ble_ota_upload.py firmware.bin
  ```
- **Scan first:** `python3 tools/ble_ota_upload.py --list` prints `Name / MAC / RSSI`.
- No target + one `FitPro-OTA*` in range → auto-picks it. No target + several → prints a table and prompts (interactive) or errors (CI). Fully custom names outside `FitPro-OTA*` require an explicit target.

---

## 4. Disabling Core OTA (Opt-Out)
To reclaim the 16 KB BLE ROM heap (or when using `HS6620BLE` directly in your sketch):
- **Via `arduino-cli` / board menu:** add `ota=disabled` (`fitpro:hs6620:lh716:ota=disabled`, which defines `-DDISABLE_OTA` and strips the entire OTA module at compile time).
- **Via sketch macro:** add `HS6620_DISABLE_OTA();` at top level in your `.ino` file.
