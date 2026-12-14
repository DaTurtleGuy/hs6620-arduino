/*
 * 02_WatchDemo — FitPro LH716 (HS6620C) Interactive Watch Demo
 *
 * Uses:
 *  - JD9850 80x160 RGB565 TFT display (HS_SPI0 @ 24 MHz)
 *  - Capacitive touch button (GPIO14, active-LOW)
 *  - Vibration motor (GPIO12, active-HIGH)
 *  - Charger status (WatchPower / GPIO10)
 */
#include <JD9850.h>
#include <HS6620Power.h>

JD9850 tft;

uint8_t page = 0;
bool lastTouch = false;
uint32_t lastDrawMs = 0;

void buzz(uint16_t ms) {
    digitalWrite(PIN_MOTOR, HIGH);
    delay(ms);
    digitalWrite(PIN_MOTOR, LOW);
}

void drawHeader() {
    tft.fillRect(0, 0, 80, 18, JD9850_BLUE);
    tft.setTextSize(1);
    tft.setTextColor(JD9850_WHITE, JD9850_BLUE);
    tft.setCursor(4, 5);
    tft.print("LH716 OS");
    tft.setCursor(62, 5);
    tft.print(WatchPower.isCharging() ? "CHG" : "BAT");
}

void drawClockPage() {
    uint32_t sec = millis() / 1000;
    uint32_t m = (sec / 60) % 60;
    uint32_t s = sec % 60;

    tft.setTextSize(2);
    tft.setTextColor(JD9850_CYAN, JD9850_BLACK);
    tft.setCursor(10, 48);
    if (m < 10) tft.print('0');
    tft.print(m);
    tft.print(':');
    if (s < 10) tft.print('0');
    tft.print(s);

    tft.setTextSize(1);
    tft.setTextColor(JD9850_LIGHTGREY, JD9850_BLACK);
    tft.setCursor(6, 86);
    tft.print("Tap to cycle");
    tft.drawRect(4, 108, 72, 24, JD9850_GREEN);
    tft.setCursor(12, 116);
    tft.setTextColor(JD9850_GREEN, JD9850_BLACK);
    tft.print("HS6620C!");
}

void drawColorBarsPage() {
    static const uint16_t palette[7] = {
        JD9850_RED, JD9850_ORANGE, JD9850_YELLOW,
        JD9850_GREEN, JD9850_CYAN, JD9850_BLUE, JD9850_MAGENTA
    };
    for (int i = 0; i < 7; i++) {
        tft.fillRect(0, 20 + i * 20, 80, 20, palette[i]);
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(PIN_TOUCH, INPUT_PULLUP);
    pinMode(PIN_MOTOR, OUTPUT);
    digitalWrite(PIN_MOTOR, LOW);

    Serial.println(F("=== FitPro LH716 WatchDemo ==="));
    tft.begin(24000000);
    drawHeader();
    drawClockPage();
    buzz(40);
}

void loop() {
    bool touched = (digitalRead(PIN_TOUCH) == LOW);
    if (touched && !lastTouch) {
        buzz(25);
        page = (page + 1) % 2;
        tft.fillRect(0, 18, 80, 142, JD9850_BLACK);
        if (page == 0) drawClockPage();
        else drawColorBarsPage();
        Serial.print(F("Switched to page "));
        Serial.println(page);
    }
    lastTouch = touched;

    if (page == 0 && (millis() - lastDrawMs >= 500)) {
        lastDrawMs = millis();
        drawHeader();
        drawClockPage();
    }

    delay(20);
}
