#include "mouse_settings.h"
#include "async_log.h"
#include "pmCommonLib.hpp"

static const char *CONFIG_FILE = "/mouse_settings.txt";

MouseSettingsClass MouseSettings;

MouseCurve MouseSettingsClass::GetCurve() {
    taskENTER_CRITICAL(&curveMutex);
    MouseCurve result = curve;
    taskEXIT_CRITICAL(&curveMutex);
    return result;
}

void MouseSettingsClass::SetCurve(const MouseCurve &newCurve) {
    taskENTER_CRITICAL(&curveMutex);
    curve = newCurve;
    taskEXIT_CRITICAL(&curveMutex);
}

void MouseSettingsClass::Load() {
    JsonDocument doc = pmCommonLib.ConfigHandler.LoadConfigFile(CONFIG_FILE);

    MouseCurve loadedCurve;
    loadedCurve.enabled = doc["curveEnabled"] | false;
    for (int i = 0; i < MouseCurve::POINTS; ++i) {
        const float gain = doc["curveGain"][i] | 1.0f;
        loadedCurve.gain[i] = MouseCurve::isValidGain(gain) ? gain : 1.0f;
    }
    SetCurve(loadedCurve);

    SetSpeedPercent(doc["speedPercent"] | int(MOUSE_SPEED_PERCENT.fallback));
    // Timing outside the limits is not clamped: the default is known to work.
    const int clockHalf = doc["clockHalfMicros"] | int(MOUSE_CLOCK_HALF_MICROS.fallback);
    const int byteInterval = doc["byteIntervalMicros"] | int(MOUSE_BYTE_INTERVAL_MICROS.fallback);
    clockHalfMicros = MOUSE_CLOCK_HALF_MICROS.contains(clockHalf) ? clockHalf : MOUSE_CLOCK_HALF_MICROS.fallback;
    byteIntervalMicros =
        MOUSE_BYTE_INTERVAL_MICROS.contains(byteInterval) ? byteInterval : MOUSE_BYTE_INTERVAL_MICROS.fallback;
    log("loaded");
}

bool MouseSettingsClass::Save() {
    JsonDocument doc;
    const MouseCurve current = GetCurve();
    doc["curveEnabled"] = current.enabled;
    for (int i = 0; i < MouseCurve::POINTS; ++i) doc["curveGain"][i] = current.gain[i];
    doc["speedPercent"] = GetSpeedPercent();
    doc["clockHalfMicros"] = (uint16_t)clockHalfMicros;
    doc["byteIntervalMicros"] = (uint16_t)byteIntervalMicros;

    const bool saved = pmCommonLib.ConfigHandler.SaveConfigFile(CONFIG_FILE, doc);
    log(saved ? "saved" : "NOT saved");
    return saved;
}

void MouseSettingsClass::log(const char *event) {
    logAsync("[MOUSE] Settings " + String(event) + ": speed=" + String(speedPercent) +
             "% clockHalf=" + String(clockHalfMicros) + "us byteInterval=" + String(byteIntervalMicros) + "us");
}
