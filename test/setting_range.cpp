#include "../src/setting_range.h"
constexpr bool sane(SettingRange r) { return r.min < r.max && r.contains(r.fallback); }
static_assert(sane(MOUSE_SPEED_PERCENT) && sane(MOUSE_CLOCK_HALF_MICROS) && sane(MOUSE_BYTE_INTERVAL_MICROS) &&
              sane(WEB_MOVE) && sane(WEB_WHEEL), "Defaults are within their limits");
static_assert(WEB_MOVE.clamp(100000) == 500 && WEB_MOVE.clamp(-100000) == -500 && WEB_MOVE.clamp(7) == 7, "Clamping");
static_assert(!MOUSE_SPEED_PERCENT.contains(24) && MOUSE_SPEED_PERCENT.contains(25), "Lower limit is included");
