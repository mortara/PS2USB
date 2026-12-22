#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ScanCodeSet2.h"

namespace esp32_ps2dev {

// Keyboard layout that is active on the PS/2 host. A keyboard only sends key
// positions, so typing text needs to know which character the host makes of them.
enum class TextLayout : uint8_t { US = 0, DE = 1 };

// Keys are named by their position on a US keyboard, as in ScanCodeSet2.h.
struct KeyStroke {
  scancodes::Key key = scancodes::K_KEY_COUNT;  // K_KEY_COUNT = cannot be typed
  bool shift = false;
  bool altgr = false;
  bool dead = false;  // accent key: needs a following space to appear by itself
};

struct SymbolStroke {
  uint32_t codepoint;
  KeyStroke stroke;
};

constexpr SymbolStroke SYMBOLS_US[] = {
    {'!', {scancodes::K_1, true}},           {'@', {scancodes::K_2, true}},
    {'#', {scancodes::K_3, true}},           {'$', {scancodes::K_4, true}},
    {'%', {scancodes::K_5, true}},           {'^', {scancodes::K_6, true}},
    {'&', {scancodes::K_7, true}},           {'*', {scancodes::K_8, true}},
    {'(', {scancodes::K_9, true}},           {')', {scancodes::K_0, true}},
    {'-', {scancodes::K_MINUS}},             {'_', {scancodes::K_MINUS, true}},
    {'=', {scancodes::K_EQUALS}},            {'+', {scancodes::K_EQUALS, true}},
    {'[', {scancodes::K_LEFTBRACKET}},       {'{', {scancodes::K_LEFTBRACKET, true}},
    {']', {scancodes::K_RIGHTBRACKET}},      {'}', {scancodes::K_RIGHTBRACKET, true}},
    {'\\', {scancodes::K_BACKSLASH}},        {'|', {scancodes::K_BACKSLASH, true}},
    {';', {scancodes::K_SEMICOLON}},         {':', {scancodes::K_SEMICOLON, true}},
    {'\'', {scancodes::K_QUOTE}},            {'"', {scancodes::K_QUOTE, true}},
    {'`', {scancodes::K_BACKQUOTE}},         {'~', {scancodes::K_BACKQUOTE, true}},
    {',', {scancodes::K_COMMA}},             {'<', {scancodes::K_COMMA, true}},
    {'.', {scancodes::K_PERIOD}},            {'>', {scancodes::K_PERIOD, true}},
    {'/', {scancodes::K_SLASH}},             {'?', {scancodes::K_SLASH, true}},
};

constexpr SymbolStroke SYMBOLS_DE[] = {
    {'!', {scancodes::K_1, true}},           {'"', {scancodes::K_2, true}},
    {0xA7 /* section */, {scancodes::K_3, true}},
    {'$', {scancodes::K_4, true}},           {'%', {scancodes::K_5, true}},
    {'&', {scancodes::K_6, true}},           {'/', {scancodes::K_7, true}},
    {'(', {scancodes::K_8, true}},           {')', {scancodes::K_9, true}},
    {'=', {scancodes::K_0, true}},
    {0xB2 /* superscript 2 */, {scancodes::K_2, false, true}},
    {0xB3 /* superscript 3 */, {scancodes::K_3, false, true}},
    {'{', {scancodes::K_7, false, true}},    {'[', {scancodes::K_8, false, true}},
    {']', {scancodes::K_9, false, true}},    {'}', {scancodes::K_0, false, true}},
    {0xDF /* sharp s */, {scancodes::K_MINUS}},
    {'?', {scancodes::K_MINUS, true}},       {'\\', {scancodes::K_MINUS, false, true}},
    {0xB4 /* acute */, {scancodes::K_EQUALS, false, false, true}},
    {'`', {scancodes::K_EQUALS, true, false, true}},
    {0xFC /* u umlaut */, {scancodes::K_LEFTBRACKET}},
    {0xDC /* U umlaut */, {scancodes::K_LEFTBRACKET, true}},
    {'+', {scancodes::K_RIGHTBRACKET}},      {'*', {scancodes::K_RIGHTBRACKET, true}},
    {'~', {scancodes::K_RIGHTBRACKET, false, true}},
    {'#', {scancodes::K_BACKSLASH}},         {'\'', {scancodes::K_BACKSLASH, true}},
    {0xF6 /* o umlaut */, {scancodes::K_SEMICOLON}},
    {0xD6 /* O umlaut */, {scancodes::K_SEMICOLON, true}},
    {0xE4 /* a umlaut */, {scancodes::K_QUOTE}},
    {0xC4 /* A umlaut */, {scancodes::K_QUOTE, true}},
    {'^', {scancodes::K_BACKQUOTE, false, false, true}},
    {0xB0 /* degree */, {scancodes::K_BACKQUOTE, true}},
    {'<', {scancodes::K_NONUS_BACKSLASH}},   {'>', {scancodes::K_NONUS_BACKSLASH, true}},
    {'|', {scancodes::K_NONUS_BACKSLASH, false, true}},
    {',', {scancodes::K_COMMA}},             {';', {scancodes::K_COMMA, true}},
    {'.', {scancodes::K_PERIOD}},            {':', {scancodes::K_PERIOD, true}},
    {'-', {scancodes::K_SLASH}},             {'_', {scancodes::K_SLASH, true}},
    {'@', {scancodes::K_Q, false, true}},    {0x20AC /* euro */, {scancodes::K_E, false, true}},
    {0xB5 /* micro */, {scancodes::K_M, false, true}},
};

constexpr scancodes::Key LETTER_KEYS[26] = {
    scancodes::K_A, scancodes::K_B, scancodes::K_C, scancodes::K_D, scancodes::K_E, scancodes::K_F, scancodes::K_G,
    scancodes::K_H, scancodes::K_I, scancodes::K_J, scancodes::K_K, scancodes::K_L, scancodes::K_M, scancodes::K_N,
    scancodes::K_O, scancodes::K_P, scancodes::K_Q, scancodes::K_R, scancodes::K_S, scancodes::K_T, scancodes::K_U,
    scancodes::K_V, scancodes::K_W, scancodes::K_X, scancodes::K_Y, scancodes::K_Z};

constexpr scancodes::Key DIGIT_KEYS[10] = {scancodes::K_0, scancodes::K_1, scancodes::K_2, scancodes::K_3,
                                           scancodes::K_4, scancodes::K_5, scancodes::K_6, scancodes::K_7,
                                           scancodes::K_8, scancodes::K_9};

template <size_t N>
constexpr KeyStroke find_symbol(const SymbolStroke (&table)[N], uint32_t codepoint) {
  for (size_t i = 0; i < N; i++) {
    if (table[i].codepoint == codepoint) return table[i].stroke;
  }
  return {};
}

constexpr KeyStroke key_stroke_for(TextLayout layout, uint32_t codepoint) {
  if (codepoint == '\b') return {scancodes::K_BACKSPACE};
  if (codepoint == '\t') return {scancodes::K_TAB};
  if (codepoint == '\r' || codepoint == '\n') return {scancodes::K_RETURN};
  if (codepoint == ' ') return {scancodes::K_SPACE};
  if (codepoint >= '0' && codepoint <= '9') return {DIGIT_KEYS[codepoint - '0']};

  const bool upper = codepoint >= 'A' && codepoint <= 'Z';
  if (upper || (codepoint >= 'a' && codepoint <= 'z')) {
    uint32_t letter = codepoint - (upper ? 'A' : 'a');
    // Y and Z are swapped on a German keyboard.
    if (layout == TextLayout::DE && letter >= 24) letter = 49 - letter;
    return {LETTER_KEYS[letter], upper};
  }
  return layout == TextLayout::DE ? find_symbol(SYMBOLS_DE, codepoint) : find_symbol(SYMBOLS_US, codepoint);
}

// Reads one UTF-8 character and advances 'text' behind it. An invalid or cut
// off sequence yields 0xFFFD. Must not be called at the end of the string.
constexpr uint32_t next_codepoint(const char*& text) {
  const uint8_t first = uint8_t(*text++);
  if (first < 0x80) return first;
  const int extra = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
  if (extra == 0) return 0xFFFD;
  uint32_t codepoint = first & (0x3F >> extra);
  for (int i = 0; i < extra; i++) {
    if ((uint8_t(*text) & 0xC0) != 0x80) return 0xFFFD;
    codepoint = (codepoint << 6) | (uint8_t(*text++) & 0x3F);
  }
  return codepoint;
}

}  // namespace esp32_ps2dev
