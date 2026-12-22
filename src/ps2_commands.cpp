#include "ps2_commands.h"
#include "async_log.h"

namespace {

// Typing a long text takes several seconds, so the queue has to hold what
// arrives in the meantime.
const UBaseType_t QUEUE_LENGTH = 32;
const unsigned long DROP_LOG_INTERVAL_MS = 500;

enum class CommandType : uint8_t { KEY, TEXT, MOUSE_MOVE, MOUSE_BUTTON, MOUSE_TIMING };

struct Command {
    CommandType type;
    union {
        struct { KeyAction action; esp32_ps2dev::scancodes::Key key; } key;
        char text[PS2_MAX_TEXT_BYTES + 1];
        struct { int16_t x; int16_t y; int8_t wheel; } move;
        struct { MouseButtonAction action; esp32_ps2dev::PS2Mouse::Button button; } button;
        struct { uint16_t clockHalfMicros; uint16_t byteIntervalMicros; } timing;
    };
};

QueueHandle_t queue = nullptr;

void enqueue(const Command &command) {
    if (xQueueSend(queue, &command, 0) == pdTRUE) return;
    // A silent drop would look like a stuck key or a drifting mouse. Not every
    // one is logged, so that a long backlog does not flood the log.
    static volatile uint32_t dropped = 0;
    static unsigned long lastLogTime = 0;
    dropped = dropped + 1;
    const unsigned long now = millis();
    if (now - lastLogTime > DROP_LOG_INTERVAL_MS) {
        lastLogTime = now;
        logAsync("[PS2] Command queue full, dropping command (total dropped: " + String(dropped) + ")");
    }
}

void run(const Command &command) {
    switch (command.type) {
        case CommandType::KEY:
            switch (command.key.action) {
                case KeyAction::DOWN: PS2Devices.KeyDown(command.key.key); break;
                case KeyAction::UP:   PS2Devices.KeyUp(command.key.key); break;
                case KeyAction::TAP:  PS2Devices.Type(command.key.key); break;
            }
            break;
        case CommandType::TEXT:
            PS2Devices.Type(command.text);
            break;
        case CommandType::MOUSE_MOVE:
            PS2Devices.MoveMouse(command.move.x, command.move.y, command.move.wheel);
            break;
        case CommandType::MOUSE_BUTTON:
            switch (command.button.action) {
                case MouseButtonAction::PRESS:        PS2Devices.PressMouseButton(command.button.button); break;
                case MouseButtonAction::RELEASE:      PS2Devices.ReleaseMouseButton(command.button.button); break;
                case MouseButtonAction::CLICK:        PS2Devices.ClickMouseButton(command.button.button); break;
                case MouseButtonAction::DOUBLE_CLICK: PS2Devices.DoubleClickMouseButton(command.button.button); break;
            }
            break;
        case CommandType::MOUSE_TIMING:
            PS2Devices.SetMouseTiming(command.timing.clockHalfMicros, command.timing.byteIntervalMicros);
            break;
    }
}

}  // namespace

void ps2SendKey(KeyAction action, esp32_ps2dev::scancodes::Key key) {
    Command command;
    command.type = CommandType::KEY;
    command.key = {action, key};
    enqueue(command);
}

void ps2TypeText(const String &text) {
    Command command;
    command.type = CommandType::TEXT;
    strlcpy(command.text, text.c_str(), sizeof(command.text));
    enqueue(command);
}

void ps2MoveMouse(int16_t x, int16_t y, int8_t wheel) {
    Command command;
    command.type = CommandType::MOUSE_MOVE;
    command.move = {x, y, wheel};
    enqueue(command);
}

void ps2SendMouseButton(MouseButtonAction action, esp32_ps2dev::PS2Mouse::Button button) {
    Command command;
    command.type = CommandType::MOUSE_BUTTON;
    command.button = {action, button};
    enqueue(command);
}

void ps2SetMouseTiming(uint16_t clockHalfMicros, uint16_t byteIntervalMicros) {
    Command command;
    command.type = CommandType::MOUSE_TIMING;
    command.timing = {clockHalfMicros, byteIntervalMicros};
    enqueue(command);
}

void initPs2Commands() {
    queue = xQueueCreate(QUEUE_LENGTH, sizeof(Command));
}

void runPs2Commands() {
    Command command;
    for (;;) {
        if (xQueueReceive(queue, &command, portMAX_DELAY) == pdTRUE) run(command);
    }
}
