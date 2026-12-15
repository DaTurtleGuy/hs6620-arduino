/*
 * Always-On Core BLE OTA + Self-Contained JD9850 Animated Progress Bar
 *
 * - Advertises HS6620_OTA_NAME (default "FitPro-OTA") with Nordic UART
 *   Service (6E400001-B5A3-F393-E0A9-E50E24DCCA9E). Set via Tools -> OTA Name
 *   menu (build.otaname), -DHS6620_OTA_NAME="MyWatch", or
 *   hs6620_ota_set_name() in initVariant().
 * - Uses A/B Flash Slots: Slot A = 0x030000 (sector 0x30), Slot B = 0x050000 (sector 0x50)
 * - NEVER touches stock FitPro (0x003000..0x02FFFF) or NVDS/CPFT (0x07C000..0x07FFFF)
 * - Rescue Mode: hold PIN_TOUCH (GPIO14) on boot OR trigger a HardFault -> boots straight
 *   into "OTA RESCUE" screen and stays advertising without running user setup()/loop().
 *   Hold touch 3s in rescue to reboot back to the normal sketch (no power-cycle).
 */
#include "Arduino.h"
#include "hs6620_ota.h"
#include <stdio.h>
#include <string.h>

extern "C" void Reset_Handler(void);

#ifdef DISABLE_OTA

extern "C" bool hs6620_ota_enabled(void) { return false; }
extern "C" bool hs6620_ota_initialized(void) { return false; }
extern "C" void hs6620_ota_init(bool rescueMode) { (void)rescueMode; }
extern "C" void hs6620_ota_poll(void) {}

#else

extern "C" __attribute__((weak)) bool hs6620_ota_enabled(void) {
    return true;
}

/* Customizable BLE OTA name (max 28 chars: 31B adv - 3B flags overhead).
 * Set at compile time via -DHS6620_OTA_NAME="..." (Tools -> OTA Name menu)
 * or at runtime via hs6620_ota_set_name() in initVariant(). */
#ifndef HS6620_OTA_NAME
#define HS6620_OTA_NAME "FitPro-OTA"
#endif
static char g_ota_name[29] = HS6620_OTA_NAME;

extern "C" void hs6620_ota_set_name(const char *name) {
    if (!name || !*name) return;
    size_t n = strlen(name);
    if (n > 28) n = 28;
    memcpy(g_ota_name, name, n);
    g_ota_name[n] = '\0';
    /* NOTE: call this in initVariant() (runs before hs6620_ota_init).
     * Calling after OTA is up takes effect on the next reboot/re-advertise. */
}

extern "C" const char *hs6620_ota_get_name(void) {
    return g_ota_name;
}

extern "C" bool hs6620_ota_initialized(void);

static const uint32_t OTA_SLOT_A_ADDR = 0x030000u; /* Sector 0x30 (96 KB) */
static const uint32_t OTA_SLOT_B_ADDR = 0x050000u; /* Sector 0x50 (96 KB) */
static const uint32_t OTA_MAX_SIZE    = 96u * 1024u;
static const uint32_t MBR_ADDR        = 0x001000u;
static const uint32_t MBR_BAK_ADDR    = 0x002000u; /* Backup MBR (Boot ROM fallback) */
static const uint32_t CALIB_START     = 0x07C000u; /* NVDS + CPFT: NEVER touch */

/* 16 KB Boot ROM BLE Heap */
static uint8_t g_ota_ble_heap[16384] __attribute__((aligned(4)));

static void ota_get_heap_cb(uint32_t *base, uint32_t *size) {
    *base = (uint32_t)g_ota_ble_heap;
    *size = sizeof(g_ota_ble_heap);
}

static void ota_noop_cb(void) {}

static co_power_status_t ota_power_status_cb(void) {
    return POWER_IDLE;
}

static void ota_sleep_handler_cb(co_power_status_t status) {
    (void)status;
}

/* =========================================================================
 * Self-Contained JD9850 80x160 SPI Display & Animated OTA Bar
 * ========================================================================= */
static const uint16_t C_BLACK  = 0x0000;
static const uint16_t C_WHITE  = 0xFFFF;
static const uint16_t C_CYAN   = 0x07FF;
static const uint16_t C_GREEN  = 0x07E0;
static const uint16_t C_RED    = 0xF800;
static const uint16_t C_YELLOW = 0xFFE0;
static const uint16_t C_GREY   = 0xC618;
static const uint16_t C_NAVY   = 0x08C5;
static const uint16_t C_TRACK  = 0x1906;
static const uint16_t C_BORDER = 0x4C96;
static const uint16_t C_FILL   = 0x06DF;
static const uint16_t C_SHINE  = 0x9FFF;
static const uint16_t C_RING   = 0x2251;

static const uint8_t MINI_FONT[95][5] = {
    {0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x5F,0x00,0x00}, {0x00,0x07,0x00,0x07,0x00},
    {0x14,0x7F,0x14,0x7F,0x14}, {0x24,0x2A,0x7F,0x2A,0x12}, {0x23,0x13,0x08,0x64,0x62},
    {0x36,0x49,0x55,0x22,0x50}, {0x00,0x05,0x03,0x00,0x00}, {0x00,0x1C,0x22,0x41,0x00},
    {0x00,0x41,0x22,0x1C,0x00}, {0x14,0x08,0x3E,0x08,0x14}, {0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00}, {0x08,0x08,0x08,0x08,0x08}, {0x00,0x60,0x60,0x00,0x00},
    {0x20,0x10,0x08,0x04,0x02}, {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4B,0x31}, {0x18,0x14,0x12,0x7F,0x10},
    {0x27,0x45,0x45,0x45,0x39}, {0x3C,0x4A,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1E}, {0x00,0x36,0x36,0x00,0x00},
    {0x00,0x56,0x36,0x00,0x00}, {0x08,0x14,0x22,0x41,0x00}, {0x14,0x14,0x14,0x14,0x14},
    {0x00,0x41,0x22,0x14,0x08}, {0x02,0x01,0x51,0x09,0x06}, {0x32,0x49,0x79,0x41,0x3E},
    {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x49,0x49,0x49,0x36}, {0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C}, {0x7F,0x49,0x49,0x49,0x41}, {0x7F,0x09,0x09,0x09,0x01},
    {0x3E,0x41,0x49,0x49,0x7A}, {0x7F,0x08,0x08,0x08,0x7F}, {0x00,0x41,0x7F,0x41,0x00},
    {0x20,0x40,0x41,0x3F,0x01}, {0x7F,0x08,0x14,0x22,0x41}, {0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x02,0x0C,0x02,0x7F}, {0x7F,0x04,0x08,0x10,0x7F}, {0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06}, {0x3E,0x41,0x51,0x21,0x5E}, {0x7F,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31}, {0x01,0x01,0x7F,0x01,0x01}, {0x3F,0x40,0x40,0x40,0x3F},
    {0x1F,0x20,0x40,0x20,0x1F}, {0x3F,0x40,0x38,0x40,0x3F}, {0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07}, {0x61,0x51,0x49,0x45,0x43}, {0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20}, {0x00,0x41,0x41,0x7F,0x00}, {0x04,0x02,0x01,0x02,0x04},
    {0x40,0x40,0x40,0x40,0x40}, {0x00,0x01,0x02,0x04,0x00}, {0x20,0x54,0x54,0x54,0x78},
    {0x7F,0x48,0x44,0x44,0x38}, {0x38,0x44,0x44,0x44,0x20}, {0x38,0x44,0x44,0x48,0x7F},
    {0x38,0x54,0x54,0x54,0x18}, {0x08,0x7E,0x09,0x01,0x02}, {0x0C,0x52,0x52,0x52,0x3E},
    {0x7F,0x08,0x04,0x04,0x78}, {0x00,0x44,0x7D,0x40,0x00}, {0x20,0x40,0x44,0x3D,0x00},
    {0x7F,0x10,0x28,0x44,0x00}, {0x00,0x41,0x7F,0x40,0x00}, {0x7C,0x04,0x18,0x04,0x78},
    {0x7C,0x08,0x04,0x04,0x78}, {0x38,0x44,0x44,0x44,0x38}, {0x7C,0x14,0x14,0x14,0x08},
    {0x08,0x14,0x14,0x18,0x7C}, {0x7C,0x08,0x04,0x04,0x08}, {0x48,0x54,0x54,0x54,0x20},
    {0x04,0x3F,0x44,0x40,0x20}, {0x3C,0x40,0x40,0x20,0x7C}, {0x1C,0x20,0x40,0x20,0x1C},
    {0x3C,0x40,0x30,0x40,0x3C}, {0x44,0x28,0x10,0x28,0x44}, {0x0C,0x50,0x50,0x50,0x3C},
    {0x44,0x64,0x54,0x4C,0x44}, {0x00,0x08,0x36,0x41,0x00}, {0x00,0x00,0x7F,0x00,0x00},
    {0x00,0x41,0x36,0x08,0x00}, {0x10,0x08,0x08,0x10,0x08}
};

static void lcd_cmd(uint8_t c) {
    digitalWrite(PIN_LCD_DC, LOW);
    rom_spi_cs_low((void *)HS_SPI0_BASE);
    rom_spi_master_exchange((void *)HS_SPI0_BASE, &c, nullptr, 1);
    rom_spi_cs_high((void *)HS_SPI0_BASE);
}

static void lcd_dat(const uint8_t *buf, uint32_t len) {
    if (!buf || len == 0) return;
    digitalWrite(PIN_LCD_DC, HIGH);
    rom_spi_cs_low((void *)HS_SPI0_BASE);
    rom_spi_master_exchange((void *)HS_SPI0_BASE, buf, nullptr, len);
    rom_spi_cs_high((void *)HS_SPI0_BASE);
}

static void lcd_cmd_args(uint8_t c, const uint8_t *args, uint32_t n) {
    lcd_cmd(c);
    if (n > 0) lcd_dat(args, n);
}

static void lcd_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    uint8_t ca[4] = { (uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1 };
    uint8_t ra[4] = { (uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1 };
    lcd_cmd_args(0x2A, ca, 4);
    lcd_cmd_args(0x2B, ra, 4);
    lcd_cmd(0x2C);
}

static void lcd_fill_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    if (w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x >= 80 || y >= 160) return;
    if (x + w > 80)  w = 80 - x;
    if (y + h > 160) h = 160 - y;
    if (w <= 0 || h <= 0) return;

    lcd_window((uint16_t)x, (uint16_t)y, (uint16_t)(x + w - 1), (uint16_t)(y + h - 1));
    uint8_t row[160];
    uint8_t hi = (uint8_t)(color >> 8), lo = (uint8_t)(color & 0xFF);
    uint32_t total = (uint32_t)w * (uint32_t)h;
    uint32_t fn = (total < 80) ? total : 80;
    for (uint32_t i = 0; i < fn; i++) { row[i * 2] = hi; row[i * 2 + 1] = lo; }
    digitalWrite(PIN_LCD_DC, HIGH);
    rom_spi_cs_low((void *)HS_SPI0_BASE);
    while (total > 0) {
        uint32_t n = (total > 80) ? 80 : total;
        rom_spi_master_exchange((void *)HS_SPI0_BASE, row, nullptr, n * 2);
        total -= n;
    }
    rom_spi_cs_high((void *)HS_SPI0_BASE);
}

static void lcd_pixel(int16_t x, int16_t y, uint16_t c) {
    if (x < 0 || y < 0 || x >= 80 || y >= 160) return;
    lcd_window((uint16_t)x, (uint16_t)y, (uint16_t)x, (uint16_t)y);
    uint8_t b[2] = { (uint8_t)(c >> 8), (uint8_t)c };
    lcd_dat(b, 2);
}

static void lcd_circle(int16_t x0, int16_t y0, int16_t r, uint16_t c) {
    int16_t f = 1 - r, ddF_x = 1, ddF_y = -2 * r, x = 0, y = r;
    lcd_pixel(x0, y0 + r, c); lcd_pixel(x0, y0 - r, c);
    lcd_pixel(x0 + r, y0, c); lcd_pixel(x0 - r, y0, c);
    while (x < y) {
        if (f >= 0) { y--; ddF_y += 2; f += ddF_y; }
        x++; ddF_x += 2; f += ddF_x;
        lcd_pixel(x0 + x, y0 + y, c); lcd_pixel(x0 - x, y0 + y, c);
        lcd_pixel(x0 + x, y0 - y, c); lcd_pixel(x0 - x, y0 - y, c);
        lcd_pixel(x0 + y, y0 + x, c); lcd_pixel(x0 - y, y0 + x, c);
        lcd_pixel(x0 + y, y0 - x, c); lcd_pixel(x0 - y, y0 - x, c);
    }
}

static void lcd_text_centered(int16_t y, const char *s, uint8_t sz, uint16_t fg, uint16_t bg) {
    int16_t len = (int16_t)strlen(s);
    int16_t x = (80 - len * 6 * sz) / 2;
    if (x < 0) x = 0;
    for (int16_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20 || c > 0x7E) c = '?';
        const uint8_t *g = MINI_FONT[c - 0x20];
        for (int8_t col = 0; col < 6; col++) {
            uint8_t line = (col < 5) ? g[col] : 0;
            for (int8_t row = 0; row < 8; row++, line >>= 1) {
                uint16_t px = (line & 1) ? fg : bg;
                if (sz == 1) lcd_pixel(x + col, y + row, px);
                else lcd_fill_rect(x + col * sz, y + row * sz, sz, sz, px);
            }
        }
        x += 6 * sz;
    }
}

static void lcd_init_ota_panel() {
    pinMode(PIN_LCD_DC, OUTPUT);
    pinMode(PIN_LCD_BL, OUTPUT);
    digitalWrite(PIN_LCD_DC, HIGH);
    digitalWrite(PIN_LCD_BL, LOW);

    hs6620_pinmux_set(PIN_LCD_CS,   5);
    hs6620_pinmux_set(PIN_LCD_SCK,  6);
    hs6620_pinmux_set(PIN_LCD_MOSI, 4);
    rom_pmu_pin_mode_set(1u << PIN_LCD_MOSI, PMU_PIN_MODE_FLOAT);
    rom_spi_open((void *)HS_SPI0_BASE, 0, 0, 24000000);

    bool isFlashBoot = (((uintptr_t)&Reset_Handler) < 0x20000000u);
    if (isFlashBoot) {
        pinMode(PIN_LCD_RST, OUTPUT);
        digitalWrite(PIN_LCD_RST, HIGH);
        rom_co_delay_ms(5);
        digitalWrite(PIN_LCD_RST, LOW);
        rom_co_delay_ms(15);
        digitalWrite(PIN_LCD_RST, HIGH);
        rom_co_delay_ms(120);
    } else {
        rom_pmu_pin_mode_set(1u << PIN_LCD_RST, PMU_PIN_MODE_PU);
        rom_co_delay_ms(20);
    }

    lcd_cmd(0x01); /* SWRESET */
    rom_co_delay_ms(120);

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

    lcd_cmd_args(0xDF, d_df,   sizeof(d_df));
    lcd_cmd_args(0xDE, d_de0,  sizeof(d_de0));
    lcd_cmd_args(0xB2, d_b2,   sizeof(d_b2));
    lcd_cmd_args(0xB7, d_b7,   sizeof(d_b7));
    lcd_cmd_args(0xB9, d_b9,   sizeof(d_b9));
    lcd_cmd_args(0xBB, d_bb,   sizeof(d_bb));
    lcd_cmd_args(0xC1, d_c1,   sizeof(d_c1));
    lcd_cmd_args(0xC3, d_c3,   sizeof(d_c3));
    lcd_cmd_args(0xC4, d_c4,   sizeof(d_c4));
    lcd_cmd_args(0xC8, d_c8,   sizeof(d_c8));
    lcd_cmd_args(0xD0, d_d0,   sizeof(d_d0));
    lcd_cmd_args(0xD3, d_d3,   sizeof(d_d3));
    lcd_cmd_args(0xD7, d_d7,   sizeof(d_d7));
    lcd_cmd_args(0xDE, d_de1,  sizeof(d_de1));
    lcd_cmd_args(0xB2, d_b2_1, sizeof(d_b2_1));
    lcd_cmd_args(0xB7, d_b7_1, sizeof(d_b7_1));
    lcd_cmd_args(0xC2, d_c2_1, sizeof(d_c2_1));
    lcd_cmd_args(0xC5, d_c5_1, sizeof(d_c5_1));
    lcd_cmd_args(0x2A, d_2a,   sizeof(d_2a));
    lcd_cmd_args(0x2B, d_2b,   sizeof(d_2b));
    lcd_cmd(0x20); /* INVOFF */
    lcd_cmd_args(0x35, d_35,   sizeof(d_35));
    lcd_cmd_args(0x36, d_36,   sizeof(d_36));
    lcd_cmd_args(0x3A, d_3a,   sizeof(d_3a));
    lcd_cmd(0x11); /* SLPOUT */
    rom_co_delay_ms(120);
    lcd_cmd(0x29); /* DISPON */
    digitalWrite(PIN_LCD_BL, HIGH);
}

static int8_t   g_ui_last_pct = -1;
static uint16_t g_ui_last_kb  = 0xFFFF;
static uint16_t g_ui_phase    = 0;
static uint32_t g_ui_anim_ms  = 0;

static void ota_ui_draw_arrow(int8_t yOff, uint16_t col) {
    lcd_fill_rect(31, 36, 19, 21, C_BLACK);
    int16_t top = 38 + yOff;
    lcd_fill_rect(38, top, 5, 9, col);
    for (int16_t i = 0; i < 6; i++) {
        int16_t half = 6 - i;
        lcd_fill_rect(40 - half, top + 9 + i, half * 2 + 1, 1, col);
    }
    lcd_fill_rect(33, 55, 15, 2, C_BORDER);
}

static void ota_ui_draw_bar(uint8_t pct, uint16_t phase, uint16_t col, bool shimmer) {
    const uint16_t innerW = 64, innerH = 14;
    uint16_t fillW = (uint16_t)(((uint32_t)pct * innerW) / 100u);
    if (pct > 0 && fillW == 0) fillW = 1;
    if (fillW > innerW) fillW = innerW;

    uint8_t row[128];
    lcd_window(8, 114, 71, 127);
    for (uint16_t y = 0; y < innerH; y++) {
        bool topHi = (y < 2);
        for (uint16_t x = 0; x < innerW; x++) {
            uint16_t px = C_TRACK;
            if (x < fillW) {
                px = col;
                if (shimmer) {
                    uint16_t diag = (uint16_t)((x + y - phase) & 15u);
                    if (diag < 3u) px = C_SHINE;
                    else if (topHi) px = C_CYAN;
                }
            }
            row[x * 2]     = (uint8_t)(px >> 8);
            row[x * 2 + 1] = (uint8_t)(px & 0xFF);
        }
        lcd_dat(row, sizeof(row));
    }
}

static void ota_ui_status(const char *s, uint16_t col) {
    lcd_fill_rect(0, 138, 80, 12, C_BLACK);
    if (s) lcd_text_centered(140, s, 1, col, C_BLACK);
}

static void ota_ui_begin(const char *title) {
    g_ui_last_pct = -1;
    g_ui_last_kb  = 0xFFFF;
    g_ui_phase    = 0;
    g_ui_anim_ms  = millis();

    lcd_fill_rect(0, 0, 80, 160, C_BLACK);
    lcd_fill_rect(0, 0, 80, 20, C_NAVY);
    lcd_fill_rect(0, 20, 80, 1, C_BORDER);
    lcd_text_centered(6, title, 1, C_CYAN, C_NAVY);

    lcd_circle(40, 46, 16, C_RING);
    lcd_circle(40, 46, 15, C_RING);
    ota_ui_draw_arrow(0, C_CYAN);

    lcd_fill_rect(7, 112, 66, 1, C_BORDER);
    lcd_fill_rect(7, 129, 66, 1, C_BORDER);
    lcd_fill_rect(6, 113, 1, 16, C_BORDER);
    lcd_fill_rect(73, 113, 1, 16, C_BORDER);

    ota_ui_draw_bar(0, 0, C_FILL, true);
    lcd_text_centered(70, "  0%", 2, C_WHITE, C_BLACK);
}

static void ota_ui_update(uint32_t rx, uint32_t total) {
    if (total == 0) total = 1;
    if (rx > total) rx = total;
    uint8_t pct = (uint8_t)((rx * 100u) / total);
    if ((int8_t)pct != g_ui_last_pct) {
        g_ui_last_pct = (int8_t)pct;
        char buf[8];
        snprintf(buf, sizeof(buf), "%3u%%", (unsigned)pct);
        lcd_fill_rect(10, 70, 60, 16, C_BLACK);
        lcd_text_centered(70, buf, 2, C_WHITE, C_BLACK);
    }
    uint16_t rxKb = (uint16_t)(rx / 1024u);
    uint16_t totKb = (uint16_t)((total + 1023u) / 1024u);
    if (rxKb != g_ui_last_kb || rx == total) {
        g_ui_last_kb = rxKb;
        char buf[16];
        snprintf(buf, sizeof(buf), "%u/%u KB", (unsigned)rxKb, (unsigned)totKb);
        lcd_fill_rect(0, 94, 80, 10, C_BLACK);
        lcd_text_centered(94, buf, 1, C_GREY, C_BLACK);
    }
    uint32_t now = millis();
    if (now - g_ui_anim_ms >= 45) {
        g_ui_anim_ms = now;
        g_ui_phase++;
        ota_ui_draw_bar(pct, g_ui_phase, C_FILL, true);
        if ((g_ui_phase % 3u) == 0u) {
            static const int8_t bob[6] = { -1, 0, 1, 2, 1, 0 };
            ota_ui_draw_arrow(bob[(g_ui_phase / 3u) % 6u], C_CYAN);
        }
    }
}

/* =========================================================================
 * BLE OTA State & Flash Writer
 * ========================================================================= */
enum CoreOtaState : uint8_t {
    CORE_OTA_IDLE = 0,
    CORE_OTA_RECEIVING = 1,
    CORE_OTA_COMMIT = 2,
    CORE_OTA_DONE = 3,
};

static bool     g_ota_ready     = false;

extern "C" bool hs6620_ota_initialized(void) {
    return g_ota_ready;
}
static uint16_t g_conn_handle   = 0xFFFFu;
static uint16_t g_svc_handle    = 0;
static uint16_t g_rx_handle     = 0;
static uint16_t g_tx_handle     = 0;
static uint8_t  g_nus_uuid_type = 0;

static volatile CoreOtaState g_ota_state = CORE_OTA_IDLE;
static uint32_t g_slot_addr     = OTA_SLOT_A_ADDR;
static uint8_t  g_slot_sector   = 0x30u;
static uint32_t g_total_len     = 0;
static uint16_t g_expected_crc  = 0;
static uint32_t g_rx_bytes      = 0;
static uint32_t g_flash_written = 0;
static uint8_t  g_page_buf[256];
static uint16_t g_page_fill     = 0;
static uint8_t  g_sector_buf[4096];

static void ota_send_text(const char *s) {
    if (g_conn_handle == 0xFFFFu || g_tx_handle == 0 || !s) return;
    uint16_t len = (uint16_t)strlen(s);
    ble_gatts_hvx_params_t hvx;
    hvx.handle = g_tx_handle;
    hvx.type   = BLE_GATT_HVX_NOTIFICATION;
    hvx.offset = 0;
    hvx.p_len  = &len;
    hvx.p_data = (uint8_t *)s;
    rom_sd_ble_gatts_hvx(g_conn_handle, &hvx);
}

static void ota_start_adv() {
    uint8_t adv[31];
    uint8_t idx = 0;
    const char *name = g_ota_name;
    size_t nlen = strlen(name);
    if (nlen > 28) nlen = 28;
    adv[idx++] = 2;
    adv[idx++] = 0x01;
    adv[idx++] = 0x06;
    adv[idx++] = (uint8_t)(nlen + 1);
    adv[idx++] = 0x09;
    memcpy(&adv[idx], name, nlen);
    idx += (uint8_t)nlen;
    rom_sd_ble_gap_adv_data_set(adv, idx, nullptr, 0);

    ble_gap_adv_params_t params;
    memset(&params, 0, sizeof(params));
    params.type     = 0x00; /* ADV_IND */
    params.interval = 160;  /* 100 ms */
    rom_sd_ble_gap_adv_start(&params);
}

/* Battery + charger + uptime telemetry in scan response (company 0xFFFF):
 * AD = [len][0xFF][FF FF][raw u16LE][mv u16LE][pct u8][level u8][chg u8]
 *      [uptime u16LE s][rst u8 = PMU RST_STAT low byte],
 * chg = rom_pmu_charger_status(): 0=unplugged, 1=charging, 2=full.
 * Refreshed every 10 s when idle + disconnected so the host can iterate
 * (`--list`) without asking the human to read the LCD. Never touched
 * mid-transfer or while connected. */
static uint32_t g_batt_last_ms = 0;
static bool g_batt_first = true;

static uint8_t ota_build_adv(uint8_t *adv) {
    uint8_t idx = 0;
    size_t nlen = strlen(g_ota_name);
    if (nlen > 28) nlen = 28;
    adv[idx++] = 2;
    adv[idx++] = 0x01;
    adv[idx++] = 0x06;
    adv[idx++] = (uint8_t)(nlen + 1);
    adv[idx++] = 0x09;
    memcpy(&adv[idx], g_ota_name, nlen);
    idx += (uint8_t)nlen;
    return idx;
}

static void ota_push_battery_sr(void) {
    if (g_ota_state != CORE_OTA_IDLE || g_conn_handle != 0xFFFFu) return;
    int raw = hs6620_battery_raw(); /* single ~3 ms conversion */
    if (raw < 0) return;
    int mv = hs6620_battery_mv_from_raw(raw);
    int lv = hs6620_battery_level_from_raw(raw);
    int pct = hs6620_battery_percent_from_level(lv);
    int chg = (int)rom_pmu_charger_status(); /* 0=unplugged,1=charging,2=full */
    if (chg < 0 || chg > 2) chg = 0;
    uint16_t up = (uint16_t)(millis() / 1000u);
    if (up > 65000u) up = 65000u;
    uint8_t rst = (uint8_t)(HS_PMU_RST_STAT & 0xFFu);
    uint8_t sr[14];
    sr[0] = 13; sr[1] = 0xFF; sr[2] = 0xFF; sr[3] = 0xFF;
    sr[4] = (uint8_t)(raw & 0xFF); sr[5] = (uint8_t)((raw >> 8) & 0xFF);
    sr[6] = (uint8_t)(mv & 0xFF);  sr[7] = (uint8_t)((mv >> 8) & 0xFF);
    sr[8] = (uint8_t)(pct < 0 ? 0xFF : pct);
    sr[9] = (uint8_t)(lv < 0 ? 0xFF : lv);
    sr[10] = (uint8_t)chg;
    sr[11] = (uint8_t)(up & 0xFF); sr[12] = (uint8_t)((up >> 8) & 0xFF);
    sr[13] = rst;
    uint8_t adv[31];
    uint8_t alen = ota_build_adv(adv);
    rom_sd_ble_gap_adv_stop();
    rom_sd_ble_gap_adv_data_set(adv, alen, sr, sizeof(sr));
    ble_gap_adv_params_t params;
    memset(&params, 0, sizeof(params));
    params.type     = 0x00;
    params.interval = 160;
    rom_sd_ble_gap_adv_start(&params);
}

static bool safe_flash_erase(uint32_t addr, uint32_t len) {
    /* CRITICAL: len == 0 in rom_sf_erase() triggers full-chip erase! */
    if (len == 0 || (len & 0xFFFu) != 0) return false;
    if (addr < 0x001000u || (addr + len) > CALIB_START) return false;
    rom_sf_enable();
    rom_sf_erase(addr, len, 0);
    return true;
}

static bool safe_flash_write(uint32_t addr, const uint8_t *buf, uint32_t len) {
    if (!buf || len == 0) return false;
    if (addr < 0x001000u || (addr + len) > CALIB_START) return false;
    rom_sf_enable();
    rom_sf_write(addr, buf, len);
    return true;
}

static bool flush_page() {
    if (g_page_fill == 0) return true;
    uint32_t n = g_page_fill;
    if (!safe_flash_write(g_slot_addr + g_flash_written, g_page_buf, n)) return false;
    g_flash_written += n;
    g_page_fill = 0;
    return true;
}

static void ota_commit() {
    if (!flush_page()) {
        ota_ui_status("WRITE ERR", C_RED);
        ota_send_text("ERR\n");
        g_ota_state = CORE_OTA_IDLE;
        return;
    }

    ota_ui_status("Check CRC...", C_YELLOW);
    uint16_t crc = 0;
    uint32_t vec13 = 0;
    uint32_t pos = 0;
    while (pos < g_total_len) {
        uint32_t chunk = g_total_len - pos;
        if (chunk > sizeof(g_page_buf)) chunk = sizeof(g_page_buf);
        rom_sf_read(g_slot_addr + pos, g_page_buf, chunk);
        if (pos == 0 && chunk >= 0x38) memcpy(&vec13, &g_page_buf[0x34], 4);
        crc = rom_crc16_xmodem(crc, g_page_buf, chunk);
        pos += chunk;
    }

    if (vec13 != 0x66200400u || crc != g_expected_crc) {
        ota_ui_draw_bar((uint8_t)((g_rx_bytes * 100u) / g_total_len), 0, C_RED, false);
        ota_ui_status("CRC FAIL", C_RED);
        ota_send_text("ERR\n");
        g_ota_state = CORE_OTA_IDLE;
        return;
    }

    rom_sf_read(MBR_ADDR, g_sector_buf, sizeof(g_sector_buf));
    if (g_sector_buf[0x1FE] != 0x55 || g_sector_buf[0x1FF] != 0xAA) {
        ota_ui_status("BAD MBR", C_RED);
        ota_send_text("ERR\n");
        g_ota_state = CORE_OTA_IDLE;
        return;
    }

    uint8_t *ent = &g_sector_buf[0x180];
    ent[0]  = 0xFF; ent[1]  = 0xFF;
    ent[2]  = 0x60; ent[3]  = 0xFF;
    ent[4]  = (uint8_t)(crc & 0xFFu);
    ent[5]  = (uint8_t)(crc >> 8);
    ent[6]  = g_slot_sector;
    ent[7]  = 0x00; ent[8]  = 0x00; ent[9]  = 0x00;
    ent[10] = (uint8_t)(g_total_len & 0xFFu);
    ent[11] = (uint8_t)((g_total_len >> 8) & 0xFFu);
    ent[12] = (uint8_t)((g_total_len >> 16) & 0xFFu);
    ent[13] = (uint8_t)((g_total_len >> 24) & 0xFFu);
    ent[14] = 0xFF; ent[15] = 0xFF;

    /* Write the SAME patched entry to both MBR copies (primary 0x001000 +
     * backup 0x002000). The Boot ROM falls back to the backup copy when the
     * primary's 0x55AA magic is missing, so keeping both in sync means a
     * power blip during the primary update still boots the new image.
     * Factory units ship with the backup erased (verified in the stock
     * dump) — writing the full patched sector recreates it. */
    static const uint32_t mbr_addrs[2] = { MBR_ADDR, MBR_BAK_ADDR };
    for (int i = 0; i < 2; i++) {
        if (!safe_flash_erase(mbr_addrs[i], sizeof(g_sector_buf)) ||
            !safe_flash_write(mbr_addrs[i], g_sector_buf, sizeof(g_sector_buf))) {
            ota_ui_status("MBR ERR", C_RED);
            ota_send_text("ERR\n");
            g_ota_state = CORE_OTA_IDLE;
            return;
        }
    }

    g_ota_state = CORE_OTA_DONE;
    ota_ui_update(g_total_len, g_total_len);
    ota_ui_draw_bar(100, 0, C_GREEN, false);
    ota_ui_status("UPDATED!", C_GREEN);
    ota_send_text("DONE\n");

    /* Pump BLE coroutine so "DONE\n" notification transmits cleanly before reboot */
    uint32_t t0 = millis();
    while (millis() - t0 < 500u) {
        rom_co_sche_once();
    }
    delay(800);
    rom_pmu_force_reboot();
}

static void ota_on_ble_evt(void *p_ble_evt) {
    if (!p_ble_evt) return;
    const uint8_t *raw = (const uint8_t *)p_ble_evt;
    uint16_t evt_id = (uint16_t)(raw[0] | (raw[1] << 8));
    uint16_t conn_h = (uint16_t)(raw[4] | (raw[5] << 8));

    if (evt_id == BLE_GAP_EVT_CONNECTED) {
        g_conn_handle = conn_h;
    } else if (evt_id == BLE_GAP_EVT_DISCONNECTED) {
        g_conn_handle = 0xFFFFu;
        if (g_ota_state != CORE_OTA_DONE) {
            g_ota_state = CORE_OTA_IDLE;
            ota_start_adv();
        }
    } else if (evt_id == BLE_GATTS_EVT_WRITE) {
        uint16_t handle = (uint16_t)(raw[6]  | (raw[7]  << 8));
        uint16_t len    = (uint16_t)(raw[30] | (raw[31] << 8));
        const uint8_t *data = &raw[32];
        if (handle != g_rx_handle || len == 0) return;

        uint8_t cmd = data[0];
        if (cmd == 0x01 && len >= 7) {
            uint32_t fwLen = (uint32_t)data[1] | ((uint32_t)data[2] << 8) |
                             ((uint32_t)data[3] << 16) | ((uint32_t)data[4] << 24);
            uint16_t crc   = (uint16_t)data[5] | ((uint16_t)data[6] << 8);
            if (fwLen < 64 || fwLen > OTA_MAX_SIZE) {
                ota_send_text("ERR_LEN\n");
                return;
            }

            /* A/B ping-pong: pick the inactive slot */
            rom_sf_read(MBR_ADDR, g_sector_buf, 0x200);
            if (g_sector_buf[0x186] == 0x30u) {
                g_slot_addr   = OTA_SLOT_B_ADDR;
                g_slot_sector = 0x50u;
            } else {
                g_slot_addr   = OTA_SLOT_A_ADDR;
                g_slot_sector = 0x30u;
            }

            lcd_init_ota_panel();
            ota_ui_begin("BLE OTA");
            ota_ui_status("Erasing...", C_YELLOW);

            uint32_t eraseLen = (fwLen + 0xFFFu) & ~0xFFFu;
            if (!safe_flash_erase(g_slot_addr, eraseLen)) {
                ota_ui_status("ERASE ERR", C_RED);
                ota_send_text("ERR\n");
                return;
            }

            g_total_len     = fwLen;
            g_expected_crc  = crc;
            g_rx_bytes      = 0;
            g_flash_written = 0;
            g_page_fill     = 0;
            g_ota_state     = CORE_OTA_RECEIVING;
            ota_ui_status("Downloading...", C_CYAN);
            ota_send_text("OK\n");
        } else if (cmd == 0x02 && g_ota_state == CORE_OTA_RECEIVING && len > 1) {
            const uint8_t *p = &data[1];
            uint16_t rem = len - 1;
            while (rem > 0) {
                uint16_t space = (uint16_t)(sizeof(g_page_buf) - g_page_fill);
                uint16_t take  = (rem < space) ? rem : space;
                memcpy(&g_page_buf[g_page_fill], p, take);
                g_page_fill += take;
                g_rx_bytes  += take;
                p           += take;
                rem         -= take;
                if (g_page_fill == sizeof(g_page_buf)) {
                    if (!flush_page()) {
                        ota_ui_status("WRITE ERR", C_RED);
                        ota_send_text("ERR\n");
                        g_ota_state = CORE_OTA_IDLE;
                        return;
                    }
                }
            }
            ota_ui_update(g_rx_bytes, g_total_len);
        } else if (cmd == 0x03 && g_ota_state == CORE_OTA_RECEIVING) {
            g_ota_state = CORE_OTA_COMMIT;
        }
    }
}

extern "C" void hs6620_ota_init(bool rescueMode) {
    if (g_ota_ready) return;

    noInterrupts();
    *(volatile uint32_t *)0xE000E180u = 0x00000003u; /* Disable IRQ 0/1 */
    *(volatile uint32_t *)0xE000E280u = 0x00000003u; /* Clear pending IRQ 0/1 */

    *(volatile uint32_t *)0x2001FDE8u = 0x3Cu;
    rom_co_allocator_init(nullptr, ota_get_heap_cb);
    rom_co_mem_init();

    rom_sf_open();
    rom_sf_detect(0, 0, 0);
    rom_cfg_init(0, 0);
    rom_pmu_calib_init();

    rom_co_power_register_sleep_hdlr(ota_sleep_handler_cb);
    rom_co_power_register_user_status(ota_power_status_cb);
    rom_co_power_sleep_enable(false);

    *(volatile uint32_t *)0x400E00ECu |= 2u;

    rom_ble_init_1(0);
    rom_ble_init_2(ota_noop_cb);
    rom_ble_init_3();
    rom_ble_init_4();
    rom_ble_init_5();
    rom_ble_init_6(0);
    rom_ble_gap_init();
    rom_ble_init_7();

    /* Cold-POR RF/VCO/PLL calibration (app 0x787c) */
    rom_pmu_ana_enable(1u, 8u);
    rom_calib_rf_temp(20);
    rom_calib_rf_1();
    rom_calib_rf_2();
    rom_calib_rf_3();
    rom_calib_rf_4();
    rom_pmu_ana_enable(0u, 8u);

    rom_rf_init_extra();
    rom_sf_delay_cfg(1000);

    *(volatile uint32_t *)0x400E004Cu = (*(volatile uint32_t *)0x400E004Cu & ~0x1FFu) | 6u;
    uint32_t v = *(volatile uint32_t *)0x400E0050u;
    v |= 0xC00u;
    v = (v & ~0xE0000u) | 0x40000u;
    v = (v & ~0x700000u) | 0x100000u;
    *(volatile uint32_t *)0x400E0050u = v;

    rom_sd_ble_evt_handler_set(ota_on_ble_evt);

    ble_gap_conn_sec_mode_t open_perm = { 1, 1 };
    rom_sd_ble_gap_device_name_set(&open_perm, (const uint8_t *)g_ota_name,
                                   (uint16_t)strlen(g_ota_name));

    ble_gap_conn_params_t ppcp = { 16, 32, 0, 400 };
    rom_sd_ble_gap_ppcp_set(&ppcp);

    static const ble_uuid128_t nus_base = {{
        0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0,
        0x93, 0xF3, 0xA3, 0xB5, 0x00, 0x00, 0x40, 0x6E
    }};
    rom_sd_ble_uuid_vs_add(&nus_base, &g_nus_uuid_type);

    ble_uuid_t svc_uuid = { 0x0001u, g_nus_uuid_type };
    rom_sd_ble_gatts_service_add(BLE_GATTS_SRVC_TYPE_PRIMARY, &svc_uuid, &g_svc_handle);

    ble_gatts_attr_md_t rx_md;
    memset(&rx_md, 0, sizeof(rx_md));
    rx_md.read_perm  = { 1, 1 };
    rx_md.write_perm = { 1, 1 };
    rx_md.vloc = 1;
    rx_md.vlen = 1;

    ble_gatts_char_md_t rx_cmd;
    memset(&rx_cmd, 0, sizeof(rx_cmd));
    rx_cmd.char_props = 0x0Cu;

    ble_uuid_t rx_uuid = { 0x0002u, g_nus_uuid_type };
    ble_gatts_attr_t rx_attr;
    memset(&rx_attr, 0, sizeof(rx_attr));
    rx_attr.p_uuid    = &rx_uuid;
    rx_attr.p_attr_md = &rx_md;
    rx_attr.max_len   = 20;

    ble_gatts_char_handles_t rx_h;
    memset(&rx_h, 0, sizeof(rx_h));
    rom_sd_ble_gatts_char_add(g_svc_handle, &rx_cmd, &rx_attr, &rx_h);
    g_rx_handle = rx_h.value_handle;

    ble_gatts_attr_md_t cccd_md;
    memset(&cccd_md, 0, sizeof(cccd_md));
    cccd_md.read_perm  = { 1, 1 };
    cccd_md.write_perm = { 1, 1 };
    cccd_md.vloc = 1;

    ble_gatts_attr_md_t tx_md;
    memset(&tx_md, 0, sizeof(tx_md));
    tx_md.read_perm = { 1, 1 };
    tx_md.vloc = 1;
    tx_md.vlen = 1;

    ble_gatts_char_md_t tx_cmd;
    memset(&tx_cmd, 0, sizeof(tx_cmd));
    tx_cmd.char_props = 0x10u;
    tx_cmd.p_cccd_md  = &cccd_md;

    ble_uuid_t tx_uuid = { 0x0003u, g_nus_uuid_type };
    ble_gatts_attr_t tx_attr;
    memset(&tx_attr, 0, sizeof(tx_attr));
    tx_attr.p_uuid    = &tx_uuid;
    tx_attr.p_attr_md = &tx_md;
    tx_attr.max_len   = 20;

    ble_gatts_char_handles_t tx_h;
    memset(&tx_h, 0, sizeof(tx_h));
    rom_sd_ble_gatts_char_add(g_svc_handle, &tx_cmd, &tx_attr, &tx_h);
    g_tx_handle = tx_h.value_handle;

    ota_start_adv();
    g_ota_ready = true;
    interrupts();

    if (rescueMode) {
        pinMode(PIN_TOUCH, INPUT_PULLUP);
        lcd_init_ota_panel();
        ota_ui_begin("OTA RESCUE");
        ota_ui_status(g_ota_name, C_YELLOW);
        uint32_t rescue_t0 = millis();
        uint32_t touch_t0 = 0;
        bool touching = false;
        bool hint_on = false;
        for (;;) {
            hs6620_ota_poll();
            // Only allow exit when idle (not mid-transfer). During
            // RECEIVING/COMMIT the UI status belongs to the OTA flow.
            if (g_ota_state != CORE_OTA_IDLE) {
                touching = false;
                continue;
            }
            uint32_t now = millis();
            // Alternate hint so an assembled watch shows how to leave
            // without a power-cycle: "<name>" <-> "Hold 3s exit".
            if (!touching && (now - rescue_t0 >= 2500u)) {
                rescue_t0 = now;
                hint_on = !hint_on;
                ota_ui_status(hint_on ? "Hold 3s exit" : g_ota_name,
                              hint_on ? C_GREY : C_YELLOW);
            }
            if (digitalRead(PIN_TOUCH) == LOW) {
                if (!touching) {
                    touching = true;
                    touch_t0 = now;
                }
                uint32_t held = now - touch_t0;
                if (held >= 300u) {
                    char buf[16];
                    unsigned remain = (held >= 3000u) ? 0u : (unsigned)(3u - held / 1000u);
                    snprintf(buf, sizeof(buf), "Exit %us", remain);
                    ota_ui_status(buf, C_CYAN);
                }
                if (held >= 3000u) {
                    // Hold-to-exit: leave rescue, boot normal sketch.
                    // Must wait for release first, otherwise main.cpp's
                    // 1.5s touch-hold check would re-enter rescue.
                    *(volatile uint32_t *)0x2001DFFCu = 0u;
                    ota_ui_begin("REBOOTING");
                    ota_ui_status("Release btn!", C_GREEN);
                    uint32_t wait_t0 = millis();
                    while (digitalRead(PIN_TOUCH) == LOW) {
                        hs6620_ota_poll();
                        if (millis() - wait_t0 > 10000u) break;
                    }
                    delay(200);
                    rom_pmu_force_reboot();
                    while (1) {}
                }
            } else {
                touching = false;
            }
        }
    }
}

extern "C" void hs6620_ota_poll(void) {
    if (!g_ota_ready) return;
    static bool in_poll = false;
    if (in_poll) return;
    in_poll = true;

    rom_co_sche_once();

    /* Once an OTA transfer starts, own the loop until COMMIT or disconnect */
    while (g_ota_state == CORE_OTA_RECEIVING) {
        rom_co_sche_once();
        ota_ui_update(g_rx_bytes, g_total_len);
    }

    if (g_ota_state == CORE_OTA_COMMIT) {
        ota_commit();
    }

    /* Idle battery telemetry: refresh scan response every 10 s (first poll
     * immediately) so `--list` shows raw/mV/pct without LCD reads. */
    if (g_ota_state == CORE_OTA_IDLE && g_conn_handle == 0xFFFFu) {
        uint32_t now = millis();
        if (g_batt_first || (now - g_batt_last_ms >= 10000u)) {
            g_batt_first = false;
            g_batt_last_ms = now;
            ota_push_battery_sr();
        }
    }

    in_poll = false;
}

#endif /* DISABLE_OTA */
