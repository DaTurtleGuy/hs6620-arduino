/*
 * HS6620C Analog I/O (GP-ADC + PWM fallback)
 */
#include "Arduino.h"

static int g_adc_bits = 10;

void analogReadResolution(int bits) {
    if (bits < 8) bits = 8;
    if (bits > 12) bits = 12;
    g_adc_bits = bits;
}

int analogRead(uint8_t pin) {
    /*
     * STUB — returns 0. GP-ADC is NOT wired up yet: the datasheet documents
     * the block but no register map, and the calibration path at
     * HS_ADC_BASE (0x400A0000) is unverified live on GPIO2 (PIN_VBAT).
     * Returns 0 safely instead of faulting. Do not rely on it.
     */
    (void)pin;
    (void)g_adc_bits;
    return 0;
}

void analogWrite(uint8_t pin, int val) {
    /* Simple digital threshold fallback until hardware TIM1/TIM2 PWM is wired */
    pinMode(pin, OUTPUT);
    digitalWrite(pin, (val >= 128) ? HIGH : LOW);
}
