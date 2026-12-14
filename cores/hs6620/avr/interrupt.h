/* Compatibility stub for Arduino libraries that #include <avr/interrupt.h> */
#ifndef AVR_INTERRUPT_H
#define AVR_INTERRUPT_H
#ifndef cli
#define cli() __asm__ volatile ("cpsid i" ::: "memory")
#endif
#ifndef sei
#define sei() __asm__ volatile ("cpsie i" ::: "memory")
#endif
#endif
