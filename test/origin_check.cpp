#include "../src/origin_check.h"
static_assert(originMatchesHost("http://192.168.10.31", "192.168.10.31"), "Own page");
static_assert(originMatchesHost("http://PS2Adapter.local:80", "ps2adapter.local:80"), "Case-insensitive host");
static_assert(!originMatchesHost("https://evil.example", "192.168.10.31"), "Foreign page");
static_assert(!originMatchesHost("http://192.168.10.31.evil.example", "192.168.10.31"), "Host as prefix");
static_assert(!originMatchesHost("http://192.168.10.3", "192.168.10.31"), "Origin as prefix");
static_assert(!originMatchesHost("null", "192.168.10.31") && !originMatchesHost("", ""), "Opaque origin");
