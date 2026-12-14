/*
 * HS6620C HardwareSerial implementation
 *
 * Uses Boot ROM uart_open() for baud-rate setup and direct 16550-compatible
 * THR/RBR (+0x00) and LSR (+0x14) registers for zero-overhead TX/RX.
 */
#include "Arduino.h"
#include "HardwareSerial.h"

#define UART_RBR_THR(base) (*(volatile uint32_t *)((base) + 0x00u))
#define UART_LSR(base)     (*(volatile uint32_t *)((base) + 0x14u))

#define UART_LSR_DR        (1u << 0) /* Data Ready */
#define UART_LSR_THRE      (1u << 5) /* TX Holding Register Empty */
#define UART_LSR_TEMT      (1u << 6) /* TX Shift Register Empty */

HardwareSerial::HardwareSerial(uint32_t base_addr)
    : _base(base_addr), _peek_byte(-1), _initialized(false) {}

void HardwareSerial::begin(unsigned long baud) {
    /*
     * When running from Boot ROM via SWD (BOOT=LOW), HS_UART1 is already
     * pinmuxed and configured at 115200 8N1. Calling rom_uart_open() cleanly
     * configures any baud rate (and initializes UART1 on cold flash boot).
     */
    rom_uart_open((void *)_base, (uint32_t)baud, 0u, nullptr);
    _peek_byte = -1;
    _initialized = true;
}

void HardwareSerial::end() {
    flush();
    _initialized = false;
}

int HardwareSerial::available(void) {
    if (_peek_byte >= 0) return 1;
    return (UART_LSR(_base) & UART_LSR_DR) ? 1 : 0;
}

int HardwareSerial::peek(void) {
    if (_peek_byte >= 0) return _peek_byte;
    if (UART_LSR(_base) & UART_LSR_DR) {
        _peek_byte = (int)(UART_RBR_THR(_base) & 0xFFu);
        return _peek_byte;
    }
    return -1;
}

int HardwareSerial::read(void) {
    if (_peek_byte >= 0) {
        int c = _peek_byte;
        _peek_byte = -1;
        return c;
    }
    if (UART_LSR(_base) & UART_LSR_DR) {
        return (int)(UART_RBR_THR(_base) & 0xFFu);
    }
    return -1;
}

void HardwareSerial::flush(void) {
    while ((UART_LSR(_base) & UART_LSR_TEMT) == 0) {}
}

size_t HardwareSerial::write(uint8_t c) {
    while ((UART_LSR(_base) & UART_LSR_THRE) == 0) {}
    UART_RBR_THR(_base) = (uint32_t)c;
    return 1;
}

/* Default Serial = HS_UART1 (GPIO5 TX / GPIO6 RX on LH716-MB-V9.6 pads) */
HardwareSerial Serial(HS_UART1_BASE);
HardwareSerial Serial0(HS_UART0_BASE);
