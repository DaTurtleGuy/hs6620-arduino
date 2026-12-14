/*
 * HS6620C Power Manager implementation
 */
#include "HS6620Power.h"

void HS6620PowerClass::enableDeepSleep(bool enable) {
    rom_co_power_sleep_enable(enable);
}

bool HS6620PowerClass::isDeepSleepEnabled() const {
    return rom_co_power_sleep_is_enabled();
}

void HS6620PowerClass::setWakeupPin(uint8_t pin, bool wakeOnHigh) {
    if (pin >= 32) return;
    rom_pmu_wakeup_pin_set(1u << pin, wakeOnHigh ? PMU_PIN_WAKEUP_HIGH_LEVEL : PMU_PIN_WAKEUP_LOW_LEVEL);
}

void HS6620PowerClass::disableWakeupPin(uint8_t pin) {
    if (pin >= 32) return;
    rom_pmu_wakeup_pin_set(1u << pin, PMU_PIN_WAKEUP_DISABLE);
}

void HS6620PowerClass::onSleepEvent(co_power_sleep_event_cb_t cb) {
    rom_co_power_register_sleep_event(cb);
}

void HS6620PowerClass::onWakeupPin(pmu_wakeup_cb_t cb) {
    rom_pmu_wakeup_pin_register_cb(cb, cb);
}

void HS6620PowerClass::preventSleep(uint32_t lockBit) {
    rom_pmu_lowpower_prevent(lockBit);
}

void HS6620PowerClass::allowSleep(uint32_t lockBit) {
    rom_pmu_lowpower_allow(lockBit);
}

void HS6620PowerClass::waitForEvent() {
    rom_sd_app_evt_wait();
}

HS6620ChargerStatus HS6620PowerClass::chargerStatus() const {
    uint32_t st = rom_pmu_charger_status();
    if (st == 1) return CHARGER_CHARGING;
    if (st == 2) return CHARGER_FULL;
    return CHARGER_UNPLUGGED;
}

void HS6620PowerClass::deepSleep(uint8_t wakePin, bool wakeOnHigh, uint16_t debounceMs, bool wakeOnCharger) {
    uint8_t activeLevel = wakeOnHigh ? HIGH : LOW;

    /* Wait until wake pin returns to idle state before arming wakeup */
    if (wakePin < 32) {
        while (digitalRead(wakePin) == activeLevel) {
            delay(10);
        }
        delay(150);
    }

    /* Stop SysTick so timer IRQs don't wake us */
    *(volatile uint32_t *)0xE000E010u = 0u; /* SYST_CSR = 0 */

    for (;;) {
        /* Mask and clear all non-PMU NVIC IRQs */
        *(volatile uint32_t *)0xE000E180u = 0xFFFFFFFFu; /* NVIC->ICER[0] */
        *(volatile uint32_t *)0xE000E280u = 0xFFFFFFFFu; /* NVIC->ICPR[0] */

        /* Disable any stale wakeup pins first */
        rom_pmu_wakeup_pin_set(0xFFFFFFFFu, PMU_PIN_WAKEUP_DISABLE);

        /* Configure wake pin exactly like stock FitPro (app 0xe524) */
        if (wakePin < 32) {
            uint32_t mask = (1u << wakePin);
            hs6620_pinmux_set(wakePin, 28u);
            rom_pmu_pin_mode_set(mask, wakeOnHigh ? PMU_PIN_MODE_PD : PMU_PIN_MODE_PU);
            rom_gpio_set_direction(mask, 0u);
            rom_gpio_set_interrupt(mask, 2u); /* Both edges */
            rom_pmu_wakeup_pin_set(mask, wakeOnHigh ? PMU_PIN_WAKEUP_HIGH_LEVEL : PMU_PIN_WAKEUP_LOW_LEVEL);
        }

        if (wakeOnCharger) {
            rom_pmu_pin_mode_set(1u << PIN_VBUS, PMU_PIN_MODE_PD);
            rom_pmu_wakeup_pin_set(1u << PIN_VBUS, PMU_PIN_WAKEUP_HIGH_LEVEL);
        }

        /* Enter verified ~5 uA deep sleep with SRAM retention (app 0x7fd4 / 0x7e3a..0x7e46) */
        noInterrupts();
        *(volatile uint32_t *)0xE000ED10u |= 4u;  /* SCB->SCR |= SLEEPDEEP */
        rom_pmu_lowpower_enter(POWER_ACTIVE);     /* r0 = 0: deep sleep w/ PMU GPIO wakeup */
        rom_co_cpu_suspend();                     /* Suspends here (~5 uA); wakes on wakePin! */

        /* Resumed cleanly via Reset_Handler -> rom_co_cpu_resume_check() */
        *(volatile uint32_t *)0xE000ED10u &= ~4u;
        rom_pmu_lowpower_leave(POWER_ACTIVE);
        rom_gpio_open();

        /* Filter brief capacitive / shake glitches without waking the LCD! */
        bool realWake = true;
        if (wakePin < 32 && debounceMs > 0) {
            if (wakeOnCharger && digitalRead(PIN_VBUS) == HIGH) {
                realWake = true;
            } else {
                for (uint16_t i = 0; i < debounceMs; i++) {
                    if (digitalRead(wakePin) != activeLevel) {
                        realWake = false;
                        break;
                    }
                    rom_co_delay_ms(1);
                }
            }
        }

        if (realWake) {
            rom_pmu_force_reboot(); /* Clean fast restart -> LCD + BLE OTA 100% fresh */
            for (;;) {}
        }
        /* Brief glitch (< debounceMs): loop immediately back into ~5 uA deep sleep! */
    }
}

void HS6620PowerClass::reboot() {
    rom_pmu_force_reboot();
    while (1) {}
}

void HS6620PowerClass::rebootToISP() {
    rom_pmu_force_into_ota_isp_mode();
    while (1) {}
}

HS6620PowerClass WatchPower;
