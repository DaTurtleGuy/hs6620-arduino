/*
 * Variant Pin Definitions: FitPro LH716-MB-V9.6 (HS6620C QFN32)
 * Every pin below is hardware-verified on the LH716-MB-V9.6 PCB.
 */
#ifndef PINS_ARDUINO_H
#define PINS_ARDUINO_H

#include <stdint.h>

#define NUM_DIGITAL_PINS    32
#define NUM_ANALOG_INPUTS   1

/* UART1 (exposed on TX/RX pads, 115200 8N1) */
#define PIN_SERIAL_TX       5   /* GPIO5 (TX pad) */
#define PIN_SERIAL_RX       6   /* GPIO6 (RX pad) */

/* LCD (Jadard JD9850, 80x160 RGB565 on HS_SPI0) */
#define PIN_LCD_CS          18  /* GPIO18 (SPI0_CSN, func 5) */
#define PIN_LCD_SCK         11  /* GPIO11 (SPI0_SCK, func 6) */
#define PIN_LCD_MOSI        17  /* GPIO17 (SPI0_MOSI, func 4) */
#define PIN_LCD_DC          13  /* GPIO13 (LOW=cmd, HIGH=data) */
#define PIN_LCD_RST         1   /* GPIO1  (shared w/ SWDIO! Avoid driving during SWD debug) */
#define PIN_LCD_BL          3   /* GPIO3  (HIGH=ON) */
#define PIN_BACKLIGHT       PIN_LCD_BL

/* Standard SPI aliases */
#define PIN_SPI_SS          PIN_LCD_CS
#define PIN_SPI_SCK         PIN_LCD_SCK
#define PIN_SPI_MOSI        PIN_LCD_MOSI
#define PIN_SPI_MISO        255 /* Not wired on LH716 */

static const uint8_t SS   = PIN_SPI_SS;
static const uint8_t MOSI = PIN_SPI_MOSI;
static const uint8_t MISO = PIN_SPI_MISO;
static const uint8_t SCK  = PIN_SPI_SCK;

/* Software I2C / Green HR LEDs */
#define PIN_WIRE_SDA        7   /* GPIO7 */
#define PIN_WIRE_SCL        8   /* GPIO8 */
static const uint8_t SDA  = PIN_WIRE_SDA;
static const uint8_t SCL  = PIN_WIRE_SCL;

#define PIN_HR_LED1         7   /* GPIO7 (fake green HR LED on LH716-V9.6) */
#define PIN_HR_LED2         8   /* GPIO8 (fake green HR LED on LH716-V9.6) */

/* User I/O & Power */
#define PIN_TOUCH           14  /* GPIO14 (Capacitive touch button, INPUT_PULLUP, LOW=pressed) */
#define PIN_BUTTON          PIN_TOUCH
#define PIN_MOTOR           12  /* GPIO12 (Vibration motor via J3Y NPN, HIGH=ON) */
#define PIN_VBUS            10  /* GPIO10 (Charger VBUS detect, INPUT_PULLDOWN, HIGH=charging) */
#define PIN_VBAT            2   /* GPIO2  (Battery voltage GP-ADC) */
#define PIN_BOOT            4   /* GPIO4  (BOOT strap, LOW=Boot ROM + SWD) */

/* Built-in LED: map to LCD Backlight (GPIO3) so Blink sketches are immediately visible */
#define LED_BUILTIN         PIN_LCD_BL

/* Analog pin aliases */
#define A0                  PIN_VBAT

/* Display dimensions */
#define WATCH_LCD_WIDTH     80
#define WATCH_LCD_HEIGHT    160

#endif /* PINS_ARDUINO_H */
