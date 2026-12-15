/*
 * HS6620C Analog I/O (GP-ADC + PWM fallback)
 *
 * analogRead(PIN_VBAT/A0) is LIVE: GP-ADC sequence RE'd from stock
 * app 0x7624 (see hs6620_adc.c). Other pins: only GPIO0-7 are ADC-capable
 * per datasheet, and only GPIO2 is wired to the battery divider on LH716,
 * so non-VBAT pins still return 0.
 */
#include "Arduino.h"
#include "hs6620_adc.h"

static int g_adc_bits = 10;

void analogReadResolution(int bits) {
    if (bits < 8) bits = 8;
    if (bits > 12) bits = 12;
    g_adc_bits = bits;
}

int analogRead(uint8_t pin) {
    /* Only the battery divider (GPIO2) is wired on LH716. */
    if (pin != PIN_VBAT && pin != A0 && pin != 2) return 0;
    int raw = hs6620_battery_raw(); /* nominal 10-bit domain (~585..1026) */
    if (raw < 0) return 0;
    if (g_adc_bits == 10) return raw > 1023 ? 1023 : raw;
    /* Scale nominal-10-bit raw to requested resolution */
    long v = (long)raw * (((1 << g_adc_bits) - 1)) / 1023L;
    long full = (1L << g_adc_bits) - 1L;
    if (v < 0) v = 0;
    if (v > full) v = full;
    return (int)v;
}

void analogWrite(uint8_t pin, int val) {
    /* Simple digital threshold fallback until hardware TIM1/TIM2 PWM is wired */
    pinMode(pin, OUTPUT);
    digitalWrite(pin, (val >= 128) ? HIGH : LOW);
}
