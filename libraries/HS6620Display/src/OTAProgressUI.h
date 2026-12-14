/*
 * OTAProgressUI — Flicker-free animated OTA download screen for JD9850 (80x160)
 *
 * Designed to be driven directly by BLE OTA or Serial OTA chunk callbacks:
 *   otaUI.begin("BLE OTA");
 *   otaUI.update(bytesReceived, totalBytes);
 *   otaUI.setStatus("Verifying...");
 *   otaUI.showDone();
 */
#ifndef OTA_PROGRESS_UI_H
#define OTA_PROGRESS_UI_H

#include "JD9850.h"

class OTAProgressUI {
public:
    explicit OTAProgressUI(JD9850 &display);

    /* Draw initial OTA screen chrome and reset animation state */
    void begin(const char *title = "BLE OTA");

    /* Update progress bar, animated shimmer, bobbing arrow, and percentage */
    void update(uint32_t receivedBytes, uint32_t totalBytes);

    /* Advance animation frames even between received chunks */
    void tick();

    /* Update bottom status label (e.g. "Connecting...", "Verifying CRC") */
    void setStatus(const char *status, uint16_t color = JD9850_LIGHTGREY);

    /* Transition icon + bar to green completion state */
    void showDone(const char *msg = "UPDATED!");

    /* Transition icon + bar to red error state */
    void showError(const char *msg = "OTA FAILED");

private:
    JD9850 &_tft;
    uint32_t _received;
    uint32_t _total;
    int8_t   _lastPct;
    uint16_t _lastKb;
    uint16_t _animPhase;
    uint32_t _lastAnimMs;
    bool     _finished;

    void drawArrowIcon(int8_t yOffset, uint16_t color);
    void drawCheckIcon(uint16_t color);
    void drawErrorIcon(uint16_t color);
    void drawProgressBar(uint8_t pct, uint16_t phase, uint16_t barColor, bool shimmer);
    void drawPercentText(uint8_t pct);
    void drawBytesText(uint32_t received, uint32_t total);
    void drawCenteredText(int16_t y, const char *text, uint8_t size, uint16_t fg, uint16_t bg);
};

#endif /* OTA_PROGRESS_UI_H */
