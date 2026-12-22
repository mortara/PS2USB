#include "../lib/esp32-ps2dev/src/ScanCodeSet2.h"
#include "../src/usb_keymap.h"
using esp32_ps2dev::scancodes::Key;

constexpr Key LETTERS[] = {Key::K_A, Key::K_B, Key::K_C, Key::K_D, Key::K_E, Key::K_F, Key::K_G, Key::K_H, Key::K_I,
                           Key::K_J, Key::K_K, Key::K_L, Key::K_M, Key::K_N, Key::K_O, Key::K_P, Key::K_Q, Key::K_R,
                           Key::K_S, Key::K_T, Key::K_U, Key::K_V, Key::K_W, Key::K_X, Key::K_Y, Key::K_Z};
constexpr bool letters_match() {
    for (int i = 0; i < 26; i++) {
        if (USBKeyCodeToPS2ScanCode(4 + i) != LETTERS[i]) return false;
    }
    return true;
}
static_assert(letters_match(), "Usages 4-29 are A-Z");
static_assert(USBKeyCodeToPS2ScanCode(40) == Key::K_RETURN, "Enter");
static_assert(USBKeyCodeToPS2ScanCode(0xE0) == Key::K_LCTRL && USBKeyCodeToPS2ScanCode(0xE1) == Key::K_LSHIFT &&
              USBKeyCodeToPS2ScanCode(0xE2) == Key::K_LALT && USBKeyCodeToPS2ScanCode(0xE3) == Key::K_LSUPER &&
              USBKeyCodeToPS2ScanCode(0xE4) == Key::K_RCTRL && USBKeyCodeToPS2ScanCode(0xE5) == Key::K_RSHIFT &&
              USBKeyCodeToPS2ScanCode(0xE6) == Key::K_RALT && USBKeyCodeToPS2ScanCode(0xE7) == Key::K_RSUPER,
              "Modifiers are in the order of the report's bitmask");
static_assert(USBKeyCodeToPS2ScanCode(0) == Key::K_KEY_COUNT && USBKeyCodeToPS2ScanCode(1) == Key::K_KEY_COUNT &&
              USBKeyCodeToPS2ScanCode(0xFF) == Key::K_KEY_COUNT, "Error codes and unknown keys map to nothing");
