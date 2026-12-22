#pragma once
#include <PS2Mouse.hpp>

struct MouseButtonInfo {
    esp32_ps2dev::PS2Mouse::Button button;
    const char *name;
};

// The buttons PS/2 can report, in HID order. The host gets buttons 4 and 5 only
// if it negotiated the 5-button IntelliMouse format (device ID 4).
constexpr MouseButtonInfo MOUSE_BUTTONS[] = {
    {esp32_ps2dev::PS2Mouse::Button::LEFT, "Left"},
    {esp32_ps2dev::PS2Mouse::Button::RIGHT, "Right"},
    {esp32_ps2dev::PS2Mouse::Button::MIDDLE, "Middle"},
    {esp32_ps2dev::PS2Mouse::Button::BUTTON_4, "Back"},
    {esp32_ps2dev::PS2Mouse::Button::BUTTON_5, "Forward"},
};
constexpr uint8_t MOUSE_BUTTON_COUNT = sizeof(MOUSE_BUTTONS) / sizeof(MOUSE_BUTTONS[0]);
constexpr uint8_t MOUSE_BUTTON_MASK = (1u << MOUSE_BUTTON_COUNT) - 1;
