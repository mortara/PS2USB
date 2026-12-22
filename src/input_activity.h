#pragma once
#include <Arduino.h>
#include "hid_mouse.h"

// Last input and totals, shown on the web page. Written by the USB callbacks and
// the web handlers without a lock: a value may be briefly out of date there,
// which does not matter for a display.
class InputActivityClass {
public:
    struct Key {
        volatile unsigned long time = 0;  // 0 = nothing yet, here and below
        volatile uint8_t keycode = 0;
        volatile uint32_t totalPresses = 0;
    } key;

    struct MouseMove {
        volatile unsigned long time = 0;
        volatile int16_t x = 0;
        volatile int16_t y = 0;
        volatile int16_t wheel = 0;
        volatile int16_t ps2X = 0;
        volatile int16_t ps2Y = 0;
        volatile int32_t totalX = 0;
        volatile int32_t totalY = 0;
        volatile int32_t totalPs2X = 0;
        volatile int32_t totalPs2Y = 0;
        volatile int32_t totalWheel = 0;
        volatile uint32_t totalMoves = 0;
    } mouseMove;

    struct MouseButton {
        volatile unsigned long time = 0;
        char description[32] = {};
        volatile unsigned long lastClickTime = 0;
        volatile unsigned long lastClickIntervalMs = 0;
        volatile unsigned long lastDoubleClickTime = 0;
        volatile uint32_t totalClicks = 0;
        volatile uint32_t totalDoubleClicks = 0;
        volatile uint8_t lastClickButton = 0xFF;
        char doubleClickDescription[32] = {};
    } mouseButton;

    // Ring buffer of the last raw USB mouse reports.
    static const uint8_t RAW_LOG_SIZE = 10;
    static const uint8_t RAW_MAX_BYTES = 8;
    struct RawMouseReport {
        unsigned long time = 0;
        uint8_t length = 0;
        uint8_t data[RAW_MAX_BYTES] = {};
        MouseReport fromLibrary;     // as decoded by EspUsbHost
        uint8_t decodedButtons = 0;  // as decoded by us
    };
    RawMouseReport rawLog[RAW_LOG_SIZE];
    volatile uint8_t rawHead = 0;  // next write index

    void RecordKey(uint8_t keycode);
    void RecordMouseMove(int16_t x, int16_t y, int8_t wheel, int16_t ps2X, int16_t ps2Y);
    // Button numbers are indexes into MOUSE_BUTTONS.
    void RecordButtonEvent(uint8_t button, const char *action);
    void RecordClick(uint8_t button);  // also detects double clicks
    void RecordDoubleClick(uint8_t button, unsigned long intervalMs);
    void RecordRawReport(const uint8_t *data, size_t length, const MouseReport &fromLibrary, uint8_t decodedButtons);
    // Clears everything except the raw reports.
    void Reset();
};

extern InputActivityClass InputActivity;
