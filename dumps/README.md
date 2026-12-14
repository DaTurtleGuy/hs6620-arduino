# Reference Hardware Dumps (`LH716-MB-V9.6` / `HS6620C`)

Raw memory dumps extracted via ST-Link V2 SWD from a stock FitPro `LH716-MB-V9.6` (`HS6620C`, ROM version `0x66200400` / `HS6620 A4`) smartwatch, included for reverse engineering, Boot ROM symbol verification, and disaster recovery.

| File | Size | Memory / Flash Range | Description | SHA-256 |
| :--- | ---: | :--- | :--- | :--- |
| `hs6620c_rom_256k.bin` | 262,144 B | `0x08000000`–`0x0803FFFF` | Mask Boot ROM (`HS6620 A4`, includes `sf_boot`, ROM peripheral drivers, and Nordic-compatible BLE 4.2 stack) | `13025f05fbe2bdf45e8b2b60cddd76316377cc76c78c03bc5c5c4984d0eb2c31` |
| `hs6620c_sflash_512k.bin` | 524,288 B | `0x000000`–`0x07FFFF` | Full stock 512 KB internal SPI Flash (`P25Q40H`, JEDEC `0x856013`) backup | `44adc567560848d063467fbaf47dae196eba44a24d470ff4ef6a882cdb37a230` |
| `app_003000.bin` | 90,968 B | Flash `0x003000` (runs at `0x00000000`) | Extracted stock FitPro application binary from SPI Flash partition `0x60` | `e78d449a6ba326d7c1e228f1673eb93242b2a468c38f52d23f741fbba9e95594` |
| `hs6620c_sram_128k.bin` | 131,072 B | `0x20000000`–`0x2001FFFF` | Boot ROM SRAM snapshot captured right after entering SWD mode | `8f1bcca4af337ed17618ebcb5bd466998bd1349645eb497813d70670a61a3ba7` |

> **Warning on Flashing `hs6620c_sflash_512k.bin` to Another Watch:**
> Sectors `0x07C000`–`0x07FFFF` (the last 16 KB of SPI Flash) hold per-unit NVDS parameters and factory `CPFT` RF/crystal calibration (`0x07F000`). If restoring stock firmware onto a *different* `LH716-MB-V9.6` unit, only flash `0x000000`–`0x07BFFF` and preserve your own unit's `0x07C000`–`0x07FFFF`!
