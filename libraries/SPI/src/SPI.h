/*
 * Standard Arduino SPI library for HS6620C (HS_SPI0 @ 0x40050000)
 */
#ifndef SPI_H
#define SPI_H

#include <Arduino.h>

#define SPI_MODE0 0x00
#define SPI_MODE1 0x01
#define SPI_MODE2 0x02
#define SPI_MODE3 0x03

#define SPI_HAS_TRANSACTION 1

class SPISettings {
public:
    SPISettings(uint32_t clock = 8000000, uint8_t bitOrder = MSBFIRST, uint8_t dataMode = SPI_MODE0)
        : _clock(clock), _bitOrder(bitOrder), _dataMode(dataMode) {}

    uint32_t _clock;
    uint8_t  _bitOrder;
    uint8_t  _dataMode;
};

class SPIClass {
public:
    SPIClass(void *spi_base = (void *)HS_SPI0_BASE);

    void begin();
    void end();

    void beginTransaction(SPISettings settings);
    void endTransaction(void);

    uint8_t transfer(uint8_t data);
    uint16_t transfer16(uint16_t data);
    void transfer(void *buf, size_t count);
    void writeBytes(const uint8_t *data, size_t len);

    /* Hardware CS helpers (GPIO18 on LH716) */
    void csLow();
    void csHigh();

    void setBitOrder(uint8_t bitOrder) { _bitOrder = bitOrder; }
    void setDataMode(uint8_t dataMode) { _dataMode = dataMode; }
    void setClockDivider(uint8_t div)  { (void)div; }

private:
    void *_spi;
    uint32_t _freq;
    uint8_t _bitOrder;
    uint8_t _dataMode;
    bool _begun;
};

extern SPIClass SPI;

#endif /* SPI_H */
