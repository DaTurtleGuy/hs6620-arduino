/*
 * HS6620C Power Manager, Deep Sleep (~5 uA), Wakeup Pins & Charger Status
 */
#ifndef HS6620_POWER_H
#define HS6620_POWER_H

#include <Arduino.h>

enum HS6620ChargerStatus : uint8_t {
    CHARGER_UNPLUGGED = 0,
    CHARGER_CHARGING  = 1,
    CHARGER_FULL      = 2,
};

class HS6620PowerClass {
public:
    /* Enable or disable automatic deep sleep with SRAM retention */
    void enableDeepSleep(bool enable = true);
    bool isDeepSleepEnabled() const;

    /* Configure a GPIO pin to wake the watch from deep sleep */
    void setWakeupPin(uint8_t pin, bool wakeOnHigh);
    void disableWakeupPin(uint8_t pin);

    /* Register callback invoked on sleep entry & wakeup (restore SPI0 on LEAVE_TOP_HALF) */
    void onSleepEvent(co_power_sleep_event_cb_t cb);
    void onWakeupPin(pmu_wakeup_cb_t cb);

    /* Prevent / allow deep sleep during active peripherals (e.g. LCD or UART TX) */
    void preventSleep(uint32_t lockBit = 1u);
    void allowSleep(uint32_t lockBit = 1u);

    /* Run ROM power manager / wait for next BLE, timer, or GPIO wakeup event */
    void waitForEvent();

    /* Charger & battery helpers */
    HS6620ChargerStatus chargerStatus() const;
    bool isCharging() const { return chargerStatus() != CHARGER_UNPLUGGED; }

    /* Enter ~5 uA hardware deep sleep with glitch-filtering debounce on wakePin */
    void deepSleep(uint8_t wakePin = PIN_TOUCH, bool wakeOnHigh = false, uint16_t debounceMs = 40, bool wakeOnCharger = false);
    void hibernate(uint8_t wakePin = PIN_TOUCH, bool wakeOnHigh = false) { deepSleep(wakePin, wakeOnHigh); }

    /* Software resets */
    void reboot();
    void rebootToISP(); /* Reboots straight into Boot ROM SWD + UART ISP without holding BOOT=LOW */
};

extern HS6620PowerClass WatchPower;

#endif /* HS6620_POWER_H */
