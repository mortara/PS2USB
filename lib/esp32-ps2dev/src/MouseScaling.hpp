#pragma once

#include <stdint.h>

namespace esp32_ps2dev {

// PS/2 2:1 scaling is symmetric around zero. Keep the intermediate wide:
// doubling an accumulated int16_t movement must not wrap before clamping.
constexpr int32_t scale_mouse_2_1(int16_t value) {
  const int32_t magnitude = value < 0 ? -int32_t(value) : int32_t(value);
  const int32_t scaled = magnitude <= 1 ? magnitude :
                         magnitude == 2 ? 1 :
                         magnitude == 3 ? 3 :
                         magnitude == 4 ? 6 :
                         magnitude == 5 ? 9 : magnitude * 2;
  return value < 0 ? -scaled : scaled;
}

}  // namespace esp32_ps2dev
