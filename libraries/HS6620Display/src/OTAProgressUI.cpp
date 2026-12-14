/*
 * OTAProgressUI implementation — 80x160 RGB565 animated OTA progress screen
 */
#include "OTAProgressUI.h"
#include <stdio.h>

static const uint16_t COL_BG         = 0x0000; /* Pure black */
static const uint16_t COL_HEADER_BG  = 0x08C5; /* Deep navy */
static const uint16_t COL_BAR_TRACK  = 0x1906; /* Dark slate */
static const uint16_t COL_BAR_BORDER = 0x4C96; /* Soft steel-cyan */
static const uint16_t COL_BAR_FILL   = 0x06DF; /* Bright cyan */
static const uint16_t COL_BAR_SHINE  = 0x9FFF; /* Bright shimmer highlight */
static const uint16_t COL_RING       = 0x2251; /* Subtle dark-blue ring */

static const int16_t BAR_X = 6;
static const int16_t BAR_Y = 112;
static const int16_t BAR_W = 68;
static const int16_t BAR_H = 18;

static const int16_t ICON_CX = 40;
static const int16_t ICON_CY = 46;
static const int16_t ICON_R  = 16;

OTAProgressUI::OTAProgressUI(JD9850 &display)
    : _tft(display), _received(0), _total(1), _lastPct(-1),
      _lastKb(0xFFFF), _animPhase(0), _lastAnimMs(0), _finished(false) {}

void OTAProgressUI::drawCenteredText(int16_t y, const char *text, uint8_t size, uint16_t fg, uint16_t bg) {
    int16_t len = (int16_t)strlen(text);
    int16_t w = len * 6 * (int16_t)size;
    int16_t x = ((int16_t)_tft.width() - w) / 2;
    if (x < 0) x = 0;
    _tft.setTextSize(size);
    _tft.setTextColor(fg, bg);
    _tft.setCursor(x, y);
    _tft.print(text);
}

void OTAProgressUI::begin(const char *title) {
    _received   = 0;
    _total      = 1;
    _lastPct    = -1;
    _lastKb     = 0xFFFF;
    _animPhase  = 0;
    _lastAnimMs = millis();
    _finished   = false;

    _tft.fillScreen(COL_BG);

    /* Top header bar */
    _tft.fillRect(0, 0, 80, 20, COL_HEADER_BG);
    _tft.drawFastHLine(0, 20, 80, COL_BAR_BORDER);
    drawCenteredText(6, title ? title : "BLE OTA", 1, JD9850_CYAN, COL_HEADER_BG);

    /* Icon ring */
    _tft.drawCircle(ICON_CX, ICON_CY, ICON_R, COL_RING);
    _tft.drawCircle(ICON_CX, ICON_CY, ICON_R - 1, COL_RING);
    drawArrowIcon(0, JD9850_CYAN);

    /* Progress bar outer frame with subtle chamfered corners */
    _tft.drawFastHLine(BAR_X + 1, BAR_Y, BAR_W - 2, COL_BAR_BORDER);
    _tft.drawFastHLine(BAR_X + 1, BAR_Y + BAR_H - 1, BAR_W - 2, COL_BAR_BORDER);
    _tft.drawFastVLine(BAR_X, BAR_Y + 1, BAR_H - 2, COL_BAR_BORDER);
    _tft.drawFastVLine(BAR_X + BAR_W - 1, BAR_Y + 1, BAR_H - 2, COL_BAR_BORDER);

    drawProgressBar(0, 0, COL_BAR_FILL, true);
    drawPercentText(0);
    setStatus("Starting...", JD9850_LIGHTGREY);
}

void OTAProgressUI::drawArrowIcon(int8_t yOffset, uint16_t color) {
    /* Clear interior of ring (22x22 box inside radius 16) */
    _tft.fillRect(ICON_CX - 9, ICON_CY - 10, 19, 21, COL_BG);

    int16_t top = ICON_CY - 8 + yOffset;
    /* Shaft */
    _tft.fillRect(ICON_CX - 2, top, 5, 9, color);
    /* Arrowhead triangle */
    for (int16_t i = 0; i < 6; i++) {
        int16_t half = 6 - i;
        _tft.drawFastHLine(ICON_CX - half, top + 9 + i, half * 2 + 1, color);
    }
    /* Base tray line */
    _tft.fillRect(ICON_CX - 7, ICON_CY + 9, 15, 2, COL_BAR_BORDER);
}

void OTAProgressUI::drawCheckIcon(uint16_t color) {
    _tft.fillCircle(ICON_CX, ICON_CY, ICON_R - 2, COL_BG);
    _tft.drawCircle(ICON_CX, ICON_CY, ICON_R, color);
    _tft.drawCircle(ICON_CX, ICON_CY, ICON_R - 1, color);

    /* Thick checkmark */
    for (int16_t d = -1; d <= 1; d++) {
        _tft.drawLine(ICON_CX - 7, ICON_CY + d, ICON_CX - 2, ICON_CY + 5 + d, color);
        _tft.drawLine(ICON_CX - 2, ICON_CY + 5 + d, ICON_CX + 8, ICON_CY - 6 + d, color);
    }
}

void OTAProgressUI::drawErrorIcon(uint16_t color) {
    _tft.fillCircle(ICON_CX, ICON_CY, ICON_R - 2, COL_BG);
    _tft.drawCircle(ICON_CX, ICON_CY, ICON_R, color);
    _tft.drawCircle(ICON_CX, ICON_CY, ICON_R - 1, color);

    /* Thick X */
    for (int16_t d = -1; d <= 1; d++) {
        _tft.drawLine(ICON_CX - 6, ICON_CY - 6 + d, ICON_CX + 6, ICON_CY + 6 + d, color);
        _tft.drawLine(ICON_CX + 6, ICON_CY - 6 + d, ICON_CX - 6, ICON_CY + 6 + d, color);
    }
}

void OTAProgressUI::drawProgressBar(uint8_t pct, uint16_t phase, uint16_t barColor, bool shimmer) {
    const uint16_t innerX = (uint16_t)(BAR_X + 2);
    const uint16_t innerY = (uint16_t)(BAR_Y + 2);
    const uint16_t innerW = (uint16_t)(BAR_W - 4); /* 64 px */
    const uint16_t innerH = (uint16_t)(BAR_H - 4); /* 14 px */

    uint16_t fillW = (uint16_t)(((uint32_t)pct * innerW) / 100u);
    if (pct > 0 && fillW == 0) fillW = 1;
    if (fillW > innerW) fillW = innerW;

    /* Stream the entire 64x14 bar interior in one window (zero flicker!) */
    uint16_t rowBuf[64];
    _tft.setAddrWindow(innerX, innerY, innerX + innerW - 1, innerY + innerH - 1);

    for (uint16_t y = 0; y < innerH; y++) {
        /* Subtle vertical shading: brighter near top, deeper at bottom */
        bool topHighlight = (y == 0 || y == 1);
        for (uint16_t x = 0; x < innerW; x++) {
            if (x < fillW) {
                uint16_t c = barColor;
                if (shimmer) {
                    /* Diagonal candy-stripe highlight sliding left-to-right */
                    uint16_t diag = (uint16_t)((x + y - phase) & 15u);
                    if (diag < 3u) {
                        c = COL_BAR_SHINE;
                    } else if (topHighlight) {
                        c = JD9850_CYAN;
                    }
                }
                rowBuf[x] = c;
            } else {
                rowBuf[x] = COL_BAR_TRACK;
            }
        }
        _tft.pushColors(rowBuf, innerW);
    }
}

void OTAProgressUI::drawPercentText(uint8_t pct) {
    if ((int8_t)pct == _lastPct) return;
    _lastPct = (int8_t)pct;

    char buf[8];
    snprintf(buf, sizeof(buf), "%3u%%", (unsigned)pct);
    _tft.fillRect(10, 70, 60, 16, COL_BG);
    drawCenteredText(70, buf, 2, JD9850_WHITE, COL_BG);
}

void OTAProgressUI::drawBytesText(uint32_t received, uint32_t total) {
    uint16_t rxKb = (uint16_t)(received / 1024u);
    uint16_t totKb = (uint16_t)((total + 1023u) / 1024u);
    if (rxKb == _lastKb && received < total) return;
    _lastKb = rxKb;

    char buf[16];
    snprintf(buf, sizeof(buf), "%u/%u KB", (unsigned)rxKb, (unsigned)totKb);
    _tft.fillRect(0, 94, 80, 10, COL_BG);
    drawCenteredText(94, buf, 1, JD9850_LIGHTGREY, COL_BG);
}

void OTAProgressUI::update(uint32_t receivedBytes, uint32_t totalBytes) {
    if (_finished) return;
    if (totalBytes == 0) totalBytes = 1;
    if (receivedBytes > totalBytes) receivedBytes = totalBytes;

    _received = receivedBytes;
    _total    = totalBytes;

    uint8_t pct = (uint8_t)((receivedBytes * 100u) / totalBytes);
    drawPercentText(pct);
    drawBytesText(receivedBytes, totalBytes);
    tick();
}

void OTAProgressUI::tick() {
    if (_finished) return;

    uint32_t now = millis();
    if (now - _lastAnimMs < 45) return; /* ~22 FPS smooth shimmer & bobbing arrow */
    _lastAnimMs = now;
    _animPhase++;

    uint8_t pct = (uint8_t)((_received * 100u) / _total);
    drawProgressBar(pct, _animPhase, COL_BAR_FILL, true);

    /* Gentle 4-step downward bobbing arrow every 3 frames */
    if ((_animPhase % 3u) == 0u) {
        static const int8_t bobTable[6] = { -1, 0, 1, 2, 1, 0 };
        int8_t yOff = bobTable[(_animPhase / 3u) % 6u];
        drawArrowIcon(yOff, JD9850_CYAN);
    }
}

void OTAProgressUI::setStatus(const char *status, uint16_t color) {
    _tft.fillRect(0, 138, 80, 12, COL_BG);
    if (status) {
        drawCenteredText(140, status, 1, color, COL_BG);
    }
}

void OTAProgressUI::showDone(const char *msg) {
    _finished = true;
    drawPercentText(100);
    drawProgressBar(100, 0, JD9850_GREEN, false);
    drawCheckIcon(JD9850_GREEN);
    setStatus(msg ? msg : "UPDATED!", JD9850_GREEN);
}

void OTAProgressUI::showError(const char *msg) {
    _finished = true;
    uint8_t pct = (uint8_t)((_received * 100u) / _total);
    drawProgressBar(pct, 0, JD9850_RED, false);
    drawErrorIcon(JD9850_RED);
    setStatus(msg ? msg : "OTA FAILED", JD9850_RED);
}
