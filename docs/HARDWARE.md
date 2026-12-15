# Hardware Reference — FitPro `LH716-MB-V9.6` (`HS6620C`)

All register addresses, pinouts, and behaviors below were verified on live `LH716-MB-V9.6` hardware.

## 1. SoC & Board Overview
- **Board:** `LH716-MB-V9.6` (FitPro-class budget fitness band / smartwatch PCB)
- **SoC:** HunterSun / OnMicro **HS6620C** (QFN32, 8 pins/side)
  - **CPU:** ARM Cortex-M3 r2p1 (`SWD DPIDR 0x2ba01477`, 6 breakpoints, 4 watchpoints)
  - **Chip ID (`0x40000004`):** `0x00A16620`
  - **Mask Boot ROM (`0x08000000`):** 256 KB, version `0x66200400` (`HS6620 A4`) at `0x08000034`
  - **SRAM (`0x20000000`–`0x2001FFFF`):** 128 KB (top 8 KB `0x2001E000`–`0x2001FFFF` reserved for Boot ROM BLE/sleep state; remapped to `0x00000000` when booted from SPI Flash via `sf_boot`)
  - **Internal SPI Flash (`CS0`, `0x50800000`):** PUYA `P25Q40H` (JEDEC `0x856013`, 512 KB)
- **Display:** **Jadard JD9850** (`RDID 0x04` = `0x985000`), 80×160 RGB565 TFT over 24 MHz SPI (`HS_SPI0`)

---

## 2. SWD Recovery & Boot Mode (`BOOT` Pin)
Once flash firmware runs, `GPIO1` (`SWDIO`) is driven as the LCD hardware reset output (`PIN_LCD_RST`), which disables SWD until the next Boot ROM entry.

- **Entering Boot ROM with SWD + UART1 unlocked:**
  1. Completely remove power (unplug ST-Link/USB too so the chip isn't back-powered; briefly drain decoupling caps).
  2. Hold **`BOOT` (`GPIO4`, QFN32 Pin 13) to `GND`**.
  3. Apply power — the screen stays black (~1–3 mA) and SWD + UART1 (115200 8N1) are unlocked.
  - **Note:** The Boot ROM (`0x08037354`) checks `HS_PMU->RST_STAT & 0xC0`: **software resets skip the `BOOT` pin check** and only honor `HS_PMU->OTA_FLAG` (`0x400E00F8` bit 0). Always use a true cold power-on reset (POR) to enter Boot ROM via the `BOOT` pin.
- **ST-Link V2 Wiring:**
  - `SWCLK` → `GPIO00` pad (`GPIO0`, QFN32 Pin 9, bottom-leftmost)
  - `SWDIO` → `RES` pad (`GPIO1`, QFN32 Pin 10)
  - `GND` → `GND`
- **UART1 Pads (115200 8N1):**
  - `TX` → `GPIO5` (QFN32 Pin 14)
  - `RX` → `GPIO6` (QFN32 Pin 15)

---

## 3. Verified GPIO & Pinmux Map (`LH716-MB-V9.6`)

| Arduino Macro | GPIO | Pad / QFN32 Pin | Function | Polarity / Pull |
| :--- | :---: | :--- | :--- | :--- |
| — | 0 | `GPIO00` / Pin 9 | `SWCLK` (Boot ROM) | Default SWCLK |
| `PIN_LCD_RST` | 1 | `RES` / Pin 10 | `SWDIO` (Boot ROM) / **LCD Reset** (Flash boot) | Active-LOW reset |
| `PIN_VBAT` (`A0`) | 2 | Pin 11 | Battery Voltage GP-ADC (`func 0xCB`) | Analog input |
| `PIN_LCD_BL` (`LED_BUILTIN`) | 3 | Pin 12 | **LCD Backlight** | **HIGH = ON**, LOW = OFF |
| `PIN_BOOT` | 4 | `BOOT` / Pin 13 | **Boot ROM Strap** | **LOW = Boot ROM** (POR only) |
| `PIN_SERIAL_TX` | 5 | `TX` / Pin 14 | `Serial` (`HS_UART1` TX, 115200) | Push-pull |
| `PIN_SERIAL_RX` | 6 | `RX` / Pin 15 | `Serial` (`HS_UART1` RX, 115200) | Input |
| `PIN_HR_LED1` / `SDA` | 7 | Pin 16 | Fake Green HR LED / `Wire` SDA | **Active-LOW (LOW = ON, HIGH = OFF)** |
| `PIN_HR_LED2` / `SCL` | 8 | — | Fake Green HR LED / `Wire` SCL | **Active-LOW (LOW = ON, HIGH = OFF)** |
| `PIN_VBUS` | 10 | — | Charger / VBUS Detect | Input, pull-down, **HIGH = charging** |
| `PIN_LCD_SCK` (`SCK`) | 11 | — | LCD `SPI0_SCK` (`func 6`) | 24 MHz SPI0 |
| `PIN_MOTOR` | 12 | — | Vibration Motor (`J3Y` NPN) | **HIGH = ON** *(avoid on weak 3.3V supplies)* |
| `PIN_LCD_DC` | 13 | — | LCD `DC` | **LOW = Command, HIGH = Data** |
| `PIN_TOUCH` (`PIN_BUTTON`) | 14 | — | Capacitive Touch Button | Input, pull-up, **LOW = pressed** |
| `PIN_LCD_MOSI` (`MOSI`) | 17 | — | LCD `SPI0_MOSI` (`func 4`) | 24 MHz SPI0 |
| `PIN_LCD_CS` (`SS`) | 18 | — | LCD `SPI0_CSN` (`func 5`) | Active-LOW CS |

### Hardware Quirks
1. **Pinmux XOR-3 Quirk (`0x40000080`):**
   Pinmux registers store 1 byte per pin (`HS_PINMUX[pin >> 2]`, shift `(pin & 3) * 8`). For **`pin == 9` or `pin >= 15`**, the silicon requires writing **`func ^ 3`** (e.g., GPIO mode `28` / `0x1C` is written as `0x1F`). `hs6620_pinmux_set()` handles this automatically.
2. **Shared `SWDIO` / `LCD_RST` (`GPIO1`):**
   - During **SRAM SWD debug** (`Reset_Handler >= 0x20000000`), `JD9850::begin()` keeps `SWDIO` intact and enables the internal pull-up on `GPIO1`, using `0x01` (`SWRESET`). Connecting OpenOCD while a sketch is running will pulse `SWDIO` and hardware-reset the LCD panel.
   - During **standalone SPI Flash boot** (`Reset_Handler < 0x20000000`), `JD9850::begin()` actively drives `GPIO1` as `OUTPUT` (`HIGH → LOW 15 ms → HIGH 120 ms`) so the panel always comes out of reset without a debugger attached.
3. **JD9850 Color Inversion:**
   This panel requires **`0x20` (`INVOFF`)** for normal black (`0x0000`) and white (`0xFFFF`).
4. **No Accelerometer / Unpopulated HR IC:**
   On the `LH716-MB-V9.6` variant, no accelerometer or `HRS3300` I2C HR sensor is populated; `GPIO7`/`GPIO8` directly drive active-LOW green LEDs.

---

## 4. SPI Flash Partition Layout (512 KB `P25Q40H`)

| Flash Range | Size | Purpose | Safety |
| :--- | ---: | :--- | :--- |
| `0x001000`–`0x001FFF` | 4 KB | **MBR** (`0x55AA` at `+0x1FE`, Partition `0x60` entry at `+0x180`) | Updated on OTA commit (primary) |
| `0x002000`–`0x002FFF` | 4 KB | Backup MBR | Kept in sync on OTA commit — Boot ROM falls back to it if the primary's `0x55AA` is missing |
| `0x003000`–`0x02FFFF` | 180 KB | Original stock firmware area | **Never touched by core OTA** |
| `0x030000`–`0x047FFF` | **96 KB** | **Core OTA Slot A** (sector `0x30`) | Active/inactive A/B ping-pong |
| `0x050000`–`0x067FFF` | **96 KB** | **Core OTA Slot B** (sector `0x50`) | Active/inactive A/B ping-pong |
| `0x07C000`–`0x07EFFF` | 12 KB | NVDS (BLE MAC address & config) | **NEVER ERASE** |
| `0x07F000`–`0x07FFFF` | 4 KB | **`CPFT` Factory RF & Crystal Calibration** | **NEVER ERASE** |

---

## 5. PCB & Test Pad Microscope Photos (`LH716-MB-V9.6`)

| Photo | Highlights |
| :--- | :--- |
| ![HS6620C QFN32 SoC](images/lh716_v96/hs6620c_soc_qfn32.jpg) | **`HS6620C` QFN32** (`114XSDM / 2510203`), 24 MHz crystal (left), and `J3Y` NPN vibration-motor driver (top right). |
| ![SWD Test Pads](images/lh716_v96/swd_pads_res_gpio00.jpg) | **SWD Pads** next to the LCD FPC connector: `GPIO00` (`GPIO0` / `SWCLK`) and `RES` (`GPIO1` / `SWDIO` & `PIN_LCD_RST`). |
| ![BOOT, VBAT, UART Pads](images/lh716_v96/boot_vbat_uart_pads_top.jpg) | **`BOOT` (`GPIO4`), `GND`, `VBAT`, `RX`, `TX`** test pads and `LH716-MB-V...` silkscreen. |
| ![UART and Power Pads](images/lh716_v96/uart_power_pads_bottom.jpg) | **`RX` (`GPIO6`), `TX` (`GPIO5`), `3V3`, `GND`** test pads and `-MB-V9.6` / `20250513` silkscreen. |
| ![VBUS and BT Antenna Pads](images/lh716_v96/vbus_bt_antenna_pads.jpg) | **`VBUS`** charger input pad and **`BT`** 2.4 GHz antenna solder pad. |
