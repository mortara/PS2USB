#pragma once
#include <math.h>
#include <stdint.h>

struct MouseCurve {
    static constexpr int POINTS = 5;
    static constexpr float MIN_GAIN = 0.25f, MAX_GAIN = 3.0f;
    static constexpr bool isValidGain(float gain) { return gain >= MIN_GAIN && gain <= MAX_GAIN; }  // false for NaN

    bool enabled = false;
    float gain[POINTS] = {1, 1, 1, 1, 1};
    static constexpr float speed[POINTS] = {0, 100, 300, 1000, 3000};
    constexpr float factor(float velocity) const {
        if (!enabled) return 1;
        for (int i = 1; i < POINTS; ++i) {
            if (velocity <= speed[i]) {
                float t = (velocity - speed[i-1]) / (speed[i] - speed[i-1]);
                return gain[i-1] + t * (gain[i] - gain[i-1]);
            }
        }
        return gain[POINTS - 1];
    }
};

// Owned by the USB callback. Wheel reports do not contribute to speed.
struct MouseCurveMotion {
    uint32_t lastUs = 0;
    float velocity = 0, carryX = 0, carryY = 0;
    void transform(int16_t x, int16_t y, uint32_t now, float base,
                   const MouseCurve &curve, int32_t &outX, int32_t &outY) {
        uint32_t elapsed = lastUs ? now - lastUs : 10000;
        lastUs = now;
        if (elapsed > 100000) { velocity = 0; elapsed = 10000; }
        if (elapsed < 1000) elapsed = 1000;
        float speed = sqrtf(float(x)*x + float(y)*y) * 1000000.0f / elapsed;
        float alpha = float(elapsed) / (20000.0f + elapsed);
        velocity += alpha * (speed - velocity);
        float factor = base * curve.factor(velocity);
        float sx = x * factor + carryX, sy = y * factor + carryY;
        outX = int32_t(sx); outY = int32_t(sy);
        carryX = sx - outX; carryY = sy - outY;
    }
};
