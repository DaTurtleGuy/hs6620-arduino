/*
 * HS6620C Hardware SPI implementation (wraps ROM HS_SPI0 driver)
 */
#include "SPI.h"

SPIClass::SPIClass(void *spi_base)
    : _spi(spi_base), _freq(24000000), _bitOrder(MSBFIRST), _dataMode(SPI_MODE0), _begun(false) {}

void SPIClass::begin() {
    /* LH716-MB-V9.6 verified pinmux: GPIO18=CSN(5), GPIO11=SCK(6), GPIO17=MOSI(4) */
    hs6620_pinmux_set(PIN_SPI_SS,   5);
    hs6620_pinmux_set(PIN_SPI_SCK,  6);
    hs6620_pinmux_set(PIN_SPI_MOSI, 4);
    rom_pmu_pin_mode_set(1u << PIN_SPI_MOSI, PMU_PIN_MODE_FLOAT);

    rom_spi_open(_spi, _dataMode, 0, _freq);
    _begun = true;
}

void SPIClass::end() {
    _begun = false;
}

void SPIClass::beginTransaction(SPISettings settings) {
    if (!_begun || settings._clock != _freq || settings._dataMode != _dataMode) {
        _freq = settings._clock;
        _dataMode = settings._dataMode;
        _bitOrder = settings._bitOrder;
        if (!_begun) {
            begin();
        } else {
            rom_spi_open(_spi, _dataMode, 0, _freq);
        }
    }
}

void SPIClass::endTransaction(void) {
}

uint8_t SPIClass::transfer(uint8_t data) {
    uint8_t rx = 0;
    rom_spi_master_exchange(_spi, &data, &rx, 1);
    return rx;
}

uint16_t SPIClass::transfer16(uint16_t data) {
    uint8_t tx[2] = { (uint8_t)(data >> 8), (uint8_t)(data & 0xFF) };
    uint8_t rx[2] = { 0, 0 };
    rom_spi_master_exchange(_spi, tx, rx, 2);
    return (uint16_t)((rx[0] << 8) | rx[1]);
}

void SPIClass::transfer(void *buf, size_t count) {
    if (!buf || count == 0) return;
    rom_spi_master_exchange(_spi, (const uint8_t *)buf, (uint8_t *)buf, (uint32_t)count);
}

void SPIClass::writeBytes(const uint8_t *data, size_t len) {
    if (!data || len == 0) return;
    rom_spi_master_exchange(_spi, data, nullptr, (uint32_t)len);
}

void SPIClass::csLow() {
    rom_spi_cs_low(_spi);
}

void SPIClass::csHigh() {
    rom_spi_cs_high(_spi);
}

SPIClass SPI((void *)HS_SPI0_BASE);
