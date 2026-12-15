/*
 * Arduino Core Header for HunterSun / OnMicro HS6620C (ARM Cortex-M3)
 */
#ifndef ARDUINO_H
#define ARDUINO_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "hs6620_rom.h"
#include "hs6620_ota.h"
#include "hs6620_adc.h"
#include "binary.h"

#define HS6620_DISABLE_OTA() extern "C" bool hs6620_ota_enabled(void) { return false; }
#include "pgmspace.h"
#include "avr/dtostrf.h"
#include "pins_arduino.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef ARDUINO
#define ARDUINO 10819
#endif
#ifndef ARDUINO_ARCH_HS6620
#define ARDUINO_ARCH_HS6620 1
#endif

#ifndef F_CPU
#define F_CPU 24000000UL
#endif

/* Digital levels & pin modes */
#define HIGH            0x1
#define LOW             0x0

#define INPUT           0x0
#define OUTPUT          0x1
#define INPUT_PULLUP    0x2
#define INPUT_PULLDOWN  0x3
#define OUTPUT_OPENDRAIN 0x4

/* Interrupt modes */
#define RISING          0x1
#define FALLING         0x2
#define CHANGE          0x3

/* Bit order */
#define LSBFIRST        0
#define MSBFIRST        1

/* Math constants */
#ifndef PI
#define PI              3.1415926535897932384626433832795
#endif
#ifndef HALF_PI
#define HALF_PI         1.5707963267948966192313216916398
#endif
#ifndef TWO_PI
#define TWO_PI          6.283185307179586476925286766559
#endif
#define DEG_TO_RAD      0.017453292519943295769236907684886
#define RAD_TO_DEG      57.295779513082320876798154814105
#define EULER           2.718281828459045235360287471352

#define SERIAL          0x0
#define DISPLAY         0x1

#ifndef min
#define min(a,b)        ((a)<(b)?(a):(b))
#endif
#ifndef max
#define max(a,b)        ((a)>(b)?(a):(b))
#endif
#ifndef abs
#define abs(x)          ((x)>0?(x):-(x))
#endif
#define constrain(amt,low,high) ((amt)<(low)?(low):((amt)>(high)?(high):(amt)))
#define round(x)        ((x)>=0?(long)((x)+0.5):(long)((x)-0.5))
#define radians(deg)    ((deg)*DEG_TO_RAD)
#define degrees(rad)    ((rad)*RAD_TO_DEG)
#define sq(x)           ((x)*(x))

/* Interrupt control (ARM Cortex-M3) */
#define interrupts()    __asm__ volatile ("cpsie i" ::: "memory")
#define noInterrupts()  __asm__ volatile ("cpsid i" ::: "memory")
#define cli()           noInterrupts()
#define sei()           interrupts()

#define clockCyclesPerMicrosecond()  (F_CPU / 1000000L)
#define clockCyclesToMicroseconds(a) ((a) / clockCyclesPerMicrosecond())
#define microsecondsToClockCycles(a) ((a) * clockCyclesPerMicrosecond())

#define lowByte(w)      ((uint8_t) ((w) & 0xff))
#define highByte(w)     ((uint8_t) ((w) >> 8))

#define bitRead(value, bit)            (((value) >> (bit)) & 0x01)
#define bitSet(value, bit)             ((value) |= (1UL << (bit)))
#define bitClear(value, bit)           ((value) &= ~(1UL << (bit)))
#define bitToggle(value, bit)          ((value) ^= (1UL << (bit)))
#define bitWrite(value, bit, bitvalue) ((bitvalue) ? bitSet(value, bit) : bitClear(value, bit))
#define bit(b)                         (1UL << (b))

typedef bool boolean;
typedef uint8_t byte;
typedef uint16_t word;

typedef void (*voidFuncPtr)(void);

/* Core lifecycle */
void init(void);
void initVariant(void);
void setup(void);
void loop(void);

/* Low-level HS6620 pinmux helper (handles pin==9 || pin>=15 func^3 hardware quirk) */
void hs6620_pinmux_set(uint8_t pin, uint8_t func);

/* Digital I/O */
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t val);
int  digitalRead(uint8_t pin);

/* Interrupts */
#define digitalPinToInterrupt(p) (p)
void attachInterrupt(uint8_t pin, voidFuncPtr callback, int mode);
void detachInterrupt(uint8_t pin);

/* Analog I/O */
int  analogRead(uint8_t pin);
void analogReadResolution(int bits);
void analogWrite(uint8_t pin, int val);

/* Timing */
unsigned long millis(void);
unsigned long micros(void);
void delay(unsigned long ms);
void delayMicroseconds(unsigned int us);
void yield(void);

/* Shift / Pulse */
unsigned long pulseIn(uint8_t pin, uint8_t state, unsigned long timeout);
unsigned long pulseInLong(uint8_t pin, uint8_t state, unsigned long timeout);
void shiftOut(uint8_t dataPin, uint8_t clockPin, uint8_t bitOrder, uint8_t val);
uint8_t shiftIn(uint8_t dataPin, uint8_t clockPin, uint8_t bitOrder);

#ifdef __cplusplus
} // extern "C"

#include "WCharacter.h"
#include "WString.h"
#include "Printable.h"
#include "Print.h"
#include "Stream.h"
#include "HardwareSerial.h"

/* WMath C++ overloads */
long random(long howbig);
long random(long howsmall, long howbig);
void randomSeed(unsigned long seed);
long map(long x, long in_min, long in_max, long out_min, long out_max);
uint16_t makeWord(uint16_t w);
uint16_t makeWord(uint8_t h, uint8_t l);
#define word(...) makeWord(__VA_ARGS__)

/* Default timeout overloads */
static inline unsigned long pulseIn(uint8_t pin, uint8_t state) {
    return pulseIn(pin, state, 1000000UL);
}

#endif /* __cplusplus */

#endif /* ARDUINO_H */
