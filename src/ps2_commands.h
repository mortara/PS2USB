#pragma once
#include <Arduino.h>
#include "ps2devices.h"

// PS/2 input from the web page and MQTT. The functions below only queue a
// command and return; if the queue is full, the command is dropped and logged.
// One task runs the commands strictly one after the other. USB input does not
// pass through here, so a command that takes long does not delay it.

enum class KeyAction : uint8_t { DOWN, UP, TAP };
enum class MouseButtonAction : uint8_t { PRESS, RELEASE, CLICK, DOUBLE_CLICK };

// Longest text per command in bytes (UTF-8); the rest is cut off.
constexpr size_t PS2_MAX_TEXT_BYTES = 240;

void ps2SendKey(KeyAction action, esp32_ps2dev::scancodes::Key key);
void ps2TypeText(const String &text);
void ps2MoveMouse(int16_t x, int16_t y, int8_t wheel);
void ps2SendMouseButton(MouseButtonAction action, esp32_ps2dev::PS2Mouse::Button button);
void ps2SetMouseTiming(uint16_t clockHalfMicros, uint16_t byteIntervalMicros);

// Call before anything can queue a command.
void initPs2Commands();
// Runs the queued commands; never returns.
void runPs2Commands();
