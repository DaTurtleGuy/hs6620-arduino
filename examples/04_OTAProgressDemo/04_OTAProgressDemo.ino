/*
 * 04_OTAProgressDemo — Animated OTA Download Progress Bar Demo (SRAM-only)
 *
 * Simulates a 90 KB BLE firmware update on the JD9850 80x160 TFT display
 * with a flicker-free animated shimmer progress bar, bobbing download icon,
 * CRC verification step, green checkmark, and haptic buzz.
 *
 * Tap the capacitive touch button (GPIO14) at any time to replay!
 */
#include <JD9850.h>
#include <OTAProgressUI.h>

JD9850 tft;
OTAProgressUI otaUI(tft);

static const uint32_t FAKE_FW_SIZE = 90u * 1024u; /* 90 KB typical app image */

void buzz(uint16_t ms) {
    digitalWrite(PIN_MOTOR, HIGH);
    delay(ms);
    digitalWrite(PIN_MOTOR, LOW);
}

void runSimulatedOTA() {
    Serial.println(F("[OTA Demo] Starting simulated 90 KB BLE OTA download..."));
    otaUI.begin("BLE OTA");
    otaUI.setStatus("Downloading...", JD9850_CYAN);

    uint32_t rx = 0;
    while (rx < FAKE_FW_SIZE) {
        /* Simulate variable BLE MTU packet bursts (180..480 bytes) */
        uint32_t chunk = (uint32_t)random(180, 480);
        rx += chunk;
        if (rx > FAKE_FW_SIZE) rx = FAKE_FW_SIZE;

        otaUI.update(rx, FAKE_FW_SIZE);
        delay(25);
    }

    otaUI.setStatus("Check CRC...", JD9850_YELLOW);
    for (int i = 0; i < 14; i++) {
        otaUI.tick();
        delay(50);
    }

    otaUI.showDone("UPDATED!");
    buzz(60);
    delay(80);
    buzz(40);
    Serial.println(F("[OTA Demo] Complete! Tap touch button to replay."));
}

void setup() {
    Serial.begin(115200);
    pinMode(PIN_TOUCH, INPUT_PULLUP);
    pinMode(PIN_MOTOR, OUTPUT);
    digitalWrite(PIN_MOTOR, LOW);

    tft.begin(24000000);
    runSimulatedOTA();
}

void loop() {
    if (digitalRead(PIN_TOUCH) == LOW) {
        delay(30); /* debounce */
        while (digitalRead(PIN_TOUCH) == LOW) { delay(10); }
        runSimulatedOTA();
    }
    delay(20);
}
