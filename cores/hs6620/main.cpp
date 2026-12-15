/*
 * Arduino main() entry point for HS6620C (with Always-On BLE OTA & Rescue Mode)
 */
#include "Arduino.h"

void initVariant(void) __attribute__((weak));
void initVariant(void) {}

int main(void) {
    init();
    initVariant();

    /* Boot ROM version check: the core hardcodes A4 ROM addresses (IRQ
     * handlers, BLE API table). A different silicon revision would fail in
     * bizarre ways — trap it here with a clean, explainable hang instead. */
    if (*(volatile uint32_t *)HS_ROM_VER_ADDR != 0x66200400u) {
        /* Wrong Boot ROM revision: blink the backlight 3x fast, then halt. */
        pinMode(PIN_LCD_BL, OUTPUT);
        for (int i = 0; i < 6; i++) {
            digitalWrite(PIN_LCD_BL, i & 1 ? LOW : HIGH);
            delay(120);
        }
        digitalWrite(PIN_LCD_BL, LOW);
        noInterrupts();
        for (;;) {} /* Hold BOOT=LOW + power-cycle to recover via SWD */
    }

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
        hs6620_ota_init(true); /* Stays in OTA Rescue Mode (hold touch 3s to reboot normal) */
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
