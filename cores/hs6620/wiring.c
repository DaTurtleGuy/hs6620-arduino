/*
 * HS6620C Core Timing & Initialization (SysTick 1 kHz + ROM delay)
 */
#include "Arduino.h"

/* ARM Cortex-M3 SysTick registers */
#define SYST_CSR    (*(volatile uint32_t *)0xE000E010u)
#define SYST_RVR    (*(volatile uint32_t *)0xE000E014u)
#define SYST_CVR    (*(volatile uint32_t *)0xE000E018u)

#define SYST_CSR_ENABLE     (1u << 0)
#define SYST_CSR_TICKINT    (1u << 1)
#define SYST_CSR_CLKSOURCE  (1u << 2)
#define SYST_CSR_COUNTFLAG  (1u << 16)

static volatile uint32_t g_millis_count = 0;

void SysTick_Handler(void) {
    g_millis_count++;
}

unsigned long millis(void) {
    return g_millis_count;
}

unsigned long micros(void) {
    uint32_t m1, m2, cvr;
    uint32_t reload = (F_CPU / 1000u) - 1u;

    do {
        m1 = g_millis_count;
        cvr = SYST_CVR;
        m2 = g_millis_count;
    } while (m1 != m2);

    /* NOTE: the divide below is a runtime div per call (~30 cycles on M3).
     * F_CPU is a multiple of 1 MHz (24 MHz), so this could be a multiply by
     * the reciprocal — only bother if profiling says micros() is hot. */
    uint32_t elapsed_ticks = reload - cvr;
    uint32_t sub_us = elapsed_ticks / (F_CPU / 1000000u);
    return (m1 * 1000u) + sub_us;
}

void yield(void) __attribute__((weak));
void yield(void) {
    /* Pump background BLE OTA + cooperative tasks */
    hs6620_ota_poll();
}

void delay(unsigned long ms) {
    if (ms == 0) {
        yield();
        return;
    }
    uint32_t start = millis();
    while ((uint32_t)(millis() - start) < ms) {
        yield();
    }
}

void delayMicroseconds(unsigned int us) {
    if (us == 0) return;
    rom_co_delay_us(us);
}

static void hs6620_system_clock_init(void) {
    /* PSO CPU clock config (app 0x048a..0x049e) */
    *(volatile uint32_t *)0x40001004u = (*(volatile uint32_t *)0x40001004u & ~6u) | 2u;
    *(volatile uint32_t *)0x4000100Cu = 1u;
    __asm__ volatile ("nop\nnop\nnop");

    rom_sys_init_1();

    /* PMU & BLE timing setup (app 0x04aa..0x04e4) */
    *(volatile uint32_t *)0x400E0020u = 0u;
    *(volatile uint32_t *)0x400E0058u = 0xFFFFFFFFu;
    *(volatile uint32_t *)0x400E0018u = (*(volatile uint32_t *)0x400E0018u & ~0x30000u) | 0x10000u;
    rom_sys_init_2(10u);
    *(volatile uint32_t *)0x400E00ECu |= 4u;
    *(volatile uint32_t *)0x400E00ECu &= ~2u;
    rom_sys_init_3(*(volatile uint32_t *)0x40004000u);

    /* Enable 32 kHz / BLE clock & start 24 MHz external crystal XTAL24M (app 0x03e0..0x0472) */
    *(volatile uint32_t *)0x40001008u &= ~2u;
    *(volatile uint32_t *)0x4000100Cu = 1u;
    __asm__ volatile ("nop\nnop\nnop");

    *(volatile uint32_t *)0x400E000Cu &= ~0x10000u;
    *(volatile uint32_t *)0x400E0000u &= ~0x100000u;
    *(volatile uint32_t *)0x400E0000u |= 0x1000000u;
    for (uint32_t t = 0; t < 200000u; t++) {
        if (*(volatile uint32_t *)0x400E000Cu & 0x40000u) break; /* XTAL24M ready */
    }
    *(volatile uint32_t *)0x400E0024u = (*(volatile uint32_t *)0x400E0024u & ~0x40000080u) | 0x80u;

    /* Configure 32 kHz BLE sleep/tick timer at 0x400F0000 (app 0x0430..0x0470) */
    volatile uint32_t *tim_stat = (volatile uint32_t *)0x400F0000u;
    volatile uint32_t *tim_ctrl = (volatile uint32_t *)0x400F000Cu;
    for (uint32_t t = 0; t < 100000u && ((*tim_stat & 0x80u) == 0); t++) {}
    *tim_ctrl &= ~0x80000000u;
    for (uint32_t t = 0; t < 100000u && ((*tim_stat & 0x80u) == 0); t++) {}
    *tim_ctrl = (*tim_ctrl & 0xFFFF0000u) | 0x7FFFu;
    for (uint32_t t = 0; t < 100000u && ((*tim_stat & 0x80u) == 0); t++) {}
    *tim_ctrl |= 0x80000000u;
}

void init(void) {
    /* Bring up 24 MHz crystal (XTAL24M) & 32 kHz BLE clocks on cold SPI Flash boot */
    hs6620_system_clock_init();

    /* Enable GPIO0 & GPIO1 peripheral clocks in Boot ROM */
    rom_gpio_open();

    /* Configure Cortex-M3 SysTick priority (0x40 in SHPR3[31:24]) and 1 ms tick */
    *(volatile uint32_t *)0xE000ED20u =
        (*(volatile uint32_t *)0xE000ED20u & 0x00FFFFFFu) | 0x40000000u;
    SYST_CSR = 0;
    SYST_RVR = (F_CPU / 1000u) - 1u;
    SYST_CVR = 0;
    SYST_CSR = SYST_CSR_CLKSOURCE | SYST_CSR_TICKINT | SYST_CSR_ENABLE;

    /* Enable interrupts */
    interrupts();
}
