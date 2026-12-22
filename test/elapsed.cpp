#include "../src/elapsed.h"
static_assert(withinMillis(1000, 1000, 3000), "Starts immediately");
static_assert(withinMillis(3999, 1000, 3000) && !withinMillis(4000, 1000, 3000), "Ends after span");
static_assert(withinMillis(500, 0xFFFFFF00u, 3000), "Keeps running across the wrap");
static_assert(!withinMillis(5000, 0xFFFFFF00u, 3000), "Ends after the wrap");
static_assert(!withinMillis(10, 864000000u, 3000), "Connected on day 10: no new pause after the wrap");
