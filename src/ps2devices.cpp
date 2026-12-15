#include "ps2devices.h"

static const uint16_t DEFAULT_MOUSE_CLK_HALF_MICROS = 50;
static const uint16_t DEFAULT_MOUSE_BYTE_INTERVAL_MICROS = 500;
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
// rather than by scheduling changes. This core split is kept anyway since
// it's still a reasonable, low-risk way to keep PS2dev's interrupt-disabling
// bit-bang critical sections off EspUsbHost's core, and testing found no
// downside from it once the real cause was fixed.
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
    _keyboard->type(key);
}

// PS2Keyboard::type(const char*) sends a keydown/delay(10)/keyup sequence per
// character, blocking synchronously. TYPE_TEXT is dispatched from Task2code
// (the USB->PS/2 forwarding loop) via the PS2 command queue, so a long string
// (up to sizeof(PS2Cmd::text) = 241 chars) could block all USB mouse/keyboard
// forwarding for several seconds. Run it on its own short-lived task instead.
struct PS2TypeTaskArgs {
    char text[241];
};

void PS2DevicesClass::TypeTaskFn(void *pvParameters)
{
    auto *args = static_cast<PS2TypeTaskArgs *>(pvParameters);
    if (PS2Devices._keyboard) {
        PS2Devices._keyboard->type(args->text);
    }
    delete args;
    vTaskDelete(NULL);
}

void PS2DevicesClass::Type(const char *text)
{
    if (!_keyboard) return;
    auto *args = new PS2TypeTaskArgs{};
    strncpy(args->text, text, sizeof(args->text) - 1);
    args->text[sizeof(args->text) - 1] = '\0';
    if (xTaskCreate(TypeTaskFn, "ps2type", 4096, args, 1, nullptr) != pdPASS) {
        delete args;
    }
}

void PS2DevicesClass::Type(char ch)
{
    _keyboard->type(String(ch).c_str());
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

// Click/double-click used to run press/delay/release with blocking delay()
// calls directly on the caller's task. Both are reached from Task2code (the
// USB->PS/2 forwarding loop) via the PS2 command queue and from the web UI,
// so blocking there for up to ~260ms (double-click) stalled all USB mouse/
// keyboard forwarding and the USB connection watchdog for that long. Run the
// press/delay/release sequence on its own short-lived task instead so the
// caller returns immediately.
struct PS2ClickTaskArgs {
    esp32_ps2dev::PS2Mouse::Button button;
    bool doubleClick;
};

static void ps2ClickTaskFn(void *pvParameters)
{
    auto *args = static_cast<PS2ClickTaskArgs *>(pvParameters);
    esp32_ps2dev::PS2Mouse::Button button = args->button;
    bool doubleClick = args->doubleClick;
    delete args;

    PS2Devices.PressMouseButton(button);
    delay(MOUSE_CLICK_PRESS_MILLIS);
    PS2Devices.ReleaseMouseButton(button);

    if (doubleClick) {
        delay(MOUSE_DOUBLE_CLICK_GAP_MILLIS);
        PS2Devices.PressMouseButton(button);
        delay(MOUSE_CLICK_PRESS_MILLIS);
        PS2Devices.ReleaseMouseButton(button);
    }

    vTaskDelete(NULL);
}

static void startPS2ClickTask(esp32_ps2dev::PS2Mouse::Button button, bool doubleClick)
{
    auto *args = new PS2ClickTaskArgs{button, doubleClick};
    if (xTaskCreate(ps2ClickTaskFn, "ps2click", 2048, args, 1, nullptr) != pdPASS) {
        delete args;
    }
}

void PS2DevicesClass::ClickMouseButton(esp32_ps2dev::PS2Mouse::Button button)
{
    if (!_mouse) return;
    startPS2ClickTask(button, false);
}

void PS2DevicesClass::DoubleClickMouseButton(esp32_ps2dev::PS2Mouse::Button button)
{
    if (!_mouse) return;
    startPS2ClickTask(button, true);
}

PS2DevicesClass PS2Devices;
