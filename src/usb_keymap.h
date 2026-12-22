#pragma once
#include <ScanCodeSet2.h>
#include <stdint.h>

// USB HID usage (keyboard page 0x07) -> PS/2 key.
constexpr esp32_ps2dev::scancodes::Key USBKeyCodeToPS2ScanCode(uint8_t keycode) {
    using esp32_ps2dev::scancodes::Key;
    switch (keycode) {
      case 4:   return Key::K_A;
      case 5:   return Key::K_B;
      case 6:   return Key::K_C;
      case 7:   return Key::K_D;
      case 8:   return Key::K_E;
      case 9:   return Key::K_F;
      case 10:  return Key::K_G;
      case 11:  return Key::K_H;
      case 12:  return Key::K_I;
      case 13:  return Key::K_J;
      case 14:  return Key::K_K;
      case 15:  return Key::K_L;
      case 16:  return Key::K_M;
      case 17:  return Key::K_N;
      case 18:  return Key::K_O;
      case 19:  return Key::K_P;
      case 20:  return Key::K_Q;
      case 21:  return Key::K_R;
      case 22:  return Key::K_S;
      case 23:  return Key::K_T;
      case 24:  return Key::K_U;
      case 25:  return Key::K_V;
      case 26:  return Key::K_W;
      case 27:  return Key::K_X;
      case 28:  return Key::K_Y;
      case 29:  return Key::K_Z;
      case 30:  return Key::K_1;
      case 31:  return Key::K_2;
      case 32:  return Key::K_3;
      case 33:  return Key::K_4;
      case 34:  return Key::K_5;
      case 35:  return Key::K_6;
      case 36:  return Key::K_7;
      case 37:  return Key::K_8;
      case 38:  return Key::K_9;
      case 39:  return Key::K_0;
      case 40:  return Key::K_RETURN;
      case 41:  return Key::K_ESCAPE;
      case 42:  return Key::K_BACKSPACE;
      case 43:  return Key::K_TAB;
      case 44:  return Key::K_SPACE;
      case 45:  return Key::K_MINUS;
      case 46:  return Key::K_EQUALS;
      case 47:  return Key::K_LEFTBRACKET;
      case 48:  return Key::K_RIGHTBRACKET;
      case 49:  return Key::K_BACKSLASH;
      // ISO "#" key: same PS/2 scan code as the ANSI backslash key.
      case 50:  return Key::K_BACKSLASH;
      case 51:  return Key::K_SEMICOLON;
      case 52:  return Key::K_QUOTE;
      case 53:  return Key::K_BACKQUOTE;
      case 54:  return Key::K_COMMA;
      case 55:  return Key::K_PERIOD;
      case 56:  return Key::K_SLASH;
      case 57:  return Key::K_CAPSLOCK;
      case 58:  return Key::K_F1;
      case 59:  return Key::K_F2;
      case 60:  return Key::K_F3;
      case 61:  return Key::K_F4;
      case 62:  return Key::K_F5;
      case 63:  return Key::K_F6;
      case 64:  return Key::K_F7;
      case 65:  return Key::K_F8;
      case 66:  return Key::K_F9;
      case 67:  return Key::K_F10;
      case 68:  return Key::K_F11;
      case 69:  return Key::K_F12;
      case 70:  return Key::K_PRINT;
      case 71:  return Key::K_SCROLLOCK;
      case 72:  return Key::K_PAUSE;
      case 73:  return Key::K_INSERT;
      case 74:  return Key::K_HOME;
      case 75:  return Key::K_PAGEUP;
      case 76:  return Key::K_DELETE;
      case 77:  return Key::K_END;
      case 78:  return Key::K_PAGEDOWN;
      case 79:  return Key::K_RIGHT;
      case 80:  return Key::K_LEFT;
      case 81:  return Key::K_DOWN;
      case 82:  return Key::K_UP;
      case 83:  return Key::K_NUMLOCK;
      case 84:  return Key::K_KP_DIVIDE;
      case 85:  return Key::K_KP_MULTIPLY;
      case 86:  return Key::K_KP_MINUS;
      case 87:  return Key::K_KP_PLUS;
      case 88:  return Key::K_KP_ENTER;
      case 89:  return Key::K_KP1;
      case 90:  return Key::K_KP2;
      case 91:  return Key::K_KP3;
      case 92:  return Key::K_KP4;
      case 93:  return Key::K_KP5;
      case 94:  return Key::K_KP6;
      case 95:  return Key::K_KP7;
      case 96:  return Key::K_KP8;
      case 97:  return Key::K_KP9;
      case 98:  return Key::K_KP0;
      case 99:  return Key::K_KP_PERIOD;
      case 100: return Key::K_NONUS_BACKSLASH;
      case 101: return Key::K_MENU;
      // Modifier keycodes 0xE0–0xE7
      case 0xE0: return Key::K_LCTRL;
      case 0xE1: return Key::K_LSHIFT;
      case 0xE2: return Key::K_LALT;
      case 0xE3: return Key::K_LSUPER;
      case 0xE4: return Key::K_RCTRL;
      case 0xE5: return Key::K_RSHIFT;
      case 0xE6: return Key::K_RALT;
      case 0xE7: return Key::K_RSUPER;
      default:
        // No PS/2 equivalent (this includes the 1-3 error codes a keyboard
        // sends on rollover). K_KEY_COUNT is not a key: PS2Keyboard ignores
        // it. The old "keycode - 3" guess sent unrelated keys (Alt, Shift,
        // Ctrl for the German #, ä, ^ keys) or indexed past the tables.
        return Key::K_KEY_COUNT;
    }
}
