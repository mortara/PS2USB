#pragma once

#include <stdint.h>

namespace esp32_ps2dev {

// Power-on default of a PS/2 keyboard: 500 ms delay, 10.9 characters/s.
constexpr uint8_t DEFAULT_TYPEMATIC = 0x2B;

// Argument byte of "Set Typematic Rate/Delay" (0xF3):
// bits 5-6 = delay before repeating, bits 0-4 = repeat rate.
constexpr uint32_t typematic_delay_us(uint8_t value) {
  return (((value >> 5) & 0x03) + 1) * 250000u;
}

// Period = (8 + bits 0-2) * 2^(bits 3-4) / 240 s.
constexpr uint32_t typematic_period_us(uint8_t value) {
  return ((8u + (value & 0x07)) << ((value >> 3) & 0x03)) * 1000000u / 240u;
}

}  // namespace esp32_ps2dev
