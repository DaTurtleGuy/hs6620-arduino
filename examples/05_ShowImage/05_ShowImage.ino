/*
 * 05_ShowImage — Display outline.png on the FitPro LH716 (JD9850)
 *
 * - Single tap on touch button (GPIO14): 2-second visual countdown, then
 *   enters ~5 uA hardware deep sleep (active-LOW HR LEDs HIGH/PU, backlight LOW/PD).
 * - Tap touch button again (or plug in charger) to wake!
 */
#include <JD9850.h>
#include <HS6620Power.h>
#include "image_data.h"

JD9850 tft;

static bool     wasPressed  = false;
static uint32_t lastBlinkMs = 0;
static bool     hrLedOn     = false;

static void drawImage() {
    tft.setAddrWindow(0, 0, WATCH_LCD_WIDTH - 1, WATCH_LCD_HEIGHT - 1);
    tft.pushColors(IMG_UPRIGHT, (uint32_t)WATCH_LCD_WIDTH * WATCH_LCD_HEIGHT);
}

static void countdownAndDeepSleep() {
    /* Wait for finger release first */
    while (digitalRead(PIN_TOUCH) == LOW) {
        delay(10);
    }

    /* Turn active-LOW HR LEDs OFF (HIGH) immediately */
    digitalWrite(PIN_HR_LED1, HIGH);
    digitalWrite(PIN_HR_LED2, HIGH);

    /* 2-second countdown on screen so finger is well clear before sleep */
    tft.setTextSize(1);
    tft.setTextColor(JD9850_CYAN, JD9850_BLACK);
    for (int sec = 2; sec >= 1; sec--) {
        tft.fillRect(0, 134, 80, 14, JD9850_BLACK);
        tft.setCursor(10, 136);
        tft.print("Sleep ");
        tft.print(sec);
        tft.print("...");
        delay(1000);
    }

    /* Latch safe PMU pull states for deep sleep (HR LEDs active-LOW -> PU; BL active-HIGH -> PD) */
    digitalWrite(PIN_HR_LED1, HIGH);
    digitalWrite(PIN_HR_LED2, HIGH);
    rom_pmu_pin_mode_set((1u << PIN_HR_LED1) | (1u << PIN_HR_LED2), PMU_PIN_MODE_PU);

    rom_sd_ble_gap_adv_stop();
    tft.setSleep(true);
    rom_pmu_pin_mode_set(1u << PIN_LCD_BL, PMU_PIN_MODE_PD);

    /* Enter ~5 uA deep sleep; wakes cleanly on GPIO14 (touch) or GPIO10 (charger) */
    WatchPower.deepSleep(PIN_TOUCH, false);
}

void setup() {
    Serial.begin(115200);
    pinMode(PIN_TOUCH, INPUT_PULLUP);
    pinMode(PIN_HR_LED1, OUTPUT);
    pinMode(PIN_HR_LED2, OUTPUT);
    /* Active-LOW: start OFF (HIGH) */
    digitalWrite(PIN_HR_LED1, HIGH);
    digitalWrite(PIN_HR_LED2, HIGH);

    tft.begin(24000000);
    drawImage();
    Serial.println(F("05_ShowImage: tap touch button -> 2s countdown -> deep sleep"));
}

void loop() {
    bool pressed = (digitalRead(PIN_TOUCH) == LOW);
    if (pressed && !wasPressed) {
        delay(30); /* debounce */
        if (digitalRead(PIN_TOUCH) == LOW) {
            countdownAndDeepSleep();
        }
    }
    wasPressed = pressed;

    /* Blink active-LOW green HR LEDs at 1 Hz while awake */
    uint32_t now = millis();
    if (now - lastBlinkMs >= 500u) {
        lastBlinkMs = now;
        hrLedOn = !hrLedOn;
        digitalWrite(PIN_HR_LED1, hrLedOn ? LOW : HIGH);
        digitalWrite(PIN_HR_LED2, hrLedOn ? LOW : HIGH);
    }

    delay(20);
}
