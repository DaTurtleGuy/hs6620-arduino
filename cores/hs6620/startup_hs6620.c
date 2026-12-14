/*
 * HS6620C Cortex-M3 Startup & Vector Table
 *
 * - Places mandatory HS6620 A4 ROM version magic (0x66200400) at vec[13] (+0x34)
 *   so images are directly valid for sf_boot flash booting as well as SWD SRAM boot.
 * - Populates IRQ[0..31] with the verified Boot ROM IRQ handlers so ROM BLE,
 *   PMU wakeup, GPIO callbacks, UART, and app_timer work seamlessly.
 * - Calls rom_co_cpu_resume_check() as the very first instruction in Reset_Handler
 *   for deep-sleep SRAM retention resume support.
 */
#include <stdint.h>
#include "hs6620_rom.h"

extern uint32_t _estack;
extern uint32_t _sidata;
extern uint32_t _sdata;
extern uint32_t _edata;
extern uint32_t _sbss;
extern uint32_t _ebss;

extern void (*__preinit_array_start[])(void);
extern void (*__preinit_array_end[])(void);
extern void (*__init_array_start[])(void);
extern void (*__init_array_end[])(void);

extern int main(void);

void Default_Handler(void) {
    while (1) {
        __asm__ volatile ("wfi");
    }
}

void Fault_Rescue_Handler(void) {
    *(volatile uint32_t *)0x2001DFFCu = 0x4F544152u; /* "OTAR" -> enter OTA Rescue Mode on reboot */
    rom_pmu_force_reboot();
    while (1) {}
}

void NMI_Handler(void)        __attribute__((weak, alias("Default_Handler")));
void HardFault_Handler(void)  __attribute__((weak, alias("Fault_Rescue_Handler")));
void MemManage_Handler(void)  __attribute__((weak, alias("Fault_Rescue_Handler")));
void BusFault_Handler(void)   __attribute__((weak, alias("Fault_Rescue_Handler")));
void UsageFault_Handler(void) __attribute__((weak, alias("Fault_Rescue_Handler")));
void SVC_Handler(void)        __attribute__((weak, alias("Default_Handler")));
void DebugMon_Handler(void)   __attribute__((weak, alias("Default_Handler")));
void PendSV_Handler(void)     __attribute__((weak, alias("Default_Handler")));
void SysTick_Handler(void)    __attribute__((weak, alias("Default_Handler")));

void Reset_Handler(void);

typedef void (*isr_fn_t)(void);

__attribute__((section(".isr_vector"), used))
const isr_fn_t g_pfnVectors[48] = {
    (isr_fn_t)&_estack,         /*  0: Initial SP */
    Reset_Handler,              /*  1: Reset */
    NMI_Handler,                /*  2: NMI */
    HardFault_Handler,          /*  3: HardFault */
    MemManage_Handler,          /*  4: MemManage */
    BusFault_Handler,           /*  5: BusFault */
    UsageFault_Handler,         /*  6: UsageFault */
    0,                          /*  7: Reserved */
    0,                          /*  8: Reserved */
    0,                          /*  9: Reserved */
    0,                          /* 10: Reserved */
    SVC_Handler,                /* 11: SVCall */
    DebugMon_Handler,           /* 12: DebugMon */
    (isr_fn_t)0x66200400u,      /* 13: MANDATORY HS6620 A4 ROM version magic (+0x34) */
    PendSV_Handler,             /* 14: PendSV */
    SysTick_Handler,            /* 15: SysTick */

    /* External IRQs 0..31 — wired to HS6620 A4 Boot ROM handlers */
    (isr_fn_t)0x08019291u,      /* IRQ 0:  ROM BT_IRQHandler (BLE Baseband) */
    (isr_fn_t)0x080193FBu,      /* IRQ 1:  ROM BLE Radio / Modem */
    (isr_fn_t)0x080163F3u,      /* IRQ 2:  ROM RTC / Sleep Timer */
    (isr_fn_t)0x080372C9u,      /* IRQ 3:  ROM Stub */
    (isr_fn_t)0x080372C9u,      /* IRQ 4:  ROM Stub */
    (isr_fn_t)0x080372C9u,      /* IRQ 5:  ROM Stub */
    (isr_fn_t)0x080372C9u,      /* IRQ 6:  ROM Stub */
    Default_Handler,            /* IRQ 7 */
    (isr_fn_t)0x0801129Du,      /* IRQ 8:  ROM UART0 */
    (isr_fn_t)0x080112A1u,      /* IRQ 9:  ROM UART1 */
    (isr_fn_t)0x08016697u,      /* IRQ 10: ROM Peripheral */
    (isr_fn_t)0x08010D53u,      /* IRQ 11: ROM PMU / Wakeup */
    (isr_fn_t)0x08015EE3u,      /* IRQ 12: ROM Peripheral */
    (isr_fn_t)0x080372C9u,      /* IRQ 13: ROM Stub */
    (isr_fn_t)0x080372C9u,      /* IRQ 14: ROM Stub */
    Default_Handler,            /* IRQ 15 */
    (isr_fn_t)0x080372C9u,      /* IRQ 16: ROM Stub */
    (isr_fn_t)0x080372C9u,      /* IRQ 17: ROM Stub */
    (isr_fn_t)0x080372C9u,      /* IRQ 18: ROM Stub */
    (isr_fn_t)0x080372C9u,      /* IRQ 19: ROM Stub */
    (isr_fn_t)0x08017181u,      /* IRQ 20: ROM SPI/DMA */
    (isr_fn_t)0x080171B7u,      /* IRQ 21: ROM SPI/DMA */
    (isr_fn_t)0x080372C9u,      /* IRQ 22: ROM Stub */
    Default_Handler,            /* IRQ 23 */
    Default_Handler,            /* IRQ 24 */
    Default_Handler,            /* IRQ 25 */
    (isr_fn_t)0x0800F699u,      /* IRQ 26: ROM GPIO0 (GPIO 0..15) */
    (isr_fn_t)0x0800F6D3u,      /* IRQ 27: ROM GPIO1 (GPIO 16..31) */
    (isr_fn_t)0x0801772Du,      /* IRQ 28: ROM Timer 0 */
    (isr_fn_t)0x08017735u,      /* IRQ 29: ROM Timer 1 */
    (isr_fn_t)0x0801773Bu,      /* IRQ 30: ROM Timer 2 */
    Default_Handler,            /* IRQ 31 */
};

void Reset_Handler_C(void) {
    /* 0. Mask IRQs and clear any NVIC enables/pending flags left over from Boot ROM */
    __asm__ volatile ("cpsid i" ::: "memory");
    *(volatile uint32_t *)0xE000E180u = 0xFFFFFFFFu; /* NVIC->ICER[0] */
    *(volatile uint32_t *)0xE000E280u = 0xFFFFFFFFu; /* NVIC->ICPR[0] */

    /* 1. Point Cortex-M3 SCB->VTOR to our vector table */
    *(volatile uint32_t *)0xE000ED08u = (uint32_t)g_pfnVectors;

    /* 2. Copy .data if LMA != VMA */
    if (&_sidata != &_sdata) {
        uint32_t *src = &_sidata;
        uint32_t *dst = &_sdata;
        while (dst < &_edata) {
            *dst++ = *src++;
        }
    }

    /* 3. Zero .bss */
    uint32_t *bss = &_sbss;
    while (bss < &_ebss) {
        *bss++ = 0;
    }

    /* 4. Run C++ static constructors */
    for (void (**fn)(void) = __preinit_array_start; fn < __preinit_array_end; fn++) {
        (*fn)();
    }
    for (void (**fn)(void) = __init_array_start; fn < __init_array_end; fn++) {
        (*fn)();
    }

    /* 5. Enter Arduino main() */
    main();

    while (1) {
        __asm__ volatile ("wfi");
    }
}

__attribute__((naked))
void Reset_Handler(void) {
    /* CRITICAL: Deep-sleep resume check with ZERO stack/RAM writes beforehand */
    __asm__ volatile (
        "ldr r0, =0x08001E9D\n"
        "blx r0\n"
        "bl  Reset_Handler_C\n"
        "b   .\n"
    );
}
