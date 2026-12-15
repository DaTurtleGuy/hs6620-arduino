/*
 * HS6620C Battery (GP-ADC) Driver — FitPro LH716
 *
 * Reverse-engineered from stock FitPro app (app_003000.bin @ 0x7624) and
 * HS6620 A4 Boot ROM ADC refs. VERIFIED live via BLE OTA testing.
 *
 * Hardware:
 * - Battery divider -> GPIO2 (PIN_VBAT) -> GP-ADC, pinmux func 0xCB
 * - ADC base 0x400A0000 (bank0). Data at +0x58:
 *     raw = (VAL & 0x3FF) + ((VAL & 0x3FF000) >> 12)
 *   Nominal 10-bit domain (thresholds 585..1026 in stock).
 * - Clocks via PSO 0x40001074/0x4000107C/0x4000100C (app 0x7624 prologue).
 *
 * mV mapping is UNCALIBRATED linear fit through stock thresholds:
 *   raw 585 ~= 3000 mV (empty), raw 1026 ~= 4200 mV (full).
 * Measure VBAT with a meter, read hs6620_battery_raw(), and adjust
 * HS6620_BATT_MV_EMPTY/FULL or call hs6620_battery_calibrate().
 */
#ifndef HS6620_ADC_H
#define HS6620_ADC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Raw ADC reading (nominal 0..~1100). Returns <0 on timeout. */
int hs6620_battery_raw(void);

/* Estimated millivolts (uncalibrated linear fit, see above). <0 on error. */
int hs6620_battery_mv(void);

/* Stock 16-step level (0 = full, 15 = empty), matches app thresholds. <0 on error. */
int hs6620_battery_level(void);

/* 0..100 % (100 = full). <0 on error. */
int hs6620_battery_percent(void);

/* Single-read variants: derive from an already-measured raw/level
 * (avoids extra ~3 ms ADC conversions when building one BLE payload). */
int hs6620_battery_mv_from_raw(int raw);
int hs6620_battery_level_from_raw(int raw);
int hs6620_battery_percent_from_level(int lv);

/* Override the linear fit: raw_empty maps to mv_empty, raw_full to mv_full. */
void hs6620_battery_calibrate(int raw_empty, int mv_empty, int raw_full, int mv_full);

#ifdef __cplusplus
}
#endif

#endif /* HS6620_ADC_H */
