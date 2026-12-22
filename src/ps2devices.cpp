#include "ps2devices.h"
#include "pmCommonLib.hpp"
#include "async_log.h"

static const uint16_t DEFAULT_MOUSE_CLK_HALF_MICROS = 50;
static const uint16_t DEFAULT_MOUSE_BYTE_INTERVAL_MICROS = 500;
static const char *KEYBOARD_SETTINGS_CONFIG_FILE = "/keyboard_settings.txt";
static const uint16_t MOUSE_CLICK_PRESS_MILLIS = 70;
static const uint16_t MOUSE_DOUBLE_CLICK_GAP_MILLIS = 120;

PS2DevicesClass::~PS2DevicesClass()
{
    if (_mouse != nullptr) {
        delete _mouse;
        _mouse = nullptr;
    }
    if (_keyboard != nullptr) {
        delete _keyboard;
        _keyboard = nullptr;
    }
}

// PS2dev's tasks default to the same core as EspUsbHost's task (1 / APP_CPU).
// We spent a long time chasing a severe, erratic typing lag by tuning the
// priority balance between them (see git history) — that turned out to be a
// red herring: the actual cause was pmLogging.LogLn() synchronously writing
// to flash on every keystroke log call, blocking the USB report-processing
// callback itself. Fixed by removing that per-keystroke logging (usbhost.cpp)
// rather than by scheduling changes. The tasks stay on core 0; they mostly
// sleep, because a timer interrupt clocks the bytes out (PS2dev::write()). That
// interrupt runs on the core that calls InitKeyboard()/InitMouse(): core 1,
// away from the WiFi interrupts. Only bytes *from* the host, i.e. commands, are
// still read with interrupts disabled (about 1 ms each, on core 0).
static const BaseType_t PS2DEV_TASK_CORE = 0;
static const UBaseType_t PS2DEV_TASK_PRIORITY = 10;

// The PS/2 library sets up its own pins (open-drain, released). Switching
// them to push-pull OUTPUT here first pulled CLK and DATA low for a moment at
// boot, which the host can read as the start of a byte.
void PS2DevicesClass::InitKeyboard(int clock, int data)
{
    _keyboard = new esp32_ps2dev::PS2Keyboard(clock, data);
    _keyboard->config(PS2DEV_TASK_PRIORITY, PS2DEV_TASK_CORE);
    _keyboard->begin();
}


void PS2DevicesClass::InitMouse(int clock, int data)
{
    _mouse = new esp32_ps2dev::PS2Mouse(clock, data);
    _mouse->config(PS2DEV_TASK_PRIORITY, PS2DEV_TASK_CORE);
    _mouse->set_clk_half_period_micros(DEFAULT_MOUSE_CLK_HALF_MICROS);
    _mouse->set_byte_interval_micros(DEFAULT_MOUSE_BYTE_INTERVAL_MICROS);
    _mouse->begin();
}

void PS2DevicesClass::KeyDown(esp32_ps2dev::scancodes::Key key)
{
    _keyboard->keydown(key);
}

void PS2DevicesClass::KeyUp(esp32_ps2dev::scancodes::Key key)
{
    _keyboard->keyup(key);
}

void PS2DevicesClass::Type(esp32_ps2dev::scancodes::Key key)
{
    if (!_keyboard) return;
    _keyboard->type(key);
}

void PS2DevicesClass::Type(const char *text)
{
    if (!_keyboard) return;
    size_t skipped = _keyboard->type(text, _textLayout);
    if (skipped > 0) {
        logAsync("[PS2] " + String(skipped) + " character(s) not typed: no key for them in the selected layout");
    }
}

esp32_ps2dev::TextLayout PS2DevicesClass::GetTextLayout()
{
    return _textLayout;
}

void PS2DevicesClass::SetTextLayout(esp32_ps2dev::TextLayout layout)
{
    _textLayout = layout;
}

void PS2DevicesClass::LoadKeyboardSettings()
{
    JsonDocument doc = pmCommonLib.ConfigHandler.LoadConfigFile(KEYBOARD_SETTINGS_CONFIG_FILE);
    const String layout = doc["textLayout"] | "us";
    SetTextLayout(layout == "de" ? esp32_ps2dev::TextLayout::DE : esp32_ps2dev::TextLayout::US);
}

bool PS2DevicesClass::SaveKeyboardSettings()
{
    JsonDocument data;
    data["textLayout"] = _textLayout == esp32_ps2dev::TextLayout::DE ? "de" : "us";
    return pmCommonLib.ConfigHandler.SaveConfigFile(KEYBOARD_SETTINGS_CONFIG_FILE, data);
}

uint8_t PS2DevicesClass::GetMouseSampleRate()
{
    return _mouse ? _mouse->get_sample_rate() : 0;
}

esp32_ps2dev::PS2TimingStats PS2DevicesClass::GetMouseTimingStats()
{
    return _mouse ? _mouse->get_timing_stats() : esp32_ps2dev::PS2TimingStats{};
}

esp32_ps2dev::PS2TimingStats PS2DevicesClass::GetKeyboardTimingStats()
{
    return _keyboard ? _keyboard->get_timing_stats() : esp32_ps2dev::PS2TimingStats{};
}

uint16_t PS2DevicesClass::GetMouseReportIntervalMs()
{
    uint8_t sampleRate = GetMouseSampleRate();
    return sampleRate ? (1000 / sampleRate) : 0;
}

uint8_t PS2DevicesClass::GetMouseResolutionCode()
{
    return _mouse ? _mouse->get_resolution_code() : 0;
}

uint8_t PS2DevicesClass::GetMouseScaleCode()
{
    return _mouse ? _mouse->get_scale_code() : 0;
}

uint8_t PS2DevicesClass::GetMouseModeCode()
{
    return _mouse ? _mouse->get_mode_code() : 0;
}

bool PS2DevicesClass::IsMouseDataReportingEnabled()
{
    return _mouse ? _mouse->data_reporting_enabled() : false;
}

uint8_t PS2DevicesClass::GetMouseDeviceId()
{
    return !_mouse ? 0 : (_mouse->has_4th_and_5th_buttons() ? 4 : (_mouse->has_wheel() ? 3 : 0));
}

uint16_t PS2DevicesClass::GetMouseClockHalfPeriodMicros()
{
    return _mouse ? _mouse->get_clk_half_period_micros() : DEFAULT_MOUSE_CLK_HALF_MICROS;
}

uint16_t PS2DevicesClass::GetMouseByteIntervalMicros()
{
    return _mouse ? _mouse->get_byte_interval_micros() : DEFAULT_MOUSE_BYTE_INTERVAL_MICROS;
}

uint16_t PS2DevicesClass::GetMouseClickPressMillis()
{
    return MOUSE_CLICK_PRESS_MILLIS;
}

uint16_t PS2DevicesClass::GetMouseDoubleClickGapMillis()
{
    return MOUSE_DOUBLE_CLICK_GAP_MILLIS;
}

void PS2DevicesClass::SetMouseTiming(uint16_t clockHalfMicros, uint16_t byteIntervalMicros)
{
    if (!_mouse) return;
    _mouse->set_clk_half_period_micros(clockHalfMicros);
    _mouse->set_byte_interval_micros(byteIntervalMicros);
    _mouse->reset_counter();
}

void PS2DevicesClass::MoveMouse(int16_t x, int16_t y, int8_t wheel)
{
    _mouse->move(x, y, wheel);
}

void PS2DevicesClass::PressMouseButton(esp32_ps2dev::PS2Mouse::Button button)
{
    _mouse->press(button);
}

void PS2DevicesClass::ReleaseMouseButton(esp32_ps2dev::PS2Mouse::Button button)
{
    _mouse->release(button);
}

void PS2DevicesClass::ClickMouseButton(esp32_ps2dev::PS2Mouse::Button button)
{
    if (!_mouse) return;
    PressMouseButton(button);
    delay(MOUSE_CLICK_PRESS_MILLIS);
    ReleaseMouseButton(button);
}

void PS2DevicesClass::DoubleClickMouseButton(esp32_ps2dev::PS2Mouse::Button button)
{
    if (!_mouse) return;
    ClickMouseButton(button);
    delay(MOUSE_DOUBLE_CLICK_GAP_MILLIS);
    ClickMouseButton(button);
}

PS2DevicesClass PS2Devices;
