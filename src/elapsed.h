#pragma once
#include <stdint.h>

// True while less than 'span' ms have passed between 'since' and 'now'.
// The unsigned difference stays correct when millis() wraps after 49.7 days;
// comparing against an absolute deadline ("now < deadline") does not.
constexpr bool withinMillis(uint32_t now, uint32_t since, uint32_t span) {
    return uint32_t(now - since) < span;
}
