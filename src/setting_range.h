#pragma once
#include <stdint.h>

// Limits and default of one setting. The web page gets them from /api/status.
struct SettingRange {
    int16_t min;
    int16_t max;
    int16_t fallback;

    constexpr bool contains(int value) const { return value >= min && value <= max; }
    constexpr int16_t clamp(int value) const { return value < min ? min : (value > max ? max : int16_t(value)); }
};

constexpr SettingRange MOUSE_SPEED_PERCENT{25, 200, 75};
constexpr SettingRange MOUSE_CLOCK_HALF_MICROS{30, 80, 50};
constexpr SettingRange MOUSE_BYTE_INTERVAL_MICROS{50, 2000, 500};

// Movement sent from the web page in one step.
constexpr SettingRange WEB_MOVE{-500, 500, 0};
constexpr SettingRange WEB_WHEEL{-20, 20, 0};
