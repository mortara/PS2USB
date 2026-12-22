#pragma once
#include <Arduino.h>
#include "mousecurve.h"
#include "setting_range.h"

// Mouse settings, changeable in the web interface and stored in flash.
class MouseSettingsClass {
public:
    uint16_t GetSpeedPercent() const { return speedPercent; }
    void SetSpeedPercent(int percent) { speedPercent = MOUSE_SPEED_PERCENT.clamp(percent); }

    MouseCurve GetCurve();
    void SetCurve(const MouseCurve &newCurve);

    // PS/2 timing. Only stored here; ps2SetMouseTiming() applies it.
    volatile uint16_t clockHalfMicros = MOUSE_CLOCK_HALF_MICROS.fallback;
    volatile uint16_t byteIntervalMicros = MOUSE_BYTE_INTERVAL_MICROS.fallback;

    void Load();
    bool Save();

private:
    void log(const char *event);

    volatile uint16_t speedPercent = MOUSE_SPEED_PERCENT.fallback;
    portMUX_TYPE curveMutex = portMUX_INITIALIZER_UNLOCKED;
    MouseCurve curve;
};

extern MouseSettingsClass MouseSettings;
