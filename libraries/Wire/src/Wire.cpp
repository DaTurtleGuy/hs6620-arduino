/*
 * Software I2C (TwoWire) implementation for HS6620C
 */
#include "Wire.h"

TwoWire::TwoWire()
    : _sda(PIN_WIRE_SDA), _scl(PIN_WIRE_SCL), _half_us(5),
      _txAddr(0), _txLen(0), _rxIdx(0), _rxLen(0) {}

void TwoWire::begin() {
    begin(PIN_WIRE_SDA, PIN_WIRE_SCL);
}

void TwoWire::begin(uint8_t sda, uint8_t scl) {
    _sda = sda;
    _scl = scl;
    sdaHigh();
    sclHigh();
}

void TwoWire::end() {
    pinMode(_sda, INPUT);
    pinMode(_scl, INPUT);
}

void TwoWire::setClock(uint32_t freq) {
    if (freq >= 400000) _half_us = 1;
    else if (freq >= 100000) _half_us = 5;
    else _half_us = 10;
}

void TwoWire::i2cDelay() {
    delayMicroseconds(_half_us);
}

void TwoWire::sdaHigh() {
    pinMode(_sda, INPUT_PULLUP);
}

void TwoWire::sdaLow() {
    pinMode(_sda, OUTPUT);
    digitalWrite(_sda, LOW);
}

void TwoWire::sclHigh() {
    pinMode(_scl, INPUT_PULLUP);
}

void TwoWire::sclLow() {
    pinMode(_scl, OUTPUT);
    digitalWrite(_scl, LOW);
}

bool TwoWire::readSda() {
    return digitalRead(_sda) != LOW;
}

void TwoWire::i2cStart() {
    sdaHigh();
    sclHigh();
    i2cDelay();
    sdaLow();
    i2cDelay();
    sclLow();
}

void TwoWire::i2cStop() {
    sdaLow();
    i2cDelay();
    sclHigh();
    i2cDelay();
    sdaHigh();
    i2cDelay();
}

bool TwoWire::i2cWriteByte(uint8_t b) {
    for (uint8_t i = 0; i < 8; i++) {
        if (b & 0x80) sdaHigh();
        else sdaLow();
        i2cDelay();
        sclHigh();
        i2cDelay();
        sclLow();
        b <<= 1;
    }
    sdaHigh();
    i2cDelay();
    sclHigh();
    i2cDelay();
    bool ack = !readSda();
    sclLow();
    return ack;
}

uint8_t TwoWire::i2cReadByte(bool ack) {
    uint8_t b = 0;
    sdaHigh();
    for (uint8_t i = 0; i < 8; i++) {
        b <<= 1;
        i2cDelay();
        sclHigh();
        i2cDelay();
        if (readSda()) b |= 1;
        sclLow();
    }
    if (ack) sdaLow();
    else sdaHigh();
    i2cDelay();
    sclHigh();
    i2cDelay();
    sclLow();
    sdaHigh();
    return b;
}

void TwoWire::beginTransmission(uint8_t address) {
    _txAddr = address;
    _txLen = 0;
}

size_t TwoWire::write(uint8_t data) {
    if (_txLen >= BUFFER_LENGTH) return 0;
    _txBuf[_txLen++] = data;
    return 1;
}

size_t TwoWire::write(const uint8_t *data, size_t quantity) {
    size_t written = 0;
    for (size_t i = 0; i < quantity; i++) {
        if (!write(data[i])) break;
        written++;
    }
    return written;
}

uint8_t TwoWire::endTransmission(bool sendStop) {
    i2cStart();
    if (!i2cWriteByte((uint8_t)((_txAddr << 1) | 0u))) {
        if (sendStop) i2cStop();
        return 2; /* NACK on address */
    }
    for (uint8_t i = 0; i < _txLen; i++) {
        if (!i2cWriteByte(_txBuf[i])) {
            if (sendStop) i2cStop();
            return 3; /* NACK on data */
        }
    }
    if (sendStop) i2cStop();
    return 0; /* Success */
}

uint8_t TwoWire::requestFrom(uint8_t address, uint8_t quantity, bool sendStop) {
    if (quantity > BUFFER_LENGTH) quantity = BUFFER_LENGTH;
    _rxIdx = 0;
    _rxLen = 0;

    i2cStart();
    if (!i2cWriteByte((uint8_t)((address << 1) | 1u))) {
        if (sendStop) i2cStop();
        return 0;
    }
    for (uint8_t i = 0; i < quantity; i++) {
        _rxBuf[i] = i2cReadByte(i < (quantity - 1));
        _rxLen++;
    }
    if (sendStop) i2cStop();
    return _rxLen;
}

int TwoWire::available(void) {
    return (int)(_rxLen - _rxIdx);
}

int TwoWire::read(void) {
    if (_rxIdx >= _rxLen) return -1;
    return _rxBuf[_rxIdx++];
}

int TwoWire::peek(void) {
    if (_rxIdx >= _rxLen) return -1;
    return _rxBuf[_rxIdx];
}

TwoWire Wire;
