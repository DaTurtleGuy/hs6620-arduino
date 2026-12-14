/*
 * Variant initialization for FitPro LH716-MB-V9.6 (HS6620C)
 */
#include "Arduino.h"

void initVariant(void) {
    /* Configure touch button & VBUS as safe inputs on boot */
    pinMode(PIN_TOUCH, INPUT_PULLUP);
    pinMode(PIN_VBUS, INPUT_PULLDOWN);
}
