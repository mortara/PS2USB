#pragma once
#include <stdint.h>

namespace esp32_ps2dev {
constexpr uint8_t mouse_device_id(uint8_t current, uint8_t a, uint8_t b, uint8_t c) {
  if (current == 4) return 4;
  if (current == 3 && a == 200 && b == 200 && c == 80) return 4;
  if (a == 200 && b == 100 && c == 80) return 3;
  return current;
}
}
