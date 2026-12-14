/*
 * Jadard JD9850 80x160 RGB565 TFT Display Driver for FitPro LH716 (HS6620C)
 */
#include "JD9850.h"

extern "C" void Reset_Handler(void);

/* Compact 5x7 ASCII font (0x20..0x7E, 5 columns per glyph, LSB = top row) */
static const uint8_t FONT_5X7[95][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /* ' ' */
    {0x00,0x00,0x5F,0x00,0x00}, /* '!' */
    {0x00,0x07,0x00,0x07,0x00}, /* '"' */
    {0x14,0x7F,0x14,0x7F,0x14}, /* '#' */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* '$' */
    {0x23,0x13,0x08,0x64,0x62}, /* '%' */
    {0x36,0x49,0x55,0x22,0x50}, /* '&' */
    {0x00,0x05,0x03,0x00,0x00}, /* ''' */
    {0x00,0x1C,0x22,0x41,0x00}, /* '(' */
    {0x00,0x41,0x22,0x1C,0x00}, /* ')' */
    {0x14,0x08,0x3E,0x08,0x14}, /* '*' */
    {0x08,0x08,0x3E,0x08,0x08}, /* '+' */
    {0x00,0x50,0x30,0x00,0x00}, /* ',' */
    {0x08,0x08,0x08,0x08,0x08}, /* '-' */
    {0x00,0x60,0x60,0x00,0x00}, /* '.' */
    {0x20,0x10,0x08,0x04,0x02}, /* '/' */
    {0x3E,0x51,0x49,0x45,0x3E}, /* '0' */
    {0x00,0x42,0x7F,0x40,0x00}, /* '1' */
    {0x42,0x61,0x51,0x49,0x46}, /* '2' */
    {0x21,0x41,0x45,0x4B,0x31}, /* '3' */
    {0x18,0x14,0x12,0x7F,0x10}, /* '4' */
    {0x27,0x45,0x45,0x45,0x39}, /* '5' */
    {0x3C,0x4A,0x49,0x49,0x30}, /* '6' */
    {0x01,0x71,0x09,0x05,0x03}, /* '7' */
    {0x36,0x49,0x49,0x49,0x36}, /* '8' */
    {0x06,0x49,0x49,0x29,0x1E}, /* '9' */
    {0x00,0x36,0x36,0x00,0x00}, /* ':' */
    {0x00,0x56,0x36,0x00,0x00}, /* ';' */
    {0x08,0x14,0x22,0x41,0x00}, /* '<' */
    {0x14,0x14,0x14,0x14,0x14}, /* '=' */
    {0x00,0x41,0x22,0x14,0x08}, /* '>' */
    {0x02,0x01,0x51,0x09,0x06}, /* '?' */
    {0x32,0x49,0x79,0x41,0x3E}, /* '@' */
    {0x7E,0x11,0x11,0x11,0x7E}, /* 'A' */
    {0x7F,0x49,0x49,0x49,0x36}, /* 'B' */
    {0x3E,0x41,0x41,0x41,0x22}, /* 'C' */
    {0x7F,0x41,0x41,0x22,0x1C}, /* 'D' */
    {0x7F,0x49,0x49,0x49,0x41}, /* 'E' */
    {0x7F,0x09,0x09,0x09,0x01}, /* 'F' */
    {0x3E,0x41,0x49,0x49,0x7A}, /* 'G' */
    {0x7F,0x08,0x08,0x08,0x7F}, /* 'H' */
    {0x00,0x41,0x7F,0x41,0x00}, /* 'I' */
    {0x20,0x40,0x41,0x3F,0x01}, /* 'J' */
    {0x7F,0x08,0x14,0x22,0x41}, /* 'K' */
    {0x7F,0x40,0x40,0x40,0x40}, /* 'L' */
    {0x7F,0x02,0x0C,0x02,0x7F}, /* 'M' */
    {0x7F,0x04,0x08,0x10,0x7F}, /* 'N' */
    {0x3E,0x41,0x41,0x41,0x3E}, /* 'O' */
    {0x7F,0x09,0x09,0x09,0x06}, /* 'P' */
    {0x3E,0x41,0x51,0x21,0x5E}, /* 'Q' */
    {0x7F,0x09,0x19,0x29,0x46}, /* 'R' */
    {0x46,0x49,0x49,0x49,0x31}, /* 'S' */
    {0x01,0x01,0x7F,0x01,0x01}, /* 'T' */
    {0x3F,0x40,0x40,0x40,0x3F}, /* 'U' */
    {0x1F,0x20,0x40,0x20,0x1F}, /* 'V' */
    {0x3F,0x40,0x38,0x40,0x3F}, /* 'W' */
    {0x63,0x14,0x08,0x14,0x63}, /* 'X' */
    {0x07,0x08,0x70,0x08,0x07}, /* 'Y' */
    {0x61,0x51,0x49,0x45,0x43}, /* 'Z' */
    {0x00,0x7F,0x41,0x41,0x00}, /* '[' */
    {0x02,0x04,0x08,0x10,0x20}, /* '\' */
    {0x00,0x41,0x41,0x7F,0x00}, /* ']' */
    {0x04,0x02,0x01,0x02,0x04}, /* '^' */
    {0x40,0x40,0x40,0x40,0x40}, /* '_' */
    {0x00,0x01,0x02,0x04,0x00}, /* '`' */
    {0x20,0x54,0x54,0x54,0x78}, /* 'a' */
    {0x7F,0x48,0x44,0x44,0x38}, /* 'b' */
    {0x38,0x44,0x44,0x44,0x20}, /* 'c' */
    {0x38,0x44,0x44,0x48,0x7F}, /* 'd' */
    {0x38,0x54,0x54,0x54,0x18}, /* 'e' */
    {0x08,0x7E,0x09,0x01,0x02}, /* 'f' */
    {0x0C,0x52,0x52,0x52,0x3E}, /* 'g' */
    {0x7F,0x08,0x04,0x04,0x78}, /* 'h' */
    {0x00,0x44,0x7D,0x40,0x00}, /* 'i' */
    {0x20,0x40,0x44,0x3D,0x00}, /* 'j' */
    {0x7F,0x10,0x28,0x44,0x00}, /* 'k' */
    {0x00,0x41,0x7F,0x40,0x00}, /* 'l' */
    {0x7C,0x04,0x18,0x04,0x78}, /* 'm' */
    {0x7C,0x08,0x04,0x04,0x78}, /* 'n' */
    {0x38,0x44,0x44,0x44,0x38}, /* 'o' */
    {0x7C,0x14,0x14,0x14,0x08}, /* 'p' */
    {0x08,0x14,0x14,0x18,0x7C}, /* 'q' */
    {0x7C,0x08,0x04,0x04,0x08}, /* 'r' */
    {0x48,0x54,0x54,0x54,0x20}, /* 's' */
    {0x04,0x3F,0x44,0x40,0x20}, /* 't' */
    {0x3C,0x40,0x40,0x20,0x7C}, /* 'u' */
    {0x1C,0x20,0x40,0x20,0x1C}, /* 'v' */
    {0x3C,0x40,0x30,0x40,0x3C}, /* 'w' */
    {0x44,0x28,0x10,0x28,0x44}, /* 'x' */
    {0x0C,0x50,0x50,0x50,0x3C}, /* 'y' */
    {0x44,0x64,0x54,0x4C,0x44}, /* 'z' */
    {0x00,0x08,0x36,0x41,0x00}, /* '{' */
    {0x00,0x00,0x7F,0x00,0x00}, /* '|' */
    {0x00,0x41,0x36,0x08,0x00}, /* '}' */
    {0x10,0x08,0x08,0x10,0x08}  /* '~' */
};

JD9850::JD9850(uint8_t dcPin, uint8_t blPin)
    : _dcPin(dcPin), _blPin(blPin),
      _width(WATCH_LCD_WIDTH), _height(WATCH_LCD_HEIGHT),
      _cursorX(0), _cursorY(0),
      _textFg(JD9850_WHITE), _textBg(JD9850_BLACK),
      _textSize(1), _textWrap(true) {}

void JD9850::writeCommand(uint8_t cmd) {
    digitalWrite(_dcPin, LOW);
    SPI.csLow();
    SPI.writeBytes(&cmd, 1);
    SPI.csHigh();
}

void JD9850::writeData(const uint8_t *buf, uint32_t len) {
    if (!buf || len == 0) return;
    digitalWrite(_dcPin, HIGH);
    SPI.csLow();
    SPI.writeBytes(buf, len);
    SPI.csHigh();
}

void JD9850::writeCmdArgs(uint8_t cmd, const uint8_t *args, uint32_t len) {
    writeCommand(cmd);
    if (len > 0) writeData(args, len);
}

void JD9850::begin(uint32_t spiFreq) {
    pinMode(_dcPin, OUTPUT);
    pinMode(_blPin, OUTPUT);
    digitalWrite(_dcPin, HIGH);
    digitalWrite(_blPin, LOW);

    SPI.begin();
    SPI.beginTransaction(SPISettings(spiFreq, MSBFIRST, SPI_MODE0));

    bool isFlashBoot = (((uintptr_t)&Reset_Handler) < 0x20000000u);
    if (isFlashBoot) {
        /* Standalone flash boot: actively drive PIN_LCD_RST (GPIO1) out of reset */
        pinMode(PIN_LCD_RST, OUTPUT);
        digitalWrite(PIN_LCD_RST, HIGH);
        delay(5);
        digitalWrite(PIN_LCD_RST, LOW);
        delay(15);
        digitalWrite(PIN_LCD_RST, HIGH);
        delay(120);
    } else {
        /* SRAM SWD debug: keep SWDIO pinmux intact, enable internal pull-up */
        rom_pmu_pin_mode_set(1u << PIN_LCD_RST, PMU_PIN_MODE_PU);
        delay(50);
    }

    /*
     * Verified JD9850 (RDID 0x985000) init sequence from LH716(G) firmware.
     */
    writeCommand(0x01); /* SWRESET */
    delay(120);

    static const uint8_t d_df[]   = {0x98, 0x50};
    static const uint8_t d_de0[]  = {0x00};
    static const uint8_t d_b2[]   = {0x17};
    static const uint8_t d_b7[]   = {0x1E, 0x1E};
    static const uint8_t d_b9[]   = {0x17, 0x03, 0x00};
    static const uint8_t d_bb[]   = {0x6C, 0x55, 0xA2, 0xBB, 0x7F, 0xEF};
    static const uint8_t d_c1[]   = {0x22, 0x1B, 0x6A, 0x1B, 0x6A};
    static const uint8_t d_c3[]   = {0x01, 0xA8, 0xFE, 0x3F, 0x87, 0xF2, 0xA4, 0xA4};
    static const uint8_t d_c4[]   = {0x00, 0x00, 0x50, 0x49, 0x44, 0x35, 0x16};
    static const uint8_t d_c8[]   = {
        0x7F, 0x76, 0x71, 0x70, 0x34, 0x3A, 0x37, 0x37,
        0x35, 0x31, 0x2B, 0x19, 0x11, 0x06, 0x00, 0x80,
        0x3F, 0x36, 0x31, 0x30, 0x34, 0x3A, 0x37, 0x37,
        0x35, 0x31, 0x2B, 0x19, 0x11, 0x06, 0x00, 0x80
    };
    static const uint8_t d_d0[]   = {0x06, 0x84, 0x98, 0x0F};
    static const uint8_t d_d3[]   = {0x13, 0xFF};
    static const uint8_t d_d7[]   = {0x6A, 0xE0};
    static const uint8_t d_de1[]  = {0x01};
    static const uint8_t d_b2_1[] = {0x10, 0xA2};
    static const uint8_t d_b7_1[] = {0x19, 0x15, 0x1D, 0x20};
    static const uint8_t d_c2_1[] = {0x16, 0x00, 0xEE};
    static const uint8_t d_c5_1[] = {0x11, 0x00};
    static const uint8_t d_2a[]   = {0x00, 0x00, 0x00, 0x4F};
    static const uint8_t d_2b[]   = {0x00, 0x00, 0x00, 0x9F};
    static const uint8_t d_35[]   = {0x00};
    static const uint8_t d_36[]   = {0xD0};
    static const uint8_t d_3a[]   = {0x05};

    writeCmdArgs(0xDF, d_df,   sizeof(d_df));
    writeCmdArgs(0xDE, d_de0,  sizeof(d_de0));
    writeCmdArgs(0xB2, d_b2,   sizeof(d_b2));
    writeCmdArgs(0xB7, d_b7,   sizeof(d_b7));
    writeCmdArgs(0xB9, d_b9,   sizeof(d_b9));
    writeCmdArgs(0xBB, d_bb,   sizeof(d_bb));
    writeCmdArgs(0xC1, d_c1,   sizeof(d_c1));
    writeCmdArgs(0xC3, d_c3,   sizeof(d_c3));
    writeCmdArgs(0xC4, d_c4,   sizeof(d_c4));
    writeCmdArgs(0xC8, d_c8,   sizeof(d_c8));
    writeCmdArgs(0xD0, d_d0,   sizeof(d_d0));
    writeCmdArgs(0xD3, d_d3,   sizeof(d_d3));
    writeCmdArgs(0xD7, d_d7,   sizeof(d_d7));
    writeCmdArgs(0xDE, d_de1,  sizeof(d_de1));
    writeCmdArgs(0xB2, d_b2_1, sizeof(d_b2_1));
    writeCmdArgs(0xB7, d_b7_1, sizeof(d_b7_1));
    writeCmdArgs(0xC2, d_c2_1, sizeof(d_c2_1));
    writeCmdArgs(0xC5, d_c5_1, sizeof(d_c5_1));
    writeCmdArgs(0x2A, d_2a,   sizeof(d_2a));
    writeCmdArgs(0x2B, d_2b,   sizeof(d_2b));
    writeCommand(0x20); /* INVOFF */
    writeCmdArgs(0x35, d_35,   sizeof(d_35));
    writeCmdArgs(0x36, d_36,   sizeof(d_36));
    writeCmdArgs(0x3A, d_3a,   sizeof(d_3a));
    writeCommand(0x11); /* SLPOUT */
    delay(120);
    writeCommand(0x29); /* DISPON */

    fillScreen(JD9850_BLACK);
    setBacklight(true);
}

void JD9850::setBacklight(bool on) {
    digitalWrite(_blPin, on ? HIGH : LOW);
}

void JD9850::setSleep(bool sleep) {
    if (sleep) {
        setBacklight(false);
        writeCommand(0x28); /* DISPOFF */
        writeCommand(0x10); /* SLPIN */
    } else {
        writeCommand(0x11); /* SLPOUT */
        delay(120);
        writeCommand(0x29); /* DISPON */
        setBacklight(true);
    }
}

void JD9850::invertDisplay(bool inv) {
    writeCommand(inv ? 0x21 : 0x20);
}

void JD9850::setAddrWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    uint8_t caset[4] = {
        (uint8_t)(x0 >> 8), (uint8_t)(x0 & 0xFF),
        (uint8_t)(x1 >> 8), (uint8_t)(x1 & 0xFF)
    };
    uint8_t raset[4] = {
        (uint8_t)(y0 >> 8), (uint8_t)(y0 & 0xFF),
        (uint8_t)(y1 >> 8), (uint8_t)(y1 & 0xFF)
    };
    writeCmdArgs(0x2A, caset, 4);
    writeCmdArgs(0x2B, raset, 4);
    writeCommand(0x2C); /* RAMWR */
}

void JD9850::pushColor(uint16_t color) {
    uint8_t buf[2] = { (uint8_t)(color >> 8), (uint8_t)(color & 0xFF) };
    writeData(buf, 2);
}

void JD9850::pushColors(const uint16_t *pixels, uint32_t count) {
    uint8_t chunk[160]; /* 80 pixels per SPI burst */
    while (count > 0) {
        uint32_t n = (count > 80) ? 80 : count;
        for (uint32_t i = 0; i < n; i++) {
            uint16_t c = *pixels++;
            chunk[i * 2]     = (uint8_t)(c >> 8);
            chunk[i * 2 + 1] = (uint8_t)(c & 0xFF);
        }
        writeData(chunk, n * 2);
        count -= n;
    }
}

void JD9850::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    if (w <= 0 || h <= 0) return;
    if (x >= (int16_t)_width || y >= (int16_t)_height) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > (int16_t)_width)  w = (int16_t)_width  - x;
    if (y + h > (int16_t)_height) h = (int16_t)_height - y;
    if (w <= 0 || h <= 0) return;

    setAddrWindow((uint16_t)x, (uint16_t)y, (uint16_t)(x + w - 1), (uint16_t)(y + h - 1));

    uint8_t row[160];
    uint8_t hi = (uint8_t)(color >> 8);
    uint8_t lo = (uint8_t)(color & 0xFF);
    uint32_t total = (uint32_t)w * (uint32_t)h;
    uint32_t fill_n = (total < 80) ? total : 80;
    for (uint32_t i = 0; i < fill_n; i++) {
        row[i * 2]     = hi;
        row[i * 2 + 1] = lo;
    }

    digitalWrite(_dcPin, HIGH);
    SPI.csLow();
    while (total > 0) {
        uint32_t n = (total > 80) ? 80 : total;
        SPI.writeBytes(row, n * 2);
        total -= n;
    }
    SPI.csHigh();
}

void JD9850::fillScreen(uint16_t color) {
    fillRect(0, 0, (int16_t)_width, (int16_t)_height, color);
}

void JD9850::drawPixel(int16_t x, int16_t y, uint16_t color) {
    if (x < 0 || y < 0 || x >= (int16_t)_width || y >= (int16_t)_height) return;
    setAddrWindow((uint16_t)x, (uint16_t)y, (uint16_t)x, (uint16_t)y);
    pushColor(color);
}

void JD9850::drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) {
    fillRect(x, y, 1, h, color);
}

void JD9850::drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) {
    fillRect(x, y, w, 1, color);
}

void JD9850::drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    drawFastHLine(x, y, w, color);
    drawFastHLine(x, y + h - 1, w, color);
    drawFastVLine(x, y, h, color);
    drawFastVLine(x + w - 1, y, h, color);
}

void JD9850::drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color) {
    if (x0 == x1) {
        if (y0 > y1) { int16_t t = y0; y0 = y1; y1 = t; }
        drawFastVLine(x0, y0, y1 - y0 + 1, color);
        return;
    }
    if (y0 == y1) {
        if (x0 > x1) { int16_t t = x0; x0 = x1; x1 = t; }
        drawFastHLine(x0, y0, x1 - x0 + 1, color);
        return;
    }
    int16_t dx = abs(x1 - x0);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t dy = -abs(y1 - y0);
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx + dy;
    while (1) {
        drawPixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void JD9850::drawCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color) {
    int16_t f = 1 - r;
    int16_t ddF_x = 1;
    int16_t ddF_y = -2 * r;
    int16_t x = 0;
    int16_t y = r;

    drawPixel(x0, y0 + r, color);
    drawPixel(x0, y0 - r, color);
    drawPixel(x0 + r, y0, color);
    drawPixel(x0 - r, y0, color);

    while (x < y) {
        if (f >= 0) { y--; ddF_y += 2; f += ddF_y; }
        x++; ddF_x += 2; f += ddF_x;
        drawPixel(x0 + x, y0 + y, color);
        drawPixel(x0 - x, y0 + y, color);
        drawPixel(x0 + x, y0 - y, color);
        drawPixel(x0 - x, y0 - y, color);
        drawPixel(x0 + y, y0 + x, color);
        drawPixel(x0 - y, y0 + x, color);
        drawPixel(x0 + y, y0 - x, color);
        drawPixel(x0 - y, y0 - x, color);
    }
}

void JD9850::fillCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color) {
    drawFastVLine(x0, y0 - r, 2 * r + 1, color);
    int16_t f = 1 - r;
    int16_t ddF_x = 1;
    int16_t ddF_y = -2 * r;
    int16_t x = 0;
    int16_t y = r;
    while (x < y) {
        if (f >= 0) { y--; ddF_y += 2; f += ddF_y; }
        x++; ddF_x += 2; f += ddF_x;
        drawFastVLine(x0 + x, y0 - y, 2 * y + 1, color);
        drawFastVLine(x0 - x, y0 - y, 2 * y + 1, color);
        drawFastVLine(x0 + y, y0 - x, 2 * x + 1, color);
        drawFastVLine(x0 - y, y0 - x, 2 * x + 1, color);
    }
}

void JD9850::drawChar(int16_t x, int16_t y, unsigned char c, uint16_t fg, uint16_t bg, uint8_t size) {
    if (c < 0x20 || c > 0x7E) c = '?';
    const uint8_t *glyph = FONT_5X7[c - 0x20];
    bool opaque = (bg != fg);

    for (int8_t col = 0; col < 6; col++) {
        uint8_t line = (col < 5) ? glyph[col] : 0x00;
        for (int8_t row = 0; row < 8; row++, line >>= 1) {
            if (line & 1) {
                if (size == 1) drawPixel(x + col, y + row, fg);
                else fillRect(x + col * size, y + row * size, size, size, fg);
            } else if (opaque) {
                if (size == 1) drawPixel(x + col, y + row, bg);
                else fillRect(x + col * size, y + row * size, size, size, bg);
            }
        }
    }
}

size_t JD9850::write(uint8_t c) {
    if (c == '\n') {
        _cursorX = 0;
        _cursorY += (int16_t)(_textSize * 8);
    } else if (c != '\r') {
        if (_textWrap && (_cursorX + _textSize * 6 > (int16_t)_width)) {
            _cursorX = 0;
            _cursorY += (int16_t)(_textSize * 8);
        }
        drawChar(_cursorX, _cursorY, c, _textFg, _textBg, _textSize);
        _cursorX += (int16_t)(_textSize * 6);
    }
    return 1;
}
