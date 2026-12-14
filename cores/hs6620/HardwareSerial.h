/*
 * HS6620C HardwareSerial (16550-compatible HS_UART1 @ 0x40040000 / HS_UART0 @ 0x40030000)
 */
#ifndef HARDWARESERIAL_H
#define HARDWARESERIAL_H

#include "Stream.h"

class HardwareSerial : public Stream {
public:
    explicit HardwareSerial(uint32_t base_addr);

    void begin(unsigned long baud = 115200);
    void begin(unsigned long baud, uint8_t config) { (void)config; begin(baud); }
    void end();

    virtual int available(void) override;
    virtual int peek(void) override;
    virtual int read(void) override;
    virtual void flush(void) override;
    virtual size_t write(uint8_t c) override;
    using Print::write;

    explicit operator bool() const { return true; }

private:
    uint32_t _base;
    int _peek_byte;
    bool _initialized;
};

extern HardwareSerial Serial;
extern HardwareSerial Serial0;

#endif /* HARDWARESERIAL_H */
