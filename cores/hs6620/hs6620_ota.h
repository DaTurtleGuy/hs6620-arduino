/*
 * Always-On Core BLE OTA + Rescue Mode for FitPro LH716 (HS6620C)
 */
#ifndef HS6620_OTA_H
#define HS6620_OTA_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Sketch/board opt-out hook: override with HS6620_DISABLE_OTA() or -DDISABLE_OTA */
bool hs6620_ota_enabled(void);

/* BLE OTA advertised name. Default "FitPro-OTA" (Tools -> OTA Name menu sets
 * -DHS6620_OTA_NAME via build.otaname). Sketch can also call
 * hs6620_ota_set_name() in initVariant() (runs before OTA bring-up). */
void hs6620_ota_set_name(const char *name);
const char *hs6620_ota_get_name(void);

/* Initialize always-on BLE OTA ("FitPro-OTA"). If rescueMode==true, never returns. */
void hs6620_ota_init(bool rescueMode);

/* Non-blocking background BLE OTA event pump (called from yield() / loop()) */
void hs6620_ota_poll(void);

/* True once the OTA module has run the full Boot ROM BLE bring-up (its own
 * 16 KB heap + event handler). HS6620BLE::begin() checks this to avoid
 * double-initializing the ROM stack. */
bool hs6620_ota_initialized(void);

#ifdef __cplusplus
}
#endif

#endif /* HS6620_OTA_H */
