/*
 * Standard Arduino Wire (TwoWire) Software I2C for HS6620C
 */
#ifndef WIRE_H
#define WIRE_H

#include <Arduino.h>

#define BUFFER_LENGTH 32

class TwoWire : public Stream {
public:
    TwoWire();

    void begin();
    void begin(uint8_t sda, uint8_t scl);
    void end();
    void setClock(uint32_t freq);

    void beginTransmission(uint8_t address);
    void beginTransmission(int address) { beginTransmission((uint8_t)address); }
    uint8_t endTransmission(bool sendStop = true);

    uint8_t requestFrom(uint8_t address, uint8_t quantity, bool sendStop = true);
    uint8_t requestFrom(int address, int quantity) {
        return requestFrom((uint8_t)address, (uint8_t)quantity, true);
    }

    virtual size_t write(uint8_t data) override;
    virtual size_t write(const uint8_t *data, size_t quantity) override;
    using Print::write;

    virtual int available(void) override;
    virtual int read(void) override;
    virtual int peek(void) override;
    virtual void flush(void) override {}

private:
    uint8_t _sda;
    uint8_t _scl;
    uint16_t _half_us;

    uint8_t _txAddr;
    uint8_t _txBuf[BUFFER_LENGTH];
    uint8_t _txLen;

    uint8_t _rxBuf[BUFFER_LENGTH];
    uint8_t _rxIdx;
    uint8_t _rxLen;

    void i2cDelay();
    void sdaHigh();
    void sdaLow();
    void sclHigh();
    void sclLow();
    bool readSda();
    void i2cStart();
    void i2cStop();
    bool i2cWriteByte(uint8_t b);
    uint8_t i2cReadByte(bool ack);
};

extern TwoWire Wire;

#endif /* WIRE_H */
