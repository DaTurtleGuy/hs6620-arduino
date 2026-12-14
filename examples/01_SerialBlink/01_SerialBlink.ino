/*
 * 01_SerialBlink — Minimal Arduino sketch for FitPro LH716 (HS6620C)
 * Blinks the LCD backlight (GPIO3 / LED_BUILTIN) and prints uptime over UART1.
 */

void setup() {
    Serial.begin(115200);
    pinMode(LED_BUILTIN, OUTPUT);
    Serial.println(F("FitPro LH716 (HS6620C) Arduino Core Ready!"));
}

void loop() {
    static uint32_t count = 0;
    digitalWrite(LED_BUILTIN, HIGH);
    Serial.print(F("Tick #"));
    Serial.print(count++);
    Serial.print(F("  uptime="));
    Serial.print(millis());
    Serial.println(F(" ms"));
    delay(500);

    digitalWrite(LED_BUILTIN, LOW);
    delay(500);
}
