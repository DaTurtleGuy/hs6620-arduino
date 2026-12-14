/*
 * 06_BLEOTAReceiver — FitPro LH716 (HS6620C) BLE OTA Receiver -> SPI Flash Slot B (0x030000)
 *
 * Protocol over Nordic UART Service (NUS RX 6E400002-...):
 *   0x01 [uint32_t len][uint16_t crc16] : Erase Slot B (0x030000) and start OTA
 *   0x02 [bytes...]                     : Write firmware chunk (max 19 bytes/packet)
 *   0x03                                : Flush, verify CRC-16/XMODEM + vec[13]==0x66200400,
 *                                         update MBR 0x001180 -> sector 0x30, and reboot!
 */
#include <JD9850.h>
#include <OTAProgressUI.h>
#include <HS6620BLE.h>

static const uint32_t OTA_SLOT_ADDR   = 0x030000u; /* Slot B (sector 0x30) */
static const uint32_t OTA_MAX_SIZE    = 96u * 1024u;
static const uint32_t MBR_ADDR        = 0x001000u;
static const uint32_t CALIB_START     = 0x07C000u; /* NVDS + CPFT: NEVER touch */

JD9850 tft;
OTAProgressUI otaUI(tft);

enum OtaState : uint8_t {
    OTA_IDLE = 0,
    OTA_RECEIVING = 1,
    OTA_COMMIT_PENDING = 2,
    OTA_DONE = 3,
};

static volatile OtaState g_state = OTA_IDLE;
static uint32_t g_totalLen   = 0;
static uint16_t g_expectedCrc = 0;
static uint32_t g_rxBytes    = 0;
static uint32_t g_flashWritten = 0;

static uint8_t  g_pageBuf[256];
static uint16_t g_pageFill = 0;
static uint8_t  g_sectorBuf[4096]; /* Used during MBR read-modify-write */

static bool safeFlashErase(uint32_t addr, uint32_t len) {
    /* CRITICAL: len == 0 in rom_sf_erase() triggers full-chip erase! */
    if (len == 0 || (len & 0xFFFu) != 0) return false;
    if (addr < 0x001000u || (addr + len) > CALIB_START) return false;
    rom_sf_enable();
    rom_sf_erase(addr, len, 0);
    return true;
}

static bool safeFlashWrite(uint32_t addr, const uint8_t *buf, uint32_t len) {
    if (!buf || len == 0) return false;
    if (addr < 0x001000u || (addr + len) > CALIB_START) return false;
    rom_sf_enable();
    rom_sf_write(addr, buf, len);
    return true;
}

static bool flushPageBuffer() {
    if (g_pageFill == 0) return true;
    uint32_t writeLen = g_pageFill;
    if (!safeFlashWrite(OTA_SLOT_ADDR + g_flashWritten, g_pageBuf, writeLen)) {
        return false;
    }
    g_flashWritten += writeLen;
    g_pageFill = 0;
    return true;
}

static void handleOtaCommit() {
    if (!flushPageBuffer()) {
        otaUI.showError("WRITE ERR");
        BLE.sendText("ERR\n");
        g_state = OTA_IDLE;
        return;
    }

    otaUI.setStatus("Check CRC...", JD9850_YELLOW);

    /* Read back from SPI flash to verify vec[13] == 0x66200400 and CRC-16/XMODEM */
    uint16_t crc = 0;
    uint32_t vec13 = 0;
    uint32_t pos = 0;
    while (pos < g_totalLen) {
        uint32_t chunk = g_totalLen - pos;
        if (chunk > sizeof(g_pageBuf)) chunk = sizeof(g_pageBuf);
        rom_sf_read(OTA_SLOT_ADDR + pos, g_pageBuf, chunk);
        if (pos == 0 && chunk >= 0x38) {
            memcpy(&vec13, &g_pageBuf[0x34], 4);
        }
        crc = rom_crc16_xmodem(crc, g_pageBuf, chunk);
        pos += chunk;
    }

    Serial.print(F("[OTA] Readback vec[13]=0x"));
    Serial.print(vec13, HEX);
    Serial.print(F(" crc=0x"));
    Serial.println(crc, HEX);

    if (vec13 != 0x66200400u || crc != g_expectedCrc) {
        otaUI.showError("CRC FAIL");
        BLE.sendText("ERR\n");
        g_state = OTA_IDLE;
        return;
    }

    /* Update MBR at 0x001000 (+0x180) to boot Partition 0x60 from sector 0x30 */
    rom_sf_read(MBR_ADDR, g_sectorBuf, sizeof(g_sectorBuf));
    if (g_sectorBuf[0x1FE] != 0x55 || g_sectorBuf[0x1FF] != 0xAA) {
        otaUI.showError("BAD MBR");
        BLE.sendText("ERR\n");
        g_state = OTA_IDLE;
        return;
    }

    uint8_t *ent = &g_sectorBuf[0x180];
    ent[0]  = 0xFF;
    ent[1]  = 0xFF;
    ent[2]  = 0x60;
    ent[3]  = 0xFF;
    ent[4]  = (uint8_t)(crc & 0xFFu);
    ent[5]  = (uint8_t)(crc >> 8);
    ent[6]  = 0x30; /* Start sector 0x30 -> 0x030000 */
    ent[7]  = 0x00;
    ent[8]  = 0x00;
    ent[9]  = 0x00;
    ent[10] = (uint8_t)(g_totalLen & 0xFFu);
    ent[11] = (uint8_t)((g_totalLen >> 8) & 0xFFu);
    ent[12] = (uint8_t)((g_totalLen >> 16) & 0xFFu);
    ent[13] = (uint8_t)((g_totalLen >> 24) & 0xFFu);
    ent[14] = 0xFF;
    ent[15] = 0xFF;

    if (!safeFlashErase(MBR_ADDR, sizeof(g_sectorBuf)) ||
        !safeFlashWrite(MBR_ADDR, g_sectorBuf, sizeof(g_sectorBuf))) {
        otaUI.showError("MBR ERR");
        BLE.sendText("ERR\n");
        g_state = OTA_IDLE;
        return;
    }

    g_state = OTA_DONE;
    otaUI.showDone("UPDATED!");
    BLE.sendText("DONE\n");
    Serial.println(F("[OTA] MBR updated -> Slot B (0x030000). Rebooting..."));
    delay(1500);
    rom_pmu_force_reboot();
}

void onBleConnect(uint16_t conn_h) {
    Serial.print(F("[BLE] Connected handle="));
    Serial.println(conn_h);
    if (g_state == OTA_IDLE) {
        otaUI.setStatus("Connected", JD9850_GREEN);
    }
}

void onBleDisconnect(uint16_t conn_h) {
    (void)conn_h;
    Serial.println(F("[BLE] Disconnected"));
    if (g_state != OTA_DONE) {
        g_state = OTA_IDLE;
        otaUI.setStatus("Waiting BLE...", JD9850_LIGHTGREY);
        BLE.startAdvertising(100);
    }
}

void onBleWrite(const uint8_t *data, uint16_t len) {
    if (!data || len == 0) return;
    uint8_t cmd = data[0];

    if (cmd == 0x01 && len >= 7) {
        uint32_t fwLen = (uint32_t)data[1] | ((uint32_t)data[2] << 8) |
                         ((uint32_t)data[3] << 16) | ((uint32_t)data[4] << 24);
        uint16_t crc   = (uint16_t)data[5] | ((uint16_t)data[6] << 8);

        if (fwLen < 64 || fwLen > OTA_MAX_SIZE) {
            BLE.sendText("ERR_LEN\n");
            return;
        }

        uint32_t eraseLen = (fwLen + 0xFFFu) & ~0xFFFu;
        otaUI.begin("BLE OTA");
        otaUI.setStatus("Erasing...", JD9850_YELLOW);
        if (!safeFlashErase(OTA_SLOT_ADDR, eraseLen)) {
            otaUI.showError("ERASE ERR");
            BLE.sendText("ERR\n");
            return;
        }

        g_totalLen     = fwLen;
        g_expectedCrc  = crc;
        g_rxBytes      = 0;
        g_flashWritten = 0;
        g_pageFill     = 0;
        g_state        = OTA_RECEIVING;

        otaUI.setStatus("Downloading...", JD9850_CYAN);
        BLE.sendText("OK\n");
        Serial.print(F("[OTA] Start len="));
        Serial.print(fwLen);
        Serial.print(F(" crc=0x"));
        Serial.println(crc, HEX);
    } else if (cmd == 0x02 && g_state == OTA_RECEIVING && len > 1) {
        const uint8_t *p = &data[1];
        uint16_t rem = len - 1;
        while (rem > 0) {
            uint16_t space = (uint16_t)(sizeof(g_pageBuf) - g_pageFill);
            uint16_t take  = (rem < space) ? rem : space;
            memcpy(&g_pageBuf[g_pageFill], p, take);
            g_pageFill += take;
            g_rxBytes  += take;
            p          += take;
            rem        -= take;

            if (g_pageFill == sizeof(g_pageBuf)) {
                if (!flushPageBuffer()) {
                    otaUI.showError("WRITE ERR");
                    BLE.sendText("ERR\n");
                    g_state = OTA_IDLE;
                    return;
                }
            }
        }
        otaUI.update(g_rxBytes, g_totalLen);
    } else if (cmd == 0x03 && g_state == OTA_RECEIVING) {
        g_state = OTA_COMMIT_PENDING;
    }
}

void setup() {
    Serial.begin(115200);
    tft.begin(24000000);

    otaUI.begin("BLE OTA");
    otaUI.setStatus("Init BLE...", JD9850_YELLOW);

    BLE.onConnect(onBleConnect);
    BLE.onDisconnect(onBleDisconnect);
    BLE.onWrite(onBleWrite);

    if (!BLE.begin("FitPro-OTA") || !BLE.addUartService() || !BLE.startAdvertising(100)) {
        otaUI.showError("BLE FAIL");
        Serial.println(F("[OTA] BLE init/adv failed!"));
        return;
    }

    otaUI.setStatus("Waiting BLE...", JD9850_LIGHTGREY);
    Serial.println(F("[OTA] Ready! Advertising as FitPro-OTA"));
}

void loop() {
    BLE.poll();

    if (g_state == OTA_RECEIVING) {
        otaUI.tick();
    } else if (g_state == OTA_COMMIT_PENDING) {
        handleOtaCommit();
    }
}
