#include "../lib/esp32-ps2dev/src/MouseScaling.hpp"

using esp32_ps2dev::scale_mouse_2_1;

constexpr bool scaling_matches_table_and_signs() {
  constexpr int expected[] = {0, 1, 1, 3, 6, 9, 12, 14};
  for (int i = 0; i < 8; ++i) {
    if (scale_mouse_2_1(i) != expected[i] ||
        scale_mouse_2_1(-i) != -expected[i]) return false;
  }
  for (int i = 6; i <= 32767; ++i) {
    if (scale_mouse_2_1(i) != 2 * i ||
        scale_mouse_2_1(-i) != -2 * i) return false;
  }
  return scale_mouse_2_1(-32768) == -65536;
}

static_assert(scaling_matches_table_and_signs(), "PS/2 scaling must preserve sign symmetry without overflow");
// Equal-magnitude diagonal axes must stay equal in every quadrant.
static_assert(scale_mouse_2_1(10) == -scale_mouse_2_1(-10), "Diagonal distortion");
