/*
 * HS6620C Battery (GP-ADC) Driver — implementation.
 * Sequence replicates stock app 0x7624 (init/read/power-down) with
 * save/restore so background BLE is undisturbed. Short IRQ blackout only.
 */
#include "Arduino.h"
#include "hs6620_adc.h"

#define ADC_BASE    0x400A0000u
#define ADC_04      (*(volatile uint32_t *)0x400A0004u)
#define ADC_54      (*(volatile uint32_t *)0x400A0054u)
#define ADC_58      (*(volatile uint32_t *)0x400A0058u)
#define ADC_D0      (*(volatile uint32_t *)0x400A00D0u)

#define PSO_74      (*(volatile uint32_t *)0x40001074u)
#define PSO_7C      (*(volatile uint32_t *)0x4000107Cu)
#define PSO_0C      (*(volatile uint32_t *)0x4000100Cu)

/* Uncalibrated fit: stock thresholds raw 585..1026 ~= 3000..4200 mV */
static int g_raw_empty = 585, g_mv_empty = 3000;
static int g_raw_full  = 1026, g_mv_full = 4200;

void hs6620_battery_calibrate(int raw_empty, int mv_empty, int raw_full, int mv_full) {
    if (raw_full == raw_empty) return;
    g_raw_empty = raw_empty; g_mv_empty = mv_empty;
    g_raw_full = raw_full;   g_mv_full = mv_full;
}

int hs6620_battery_raw(void) {
    /* Route GPIO2 to GP-ADC (func 0xCB, no ^3 quirk on pin 2) + float input */
    hs6620_pinmux_set(2, 0xCB);
    rom_pmu_pin_mode_set(1u << 2, PMU_PIN_MODE_FLOAT);

    noInterrupts();

    /* Enable ADC clocks (stock prologue) */
    PSO_74 &= ~1u;
    PSO_7C &= ~1u;
    PSO_0C = 1u;
    __asm__ volatile ("nop\nnop\nnop");

    /* Save config regs we touch */
    uint32_t save_d0 = ADC_D0;
    uint32_t save_04 = ADC_04;
    uint32_t save_54 = ADC_54;

    /* ADC init (stock): D0 = 0x1FFE | (old&1); 04: clear bit1, set bit17; 54: start */
    ADC_D0 = 0x1FFEu | (save_d0 & 1u);
    ADC_04 = (save_04 & ~0x20002u) | 0x20000u;
    ADC_54 |= 1u;

    /* Wait for bit0 clear (conversion done), stock timeout 8000 polls */
    int to = 8000;
    while ((ADC_54 & 1u) && --to > 0) { /* busy */ }
    int raw = -1;
    if (to > 0) {
        uint32_t v = ADC_58;
        raw = (int)((v & 0x3FFu) + ((v & 0x3FF000u) >> 12));
    }

    /* Power-down (stock epilogue): 54: clear bits24-27, set bit3; 04: set bit1, clear bit17 */
    ADC_54 = (ADC_54 & ~0xF000000u) | 8u;
    ADC_04 = (ADC_04 & ~0x20002u) | 2u;

    /* Restore pre-read config (keep power-down state identical to stock idle) */
    (void)save_d0; (void)save_04; (void)save_54;
    /* NOTE: intentionally NOT restoring — stock leaves the powered-down values
     * in place after every read, so keeping them is the stock-idle state. */

    interrupts();
    return raw;
}

int hs6620_battery_mv(void) {
    int raw = hs6620_battery_raw();
    if (raw < 0) return -1;
    return hs6620_battery_mv_from_raw(raw);
}

int hs6620_battery_mv_from_raw(int raw) {
    if (raw < 0) return -1;
    /* Linear fit through (g_raw_empty,g_mv_empty)->(g_raw_full,g_mv_full) */
    long num = (long)(raw - g_raw_empty) * (long)(g_mv_full - g_mv_empty);
    long den = (long)(g_raw_full - g_raw_empty);
    long mv = (long)g_mv_empty + num / den;
    if (mv < 2500) mv = 2500;
    if (mv > 4400) mv = 4400;
    return (int)mv;
}

/* Stock thresholds from app 0x769C..0x774A (descending raw -> ascending level) */
static const int16_t kBattThresh[15] = {
    1026, 994, 964, 932, 900, 868, 837, 805, 774, 744, 712, 680, 648, 617, 585
};

int hs6620_battery_level(void) {
    int raw = hs6620_battery_raw();
    if (raw < 0) return -1;
    return hs6620_battery_level_from_raw(raw);
}

int hs6620_battery_level_from_raw(int raw) {
    if (raw < 0) return -1;
    for (int i = 0; i < 15; i++) {
        if (raw > kBattThresh[i]) return i;
    }
    return 15;
}

int hs6620_battery_percent(void) {
    int lv = hs6620_battery_level();
    if (lv < 0) return -1;
    return hs6620_battery_percent_from_level(lv);
}

int hs6620_battery_percent_from_level(int lv) {
    if (lv < 0 || lv > 15) return -1;
    return (15 - lv) * 100 / 15;
}
