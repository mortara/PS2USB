#pragma once
#include "Arduino.h"
#include "pmCommonLib.hpp"
#include "ps2devices.h"
#include "usbhost.h"
#include "async_log.h"
#include "freertos/queue.h"

// PS/2 command queue — used to marshal PS/2 calls from Core 0 (web/MQTT)
// to Core 1 (where the PS/2 library tasks run).
enum class PS2CmdType : uint8_t {
    MOUSE_MOVE,
    MOUSE_PRESS,
    MOUSE_RELEASE,
    MOUSE_CLICK,
    MOUSE_DOUBLE_CLICK,
    SET_MOUSE_TIMING,
    KEY_DOWN,
    KEY_UP,
    KEY_TAP,
    TYPE_TEXT,
};

struct PS2Cmd {
    PS2CmdType type;
    union {
        struct { int16_t x; int16_t y; int8_t wheel; } move;
        struct { esp32_ps2dev::PS2Mouse::Button button; } mouseBtn;
        struct { uint16_t clockHalfMicros; uint16_t byteIntervalMicros; } mouseTiming;
        struct { esp32_ps2dev::scancodes::Key key; } key;
        char text[241];
    };
};

// Commands run strictly one after the other. Typing a long text takes several
// seconds, so the queue has to hold what arrives in the meantime.
static const UBaseType_t PS2_CMD_QUEUE_LENGTH = 32;
extern QueueHandle_t ps2CmdQueue;
extern volatile uint32_t ps2QueueDroppedCount;

// Enqueue a PS/2 command from any core. Non-blocking; drops if the queue is
// full (e.g. while it's backed up) rather than blocking the caller. A drop
// used to be silent, which could look like a "stuck" key or a mouse that
// drifts out of sync with no indication why — log it (rate-limited so a
// sustained backlog doesn't flood the log) and count it.
inline void ps2Enqueue(const PS2Cmd& cmd) {
    if (xQueueSend(ps2CmdQueue, &cmd, 0) != pdTRUE) {
        ps2QueueDroppedCount = ps2QueueDroppedCount + 1;
        static unsigned long lastDropLogMillis = 0;
        unsigned long now = millis();
        if (now - lastDropLogMillis > 500) {
            lastDropLogMillis = now;
            logAsync("[PS2] Command queue full, dropping command (total dropped: " + String(ps2QueueDroppedCount) + ")");
        }
    }
}


// Lindy Kabel
// 1: Data -> gelb
// 2: Unused ->Orange
// 3: GND -> grün
// 4: VCC -> rot
// 5: Clock -> schwarz
// 6: Unused ->braun
#define MOUSE_CLK 17
#define MOUSE_DATA 16

#define KEYBOARD_CLK 5
#define KEYBOARD_DATA 4

#define ON LOW
#define OFF HIGH

bool setup_done = false;
bool mqtt_setup = false;
bool disable_secondary_features = false;

const int SWITCH_PINS[] = { 38, 39, 40, 41 };

TaskHandle_t Task1;
TaskHandle_t Task2;

void DisplayLoopTime();
void Task1code( void * parameter);
void Task2code( void * parameter);
void secondary_loop();
