#include "../lib/esp32-ps2dev/src/TextLayout.hpp"
using namespace esp32_ps2dev;
using namespace esp32_ps2dev::scancodes;

constexpr bool is(TextLayout layout, uint32_t c, Key key, bool shift = false, bool altgr = false, bool dead = false) {
  const KeyStroke s = key_stroke_for(layout, c);
  return s.key == key && s.shift == shift && s.altgr == altgr && s.dead == dead;
}
constexpr bool all_ascii_typable(TextLayout layout) {
  for (uint32_t c = ' '; c <= '~'; c++) {
    if (key_stroke_for(layout, c).key == K_KEY_COUNT) return false;
  }
  return true;
}
// No two characters may need the same key combination.
constexpr bool strokes_unique(TextLayout layout) {
  for (uint32_t a = ' '; a <= 0xFF; a++) {
    const KeyStroke s = key_stroke_for(layout, a);
    if (s.key == K_KEY_COUNT) continue;
    for (uint32_t b = a + 1; b <= 0xFF; b++) {
      const KeyStroke t = key_stroke_for(layout, b);
      if (s.key == t.key && s.shift == t.shift && s.altgr == t.altgr) return false;
    }
  }
  return true;
}
constexpr uint32_t decode(const char *s) { return next_codepoint(s); }

static_assert(all_ascii_typable(TextLayout::US) && all_ascii_typable(TextLayout::DE), "All printable ASCII");
static_assert(strokes_unique(TextLayout::US) && strokes_unique(TextLayout::DE), "Ambiguous stroke");
static_assert(is(TextLayout::US, 'y', K_Y) && is(TextLayout::US, 'Z', K_Z, true), "US letters");
static_assert(is(TextLayout::DE, 'y', K_Z) && is(TextLayout::DE, 'Z', K_Y, true) && is(TextLayout::DE, 'x', K_X), "DE swaps Y/Z");
static_assert(is(TextLayout::US, '%', K_5, true) && is(TextLayout::US, '~', K_BACKQUOTE, true), "US symbols");
static_assert(is(TextLayout::DE, '@', K_Q, false, true) && is(TextLayout::DE, '^', K_BACKQUOTE, false, false, true), "DE symbols");
static_assert(decode("a") == 'a' && decode("\xC3\xA4") == 0xE4 && decode("\xE2\x82\xAC") == 0x20AC, "UTF-8");
static_assert(decode("\xC3") == 0xFFFD && decode("\xA4") == 0xFFFD, "Broken UTF-8");
static_assert(is(TextLayout::US, 0xE4, K_KEY_COUNT), "Untypable character");
