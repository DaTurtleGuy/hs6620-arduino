/*
 * Jadard JD9850 80x160 RGB565 TFT Display Driver for FitPro LH716 (HS6620C)
 * Verified live on LH716-MB-V9.6 (RDID = 0x985000) over HS_SPI0 @ 24 MHz.
 */
#ifndef JD9850_H
#define JD9850_H

#include <Arduino.h>
#include <SPI.h>

/* Standard RGB565 colors */
#define JD9850_BLACK    0x0000
#define JD9850_WHITE    0xFFFF
#define JD9850_RED      0xF800
#define JD9850_GREEN    0x07E0
#define JD9850_BLUE     0x001F
#define JD9850_CYAN     0x07FF
#define JD9850_MAGENTA  0xF81F
#define JD9850_YELLOW   0xFFE0
#define JD9850_ORANGE   0xFD20
#define JD9850_DARKGREY 0x7BEF
#define JD9850_LIGHTGREY 0xC618

class JD9850 : public Print {
public:
    JD9850(uint8_t dcPin = PIN_LCD_DC, uint8_t blPin = PIN_LCD_BL);

    void begin(uint32_t spiFreq = 24000000);
    void setBacklight(bool on);
    void setSleep(bool sleep);
    void invertDisplay(bool inv);

    uint16_t width()  const { return _width; }
    uint16_t height() const { return _height; }

    static inline uint16_t color565(uint8_t r, uint8_t g, uint8_t b) {
        return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    }

    /* Low-level window & pixel push */
    void setAddrWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
    void pushColor(uint16_t color);
    void pushColors(const uint16_t *pixels, uint32_t count);

    /* Graphics primitives (Adafruit_GFX compatible naming) */
    void fillScreen(uint16_t color);
    void drawPixel(int16_t x, int16_t y, uint16_t color);
    void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color);
    void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color);
    void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
    void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
    void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color);
    void drawCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color);
    void fillCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color);

    /* Text & Print API */
    void setCursor(int16_t x, int16_t y) { _cursorX = x; _cursorY = y; }
    void setTextColor(uint16_t fg)       { _textFg = fg; _textBg = fg; }
    void setTextColor(uint16_t fg, uint16_t bg) { _textFg = fg; _textBg = bg; }
    void setTextSize(uint8_t s)          { _textSize = (s > 0) ? s : 1; }
    void setTextWrap(bool w)             { _textWrap = w; }
    void drawChar(int16_t x, int16_t y, unsigned char c, uint16_t fg, uint16_t bg, uint8_t size);

    virtual size_t write(uint8_t c) override;
    using Print::write;

private:
    uint8_t  _dcPin;
    uint8_t  _blPin;
    uint16_t _width;
    uint16_t _height;

    int16_t  _cursorX;
    int16_t  _cursorY;
    uint16_t _textFg;
    uint16_t _textBg;
    uint8_t  _textSize;
    bool     _textWrap;

    void writeCommand(uint8_t cmd);
    void writeData(const uint8_t *buf, uint32_t len);
    void writeCmdArgs(uint8_t cmd, const uint8_t *args, uint32_t len);
};

#endif /* JD9850_H */
