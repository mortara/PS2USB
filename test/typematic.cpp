#include "../lib/esp32-ps2dev/src/Typematic.hpp"
using namespace esp32_ps2dev;
static_assert(typematic_delay_us(DEFAULT_TYPEMATIC) == 500000, "Default delay 500 ms");
static_assert(typematic_period_us(DEFAULT_TYPEMATIC) == 91666, "Default rate 10.9/s");
static_assert(typematic_delay_us(0x00) == 250000 && typematic_period_us(0x00) == 33333, "Fastest: 250 ms, 30/s");
static_assert(typematic_delay_us(0x7F) == 1000000 && typematic_period_us(0x7F) == 500000, "Slowest: 1 s, 2/s");
