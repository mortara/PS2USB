#include "input_activity.h"
#include "mouse_buttons.h"

static const unsigned long DOUBLE_CLICK_WINDOW_MS = 800;

InputActivityClass InputActivity;

void InputActivityClass::RecordKey(uint8_t keycode) {
    key.time = millis();
    key.keycode = keycode;
    key.totalPresses = key.totalPresses + 1;
}

void InputActivityClass::RecordMouseMove(int16_t x, int16_t y, int8_t wheel, int16_t ps2X, int16_t ps2Y) {
    mouseMove.time = millis();
    mouseMove.x = x;
    mouseMove.y = y;
    mouseMove.wheel = wheel;
    mouseMove.ps2X = ps2X;
    mouseMove.ps2Y = ps2Y;
    mouseMove.totalX = mouseMove.totalX + x;
    mouseMove.totalY = mouseMove.totalY + y;
    mouseMove.totalPs2X = mouseMove.totalPs2X + ps2X;
    mouseMove.totalPs2Y = mouseMove.totalPs2Y + ps2Y;
    mouseMove.totalWheel = mouseMove.totalWheel + wheel;
    mouseMove.totalMoves = mouseMove.totalMoves + 1;
}

void InputActivityClass::RecordButtonEvent(uint8_t button, const char *action) {
    snprintf(mouseButton.description, sizeof(mouseButton.description), "%s %s", MOUSE_BUTTONS[button].name, action);
    mouseButton.time = millis();
}

void InputActivityClass::RecordClick(uint8_t button) {
    const unsigned long now = millis();
    const bool sameButton = mouseButton.lastClickTime != 0 && mouseButton.lastClickButton == button;
    const unsigned long interval = sameButton ? now - mouseButton.lastClickTime : 0;

    mouseButton.totalClicks = mouseButton.totalClicks + 1;
    mouseButton.lastClickTime = now;
    mouseButton.lastClickButton = button;
    mouseButton.lastClickIntervalMs = interval;
    if (sameButton && interval <= DOUBLE_CLICK_WINDOW_MS) RecordDoubleClick(button, interval);
}

void InputActivityClass::RecordDoubleClick(uint8_t button, unsigned long intervalMs) {
    const unsigned long now = millis();
    mouseButton.lastDoubleClickTime = now;
    mouseButton.lastClickTime = now;
    mouseButton.lastClickButton = button;
    mouseButton.lastClickIntervalMs = intervalMs;
    mouseButton.totalDoubleClicks = mouseButton.totalDoubleClicks + 1;
    snprintf(mouseButton.doubleClickDescription, sizeof(mouseButton.doubleClickDescription), "%s double-click",
             MOUSE_BUTTONS[button].name);
}

void InputActivityClass::RecordRawReport(const uint8_t *data, size_t length, const MouseReport &fromLibrary,
                                         uint8_t decodedButtons) {
    const uint8_t index = rawHead;
    RawMouseReport &entry = rawLog[index];
    entry.time = millis();
    entry.length = (uint8_t)min(length, (size_t)RAW_MAX_BYTES);
    if (data) memcpy(entry.data, data, entry.length);
    entry.fromLibrary = fromLibrary;
    entry.decodedButtons = decodedButtons;
    rawHead = (index + 1) % RAW_LOG_SIZE;
}

void InputActivityClass::Reset() {
    key = Key();
    mouseMove = MouseMove();
    mouseButton = MouseButton();
}
