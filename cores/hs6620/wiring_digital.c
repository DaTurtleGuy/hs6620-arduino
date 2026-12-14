/*
 * HS6620C Digital I/O, Pinmux, Interrupts, Shift & Pulse
 */
#include "Arduino.h"

#define HS6620_PINMUX_GPIO_FUNC 28u

static voidFuncPtr g_gpio_callbacks[32];
static bool g_gpio_irq_registered = false;

static void hs6620_gpio_irq_dispatch(uint32_t mask) {
    for (uint8_t pin = 0; pin < 32 && mask != 0; pin++) {
        if (mask & (1u << pin)) {
            mask &= ~(1u << pin);
            if (g_gpio_callbacks[pin]) {
                g_gpio_callbacks[pin]();
            }
        }
    }
}

void hs6620_pinmux_set(uint8_t pin, uint8_t func) {
    if (pin >= 32) return;
    /* Hardware quirk verified on HS6620C: pin 9 and pins >= 15 require func ^ 3 */
    if (pin == 9 || pin >= 15) {
        func ^= 3u;
    }
    uint32_t idx = pin >> 2;
    uint32_t sh  = (pin & 3u) << 3;
    uint32_t v   = HS_PINMUX[idx];
    v &= ~(0xFFu << sh);
    v |= ((uint32_t)func & 0xFFu) << sh;
    HS_PINMUX[idx] = v;
}

void pinMode(uint8_t pin, uint8_t mode) {
    if (pin >= 32) return;
    uint32_t mask = (1u << pin);

    hs6620_pinmux_set(pin, HS6620_PINMUX_GPIO_FUNC);

    switch (mode) {
        case OUTPUT:
            rom_pmu_pin_mode_set(mask, PMU_PIN_MODE_FLOAT);
            rom_gpio_set_direction(mask, 0xFFFFFFFFu);
            break;
        case OUTPUT_OPENDRAIN:
            rom_pmu_pin_mode_set(mask, PMU_PIN_MODE_OD);
            rom_gpio_set_direction(mask, 0xFFFFFFFFu);
            break;
        case INPUT_PULLUP:
            rom_pmu_pin_mode_set(mask, PMU_PIN_MODE_PU);
            rom_gpio_set_direction(mask, 0u);
            break;
        case INPUT_PULLDOWN:
            rom_pmu_pin_mode_set(mask, PMU_PIN_MODE_PD);
            rom_gpio_set_direction(mask, 0u);
            break;
        case INPUT:
        default:
            rom_pmu_pin_mode_set(mask, PMU_PIN_MODE_FLOAT);
            rom_gpio_set_direction(mask, 0u);
            break;
    }
}

void digitalWrite(uint8_t pin, uint8_t val) {
    if (pin >= 32) return;
    rom_gpio_write(1u << pin, val ? 0xFFFFFFFFu : 0u);
}

int digitalRead(uint8_t pin) {
    if (pin >= 32) return LOW;
    return (rom_gpio_read(1u << pin) != 0) ? HIGH : LOW;
}

void attachInterrupt(uint8_t pin, voidFuncPtr callback, int mode) {
    if (pin >= 32 || !callback) return;

    if (!g_gpio_irq_registered) {
        rom_gpio_register_callback(hs6620_gpio_irq_dispatch);
        g_gpio_irq_registered = true;
    }

    g_gpio_callbacks[pin] = callback;

    /* HS6620 GPIO trigger codes: 0=falling, 1=rising, 2=both, 3=low, 4=high */
    uint32_t trig = 2u;
    if (mode == FALLING)     trig = 0u;
    else if (mode == RISING) trig = 1u;
    else if (mode == CHANGE) trig = 2u;

    rom_gpio_set_interrupt(1u << pin, trig);
}

void detachInterrupt(uint8_t pin) {
    if (pin >= 32) return;
    g_gpio_callbacks[pin] = NULL;
    rom_gpio_set_interrupt(1u << pin, 5u); /* Disable trigger */
}

void shiftOut(uint8_t dataPin, uint8_t clockPin, uint8_t bitOrder, uint8_t val) {
    for (uint8_t i = 0; i < 8; i++) {
        uint8_t b = (bitOrder == LSBFIRST) ? ((val >> i) & 1u) : ((val >> (7u - i)) & 1u);
        digitalWrite(dataPin, b);
        digitalWrite(clockPin, HIGH);
        digitalWrite(clockPin, LOW);
    }
}

uint8_t shiftIn(uint8_t dataPin, uint8_t clockPin, uint8_t bitOrder) {
    uint8_t value = 0;
    for (uint8_t i = 0; i < 8; i++) {
        digitalWrite(clockPin, HIGH);
        uint8_t b = (uint8_t)digitalRead(dataPin);
        if (bitOrder == LSBFIRST) {
            value |= (uint8_t)(b << i);
        } else {
            value |= (uint8_t)(b << (7u - i));
        }
        digitalWrite(clockPin, LOW);
    }
    return value;
}

unsigned long pulseIn(uint8_t pin, uint8_t state, unsigned long timeout) {
    uint32_t start = micros();
    while (digitalRead(pin) == state) {
        if ((uint32_t)(micros() - start) >= timeout) return 0;
    }
    while (digitalRead(pin) != state) {
        if ((uint32_t)(micros() - start) >= timeout) return 0;
    }
    uint32_t pulse_start = micros();
    while (digitalRead(pin) == state) {
        if ((uint32_t)(micros() - start) >= timeout) return 0;
    }
    return (uint32_t)(micros() - pulse_start);
}

unsigned long pulseInLong(uint8_t pin, uint8_t state, unsigned long timeout) {
    return pulseIn(pin, state, timeout);
}
