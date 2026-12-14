/*
 * 03_BLEUart — FitPro LH716 (HS6620C) BLE Advertising + Deep Sleep Prototype
 *
 * NOTE: Compiles cleanly against the verified ROM SoftDevice S130/S132 v2
 * entry points; live RF verification on connected hardware is pending.
 */
#include <JD9850.h>
#include <HS6620BLE.h>
#include <HS6620Power.h>

JD9850 tft;

void onSleepTransition(co_power_sleep_state_t state, co_power_status_t status) {
    (void)status;
    if (state == POWER_SLEEP_LEAVE_TOP_HALF) {
        /* Peripherals lose register state across deep sleep: restore HS_SPI0 */
        SPI.begin();
    }
}

void onBleConnect(uint16_t conn_h) {
    Serial.print(F("[BLE] Connected, handle="));
    Serial.println(conn_h);
    tft.setTextColor(JD9850_GREEN, JD9850_BLACK);
    tft.setCursor(4, 60);
    tft.println("CONNECTED   ");
}

void onBleDisconnect(uint16_t conn_h) {
    Serial.print(F("[BLE] Disconnected, handle="));
    Serial.println(conn_h);
    tft.setTextColor(JD9850_YELLOW, JD9850_BLACK);
    tft.setCursor(4, 60);
    tft.println("ADVERTISING ");
    BLE.startAdvertising(160);
}

void onBleWrite(const uint8_t *data, uint16_t len) {
    Serial.print(F("[BLE] RX ("));
    Serial.print(len);
    Serial.print(F(" B): "));
    Serial.write(data, len);
    Serial.println();
}

void setup() {
    Serial.begin(115200);
    tft.begin();
    tft.setTextSize(1);
    tft.setTextColor(JD9850_CYAN, JD9850_BLACK);
    tft.setCursor(4, 10);
    tft.println("HS6620 BLE");

    /* Configure deep sleep wakeup on touch button (GPIO14 LOW) & charger (GPIO10 HIGH) */
    WatchPower.setWakeupPin(PIN_TOUCH, false);
    WatchPower.setWakeupPin(PIN_VBUS, true);
    WatchPower.onSleepEvent(onSleepTransition);

    BLE.onConnect(onBleConnect);
    BLE.onDisconnect(onBleDisconnect);
    BLE.onWrite(onBleWrite);

    if (BLE.begin("FitPro-DIY") && BLE.startAdvertising(160)) {
        tft.setTextColor(JD9850_YELLOW, JD9850_BLACK);
        tft.setCursor(4, 60);
        tft.println("ADVERTISING");
        Serial.println(F("[BLE] Advertising as FitPro-DIY"));
    } else {
        tft.setTextColor(JD9850_RED, JD9850_BLACK);
        tft.setCursor(4, 60);
        tft.println("BLE INIT ERR");
        Serial.println(F("[BLE] Init failed"));
    }
}

void loop() {
    BLE.poll();
}
