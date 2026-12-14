/*
 * Arduino main() entry point for HS6620C (with Always-On BLE OTA & Rescue Mode)
 */
#include "Arduino.h"

void initVariant(void) __attribute__((weak));
void initVariant(void) {}

int main(void) {
    init();
    initVariant();

    /* Check Rescue Mode: Fault flag OR Touch button (GPIO14) held LOW for 1.5s on boot */
    volatile uint32_t *rescue_flag = (volatile uint32_t *)0x2001DFFCu;
    bool rescue = (*rescue_flag == 0x4F544152u);
    *rescue_flag = 0;

    if (!rescue && digitalRead(PIN_TOUCH) == LOW) {
        uint32_t t0 = millis();
        bool stillHeld = true;
        while (millis() - t0 < 1500u) {
            if (digitalRead(PIN_TOUCH) != LOW) {
                stillHeld = false;
                break;
            }
        }
        if (stillHeld) {
            rescue = true;
        }
    }

    if (rescue && hs6620_ota_enabled()) {
        hs6620_ota_init(true); /* Never returns: stays in OTA Rescue Mode */
    }

    setup();

    if (hs6620_ota_enabled()) {
        hs6620_ota_init(false); /* Start background "FitPro-OTA" advertising */
    }

    for (;;) {
        loop();
        yield();
    }

    return 0;
}
