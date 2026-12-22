#pragma once

constexpr char asciiLower(char c) { return c >= 'A' && c <= 'Z' ? char(c + ('a' - 'A')) : c; }

// True if a browser's Origin header ("http://host[:port]") names the same
// host[:port] as the Host header. "null" (sandboxed pages) never matches.
constexpr bool originMatchesHost(const char *origin, const char *host) {
    while (*origin && !(origin[0] == ':' && origin[1] == '/' && origin[2] == '/')) ++origin;
    if (!*origin || !*host) return false;
    origin += 3;
    while (*origin && asciiLower(*origin) == asciiLower(*host)) { ++origin; ++host; }
    return !*origin && !*host;
}
