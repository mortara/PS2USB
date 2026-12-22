#include "usbhost.h"
#include "ps2devices.h"
#include "pmCommonLib.hpp"

using DeviceInputState = MyEspUsbHostClass::DeviceInputState;

static DeviceInputState deviceStates[ESP_USB_HOST_MAX_DEVICES];
static const uint32_t MOUSE_SETTLE_MS = 3000;

static DeviceInputState *findDevice(uint8_t address) {
    if (address == 0) return nullptr;
    for (auto &dev : deviceStates) {
        if (dev.address == address) return &dev;
    }
    return nullptr;
}

static DeviceInputState *findOrAddDevice(uint8_t address) {
    if (address == 0) return nullptr;
    if (auto *dev = findDevice(address)) return dev;
    for (auto &dev : deviceStates) {
        if (dev.address == 0) {
            dev = {};
            dev.address = address;
            return &dev;
        }
    }
    return nullptr;
}

static bool anyDeviceKnown() {
    for (const auto &dev : deviceStates) {
        if (dev.address != 0) return true;
    }
    return false;
}

static const uint16_t DEFAULT_MOUSE_SPEED_PERCENT = 75;
static const uint16_t MIN_MOUSE_SPEED_PERCENT = 25;
static const uint16_t MAX_MOUSE_SPEED_PERCENT = 200;
static const char *MOUSE_SETTINGS_CONFIG_FILE = "/mouse_settings.txt";

esp32_ps2dev::scancodes::Key USBKeyCodeToPS2ScanCode(uint8_t keycode)
{
    switch (keycode)
    {
      case 4:   return esp32_ps2dev::scancodes::Key::K_A;
      case 5:   return esp32_ps2dev::scancodes::Key::K_B;
      case 6:   return esp32_ps2dev::scancodes::Key::K_C;
      case 7:   return esp32_ps2dev::scancodes::Key::K_D;
      case 8:   return esp32_ps2dev::scancodes::Key::K_E;
      case 9:   return esp32_ps2dev::scancodes::Key::K_F;
      case 10:  return esp32_ps2dev::scancodes::Key::K_G;
      case 11:  return esp32_ps2dev::scancodes::Key::K_H;
      case 12:  return esp32_ps2dev::scancodes::Key::K_I;
      case 13:  return esp32_ps2dev::scancodes::Key::K_J;
      case 14:  return esp32_ps2dev::scancodes::Key::K_K;
      case 15:  return esp32_ps2dev::scancodes::Key::K_L;
      case 16:  return esp32_ps2dev::scancodes::Key::K_M;
      case 17:  return esp32_ps2dev::scancodes::Key::K_N;
      case 18:  return esp32_ps2dev::scancodes::Key::K_O;
      case 19:  return esp32_ps2dev::scancodes::Key::K_P;
      case 20:  return esp32_ps2dev::scancodes::Key::K_Q;
      case 21:  return esp32_ps2dev::scancodes::Key::K_R;
      case 22:  return esp32_ps2dev::scancodes::Key::K_S;
      case 23:  return esp32_ps2dev::scancodes::Key::K_T;
      case 24:  return esp32_ps2dev::scancodes::Key::K_U;
      case 25:  return esp32_ps2dev::scancodes::Key::K_V;
      case 26:  return esp32_ps2dev::scancodes::Key::K_W;
      case 27:  return esp32_ps2dev::scancodes::Key::K_X;
      case 28:  return esp32_ps2dev::scancodes::Key::K_Y;
      case 29:  return esp32_ps2dev::scancodes::Key::K_Z;
      case 30:  return esp32_ps2dev::scancodes::Key::K_1;
      case 31:  return esp32_ps2dev::scancodes::Key::K_2;
      case 32:  return esp32_ps2dev::scancodes::Key::K_3;
      case 33:  return esp32_ps2dev::scancodes::Key::K_4;
      case 34:  return esp32_ps2dev::scancodes::Key::K_5;
      case 35:  return esp32_ps2dev::scancodes::Key::K_6;
      case 36:  return esp32_ps2dev::scancodes::Key::K_7;
      case 37:  return esp32_ps2dev::scancodes::Key::K_8;
      case 38:  return esp32_ps2dev::scancodes::Key::K_9;
      case 39:  return esp32_ps2dev::scancodes::Key::K_0;
      case 40:  return esp32_ps2dev::scancodes::Key::K_RETURN;
      case 41:  return esp32_ps2dev::scancodes::Key::K_ESCAPE;
      case 42:  return esp32_ps2dev::scancodes::Key::K_BACKSPACE;
      case 43:  return esp32_ps2dev::scancodes::Key::K_TAB;
      case 44:  return esp32_ps2dev::scancodes::Key::K_SPACE;
      case 45:  return esp32_ps2dev::scancodes::Key::K_MINUS;
      case 46:  return esp32_ps2dev::scancodes::Key::K_EQUALS;
      case 47:  return esp32_ps2dev::scancodes::Key::K_LEFTBRACKET;
      case 48:  return esp32_ps2dev::scancodes::Key::K_RIGHTBRACKET;
      case 49:  return esp32_ps2dev::scancodes::Key::K_BACKSLASH;
      // ISO "#" key: same PS/2 scan code as the ANSI backslash key.
      case 50:  return esp32_ps2dev::scancodes::Key::K_BACKSLASH;
      case 51:  return esp32_ps2dev::scancodes::Key::K_SEMICOLON;
      case 52:  return esp32_ps2dev::scancodes::Key::K_QUOTE;
      case 53:  return esp32_ps2dev::scancodes::Key::K_BACKQUOTE;
      case 54:  return esp32_ps2dev::scancodes::Key::K_COMMA;
      case 55:  return esp32_ps2dev::scancodes::Key::K_PERIOD;
      case 56:  return esp32_ps2dev::scancodes::Key::K_SLASH;
      case 57:  return esp32_ps2dev::scancodes::Key::K_CAPSLOCK;
      case 58:  return esp32_ps2dev::scancodes::Key::K_F1;
      case 59:  return esp32_ps2dev::scancodes::Key::K_F2;
      case 60:  return esp32_ps2dev::scancodes::Key::K_F3;
      case 61:  return esp32_ps2dev::scancodes::Key::K_F4;
      case 62:  return esp32_ps2dev::scancodes::Key::K_F5;
      case 63:  return esp32_ps2dev::scancodes::Key::K_F6;
      case 64:  return esp32_ps2dev::scancodes::Key::K_F7;
      case 65:  return esp32_ps2dev::scancodes::Key::K_F8;
      case 66:  return esp32_ps2dev::scancodes::Key::K_F9;
      case 67:  return esp32_ps2dev::scancodes::Key::K_F10;
      case 68:  return esp32_ps2dev::scancodes::Key::K_F11;
      case 69:  return esp32_ps2dev::scancodes::Key::K_F12;
      case 70:  return esp32_ps2dev::scancodes::Key::K_PRINT;
      case 71:  return esp32_ps2dev::scancodes::Key::K_SCROLLOCK;
      case 72:  return esp32_ps2dev::scancodes::Key::K_PAUSE;
      case 73:  return esp32_ps2dev::scancodes::Key::K_INSERT;
      case 74:  return esp32_ps2dev::scancodes::Key::K_HOME;
      case 75:  return esp32_ps2dev::scancodes::Key::K_PAGEUP;
      case 76:  return esp32_ps2dev::scancodes::Key::K_DELETE;
      case 77:  return esp32_ps2dev::scancodes::Key::K_END;
      case 78:  return esp32_ps2dev::scancodes::Key::K_PAGEDOWN;
      case 79:  return esp32_ps2dev::scancodes::Key::K_RIGHT;
      case 80:  return esp32_ps2dev::scancodes::Key::K_LEFT;
      case 81:  return esp32_ps2dev::scancodes::Key::K_DOWN;
      case 82:  return esp32_ps2dev::scancodes::Key::K_UP;
      case 83:  return esp32_ps2dev::scancodes::Key::K_NUMLOCK;
      case 84:  return esp32_ps2dev::scancodes::Key::K_KP_DIVIDE;
      case 85:  return esp32_ps2dev::scancodes::Key::K_KP_MULTIPLY;
      case 86:  return esp32_ps2dev::scancodes::Key::K_KP_MINUS;
      case 87:  return esp32_ps2dev::scancodes::Key::K_KP_PLUS;
      case 88:  return esp32_ps2dev::scancodes::Key::K_KP_ENTER;
      case 89:  return esp32_ps2dev::scancodes::Key::K_KP1;
      case 90:  return esp32_ps2dev::scancodes::Key::K_KP2;
      case 91:  return esp32_ps2dev::scancodes::Key::K_KP3;
      case 92:  return esp32_ps2dev::scancodes::Key::K_KP4;
      case 93:  return esp32_ps2dev::scancodes::Key::K_KP5;
      case 94:  return esp32_ps2dev::scancodes::Key::K_KP6;
      case 95:  return esp32_ps2dev::scancodes::Key::K_KP7;
      case 96:  return esp32_ps2dev::scancodes::Key::K_KP8;
      case 97:  return esp32_ps2dev::scancodes::Key::K_KP9;
      case 98:  return esp32_ps2dev::scancodes::Key::K_KP0;
      case 99:  return esp32_ps2dev::scancodes::Key::K_KP_PERIOD;
      case 100: return esp32_ps2dev::scancodes::Key::K_NONUS_BACKSLASH;
      case 101: return esp32_ps2dev::scancodes::Key::K_MENU;
      // Modifier keycodes 0xE0–0xE7
      case 0xE0: return esp32_ps2dev::scancodes::Key::K_LCTRL;
      case 0xE1: return esp32_ps2dev::scancodes::Key::K_LSHIFT;
      case 0xE2: return esp32_ps2dev::scancodes::Key::K_LALT;
      case 0xE3: return esp32_ps2dev::scancodes::Key::K_LSUPER;
      case 0xE4: return esp32_ps2dev::scancodes::Key::K_RCTRL;
      case 0xE5: return esp32_ps2dev::scancodes::Key::K_RSHIFT;
      case 0xE6: return esp32_ps2dev::scancodes::Key::K_RALT;
      case 0xE7: return esp32_ps2dev::scancodes::Key::K_RSUPER;
      default:
        // No PS/2 equivalent (this includes the 1-3 error codes a keyboard
        // sends on rollover). K_KEY_COUNT is not a key: PS2Keyboard ignores
        // it. The old "keycode - 3" guess sent unrelated keys (Alt, Shift,
        // Ctrl for the German #, ä, ^ keys) or indexed past the tables.
        return esp32_ps2dev::scancodes::Key::K_KEY_COUNT;
    }
}

// Extract a signed integer of 'bitSize' bits from 'data' starting at 'bitOffset'.
// Returns 0 if the field does not fit entirely within dataLen bytes.
static int32_t extractBitsSigned(const uint8_t *data, uint16_t dataLen, uint16_t bitOffset, uint8_t bitSize) {
    if (!data) return 0;
    if (bitSize == 0 || bitSize > 32) return 0;
    uint16_t byteStart   = bitOffset / 8;
    uint8_t  bitShift    = bitOffset % 8;
    uint8_t  bytesNeeded = (bitShift + bitSize + 7) / 8;
    // Reject truncated reports rather than silently returning partial data.
    if ((uint32_t)byteStart + bytesNeeded > dataLen) return 0;
    uint32_t raw = 0;
    for (uint8_t b = 0; b < bytesNeeded; b++)
        raw |= (uint32_t)data[byteStart + b] << (8 * b);
    raw >>= bitShift;
    uint32_t mask = (bitSize == 32) ? 0xFFFFFFFFu : ((1u << bitSize) - 1u);
    raw &= mask;
    if (raw & (1u << (bitSize - 1))) raw |= ~mask;  // sign-extend
    return (int32_t)raw;
}

// Decode one raw HID input report (as received, including a report-ID byte if
// the device uses report IDs) with the layout parsed from the report
// descriptor. Returns false if this is not the mouse report or it is too short.
static bool decodeMouseReport(const MyEspUsbHostClass::HidMouseLayout &layout,
                              const uint8_t *data,
                              uint16_t len,
                              int16_t &x,
                              int16_t &y,
                              int8_t &wheel,
                              uint8_t &buttons) {
    if (!layout.valid || !data) return false;

    const uint8_t *payload = data;
    uint16_t payloadLen = len;
    if (layout.reportId != 0) {
        if (len < 2 || data[0] != layout.reportId) return false;
        payload += 1;
        payloadLen -= 1;
    }

    const uint32_t xEnd = (uint32_t)layout.xBitOffset + layout.xBitSize;
    const uint32_t yEnd = (uint32_t)layout.yBitOffset + layout.yBitSize;
    if (xEnd > (uint32_t)payloadLen * 8 || yEnd > (uint32_t)payloadLen * 8) return false;

    x = (int16_t)constrain(extractBitsSigned(payload, payloadLen, layout.xBitOffset, layout.xBitSize), -32767, 32767);
    y = (int16_t)constrain(extractBitsSigned(payload, payloadLen, layout.yBitOffset, layout.yBitSize), -32767, 32767);
    wheel = layout.wheelPresent
        ? (int8_t)constrain(extractBitsSigned(payload, payloadLen, layout.wheelBitOffset, layout.wheelBitSize), -128, 127)
        : 0;

    buttons = 0;
    for (uint8_t b = 0; b < layout.buttonCount && b < 8; b++) {
        if (extractBitsSigned(payload, payloadLen, layout.buttonBitOffset + b, 1) & 1)
            buttons |= (uint8_t)(1u << b);
    }
    return true;
}

static void storeMouseRawReport(const uint8_t *rawData,
                                size_t rawLength,
                                const uint8_t *reportData,
                                size_t reportLength,
                                int16_t libX,
                                int16_t libY,
                                int8_t libWheel,
                                uint8_t libButtons,
                                uint8_t decodedButtons) {
    uint8_t idx = MyEspUsbHost.mouseRawHead;
    auto &entry = MyEspUsbHost.mouseRawLog[idx];
    entry.time       = millis();
    entry.rawLen     = (uint8_t)min(rawLength,  (size_t)MyEspUsbHostClass::MOUSE_RAW_MAX_BYTES);
    entry.rptLen     = (uint8_t)min(reportLength,(size_t)MyEspUsbHostClass::MOUSE_RAW_MAX_BYTES);
    if (rawData && entry.rawLen) memcpy(entry.rawData, rawData, entry.rawLen);
    if (reportData && entry.rptLen) memcpy(entry.rptData, reportData, entry.rptLen);
    entry.libX       = libX;
    entry.libY       = libY;
    entry.libWheel   = libWheel;
    entry.libButtons = libButtons;
    entry.decodedButtons = decodedButtons;
    MyEspUsbHost.mouseRawHead = (idx + 1) % MyEspUsbHostClass::MOUSE_RAW_LOG_SIZE;
}

static void handleDecodedMouseButtons(uint8_t previousButtons, uint8_t buttons) {
    // Keep USB callbacks free of synchronous flash/serial logging. The RAM
    // event records below provide the web UI diagnostics without stalling input.
    buttons &= 0x07;
    previousButtons &= 0x07;
    if (buttons == previousButtons) return;

    uint8_t changed = buttons ^ previousButtons;
    if (changed & 0x01) {
        if (buttons & 0x01) {
            MyEspUsbHost.RecordMouseButtonEvent("Left", "pressed");
            PS2Devices.PressMouseButton(esp32_ps2dev::PS2Mouse::Button::LEFT);
        } else {
            MyEspUsbHost.RecordMouseButtonEvent("Left", "released");
            MyEspUsbHost.RecordMouseClick(0);
            PS2Devices.ReleaseMouseButton(esp32_ps2dev::PS2Mouse::Button::LEFT);
        }
    }
    if (changed & 0x02) {
        if (buttons & 0x02) {
            MyEspUsbHost.RecordMouseButtonEvent("Right", "pressed");
            PS2Devices.PressMouseButton(esp32_ps2dev::PS2Mouse::Button::RIGHT);
        } else {
            MyEspUsbHost.RecordMouseButtonEvent("Right", "released");
            MyEspUsbHost.RecordMouseClick(1);
            PS2Devices.ReleaseMouseButton(esp32_ps2dev::PS2Mouse::Button::RIGHT);
        }
    }
    if (changed & 0x04) {
        if (buttons & 0x04) {
            MyEspUsbHost.RecordMouseButtonEvent("Middle", "pressed");
            PS2Devices.PressMouseButton(esp32_ps2dev::PS2Mouse::Button::MIDDLE);
        } else {
            MyEspUsbHost.RecordMouseButtonEvent("Middle", "released");
            MyEspUsbHost.RecordMouseClick(2);
            PS2Devices.ReleaseMouseButton(esp32_ps2dev::PS2Mouse::Button::MIDDLE);
        }
    }
}

static void handleDecodedMouseMove(DeviceInputState &dev, int16_t x, int16_t y, int8_t wheel) {
    if (x == 0 && y == 0 && wheel == 0) return;
    if (dev.settling) {
        if (withinMillis(millis(), dev.connectedAt, MOUSE_SETTLE_MS)) return;
        dev.settling = false;
    }

    const auto curve = MyEspUsbHost.GetMouseCurve();
    int32_t scaledX = 0, scaledY = 0;
    if (x != 0 || y != 0) {
        dev.curveMotion.transform(x, y, micros(), MyEspUsbHost.GetMouseSpeedPercent() / 100.0f,
                                  curve, scaledX, scaledY);
    }

    // Sanity limit only (whole vector, so diagonals keep their direction).
    // The PS/2 side carries whatever does not fit into one packet over to the
    // next, so a fast flick no longer has to be cut down to 127 here, which
    // used to lose distance.
    const int32_t MAX_STEP = 2000;
    const int32_t largest = max(abs(scaledX), abs(scaledY));
    if (largest > MAX_STEP) {
        scaledX = int32_t(int64_t(scaledX) * MAX_STEP / largest);
        scaledY = int32_t(int64_t(scaledY) * MAX_STEP / largest);
    }
    int16_t ps2X = scaledX;
    int16_t ps2Y = -scaledY;

    if (ps2X != 0 || ps2Y != 0 || wheel != 0) {
        PS2Devices.MoveMouse(ps2X, ps2Y, wheel);
    }
    MyEspUsbHost.lastMouseMove.time = millis();
    MyEspUsbHost.lastMouseMove.x = x;
    MyEspUsbHost.lastMouseMove.y = y;
    MyEspUsbHost.lastMouseMove.wheel = wheel;
    MyEspUsbHost.lastMouseMove.ps2X = ps2X;
    MyEspUsbHost.lastMouseMove.ps2Y = ps2Y;
    MyEspUsbHost.lastMouseMove.totalX += x;
    MyEspUsbHost.lastMouseMove.totalY += y;
    MyEspUsbHost.lastMouseMove.totalPs2X += ps2X;
    MyEspUsbHost.lastMouseMove.totalPs2Y += ps2Y;
    MyEspUsbHost.lastMouseMove.totalWheel += wheel;
    MyEspUsbHost.lastMouseMove.totalMoves = MyEspUsbHost.lastMouseMove.totalMoves + 1;
}

// Single place where a decoded mouse report turns into PS/2 output, whichever
// callback it came from, so both share one button state.
static void forwardMouseReport(DeviceInputState &dev,
                               const uint8_t *rawData,
                               size_t rawLength,
                               int16_t libX,
                               int16_t libY,
                               int8_t libWheel,
                               uint8_t libButtons,
                               int16_t x,
                               int16_t y,
                               int8_t wheel,
                               uint8_t buttons) {
    // Mask to the 3 buttons PS/2 actually models before change detection.
    // Extra buttons (bits 3+) from high-button mice must not create spurious
    // press/release events or corrupt the button state.
    buttons &= 0x07;

    storeMouseRawReport(rawData, rawLength, rawData, rawLength, libX, libY, libWheel, libButtons, buttons);

    uint8_t previousButtons = dev.buttons;
    dev.buttons = buttons;

    handleDecodedMouseMove(dev, x, y, wheel);
    handleDecodedMouseButtons(previousButtons, buttons);
}

static void forwardModifiers(DeviceInputState &dev, uint8_t modifiers) {
    using esp32_ps2dev::scancodes::Key;
    static const Key MODIFIER_KEYS[8] = {
        Key::K_LCTRL, Key::K_LSHIFT, Key::K_LALT, Key::K_LSUPER,
        Key::K_RCTRL, Key::K_RSHIFT, Key::K_RALT, Key::K_RSUPER,
    };
    const uint8_t changed = modifiers ^ dev.modifiers;
    for (uint8_t bit = 0; bit < 8; bit++) {
        if (!(changed & (1u << bit))) continue;
        if (modifiers & (1u << bit)) PS2Devices.KeyDown(MODIFIER_KEYS[bit]);
        else                         PS2Devices.KeyUp(MODIFIER_KEYS[bit]);
    }
    dev.modifiers = modifiers;
}

static bool containsKey(const uint8_t *keys, uint8_t key) {
    for (uint8_t i = 0; i < 6; i++) {
        if (keys[i] == key) return true;
    }
    return false;
}

// Diff a boot-protocol 6-key array against the previous one of this device.
//
// Keys are deliberately not logged: pmLogging.LogLn() synchronously writes to a
// LittleFS log file on every call regardless of its towebserial/toserial flags,
// and flash writes are slow and highly variable — up to several hundred ms,
// confirmed on hardware. Per-keystroke logging was the actual cause of severe,
// erratic typing lag. MyEspUsbHost.lastKey gives lightweight visibility instead.
static void forwardKeys(DeviceInputState &dev, const uint8_t *keys) {
    // Slots below 4 are empty or error codes; slots >=0xE0 are a modifier's own
    // keycode echoed into the array (handled via the bitmask), not a regular key.
    auto isRegularKey = [](uint8_t key) { return key >= 4 && key < 0xE0; };

    for (uint8_t oldKey : dev.keys) {
        if (isRegularKey(oldKey) && !containsKey(keys, oldKey)) {
            PS2Devices.KeyUp(USBKeyCodeToPS2ScanCode(oldKey));
        }
    }
    for (uint8_t i = 0; i < 6; i++) {
        const uint8_t newKey = keys[i];
        if (!isRegularKey(newKey) || containsKey(dev.keys, newKey)) continue;
        PS2Devices.KeyDown(USBKeyCodeToPS2ScanCode(newKey));
        MyEspUsbHost.lastKey.time = millis();
        MyEspUsbHost.lastKey.keycode = newKey;
        MyEspUsbHost.lastKey.totalPresses = MyEspUsbHost.lastKey.totalPresses + 1;
    }
    memcpy(dev.keys, keys, sizeof(dev.keys));
}

// Tell the PS/2 host that everything this device still holds is released.
// Without this, a key or button held while unplugging stays down on the PC.
static void releaseHeldInputs(DeviceInputState &dev) {
    static const uint8_t NO_KEYS[6] = {};
    forwardKeys(dev, NO_KEYS);
    forwardModifiers(dev, 0);
    handleDecodedMouseButtons(dev.buttons, 0);
    dev.buttons = 0;
}

// Walk a raw HID report descriptor and extract the mouse report layout.
// Returns true if X and Y axes were found.
static bool parseHIDMouseLayout(const uint8_t *desc, uint16_t len,
                                MyEspUsbHostClass::HidMouseLayout &out) {
    uint16_t usagePage = 0;  // 16 bit: vendor page 0xFF01 must not alias Generic Desktop (0x01)
    int32_t  logMin = 0, logMax = 0;
    uint8_t  reportSize = 0, reportCount = 0;
    uint8_t  reportId = 0;

    // Per-report-ID accumulated bit offset.
    // Index 0 is for reportId==0 (no report IDs used); IDs 1-255 are stored at index 1-255.
    // We cap at 256 entries to cover the full uint8_t range without aliasing.
    uint16_t bitOffsets[256] = {};

    uint8_t  pendingUsages[16];
    uint8_t  pendingUsageCnt = 0;
    uint8_t  pendingUsageMin = 0, pendingUsageMax = 0;
    bool     hasPendingRange = false;

    int      collectionDepth = 0;
    bool     inMouseColl = false;
    int      mouseCollDepth = -1;

    bool     foundX = false, foundY = false;
    uint8_t  mouseReportId = 0;
    uint16_t buttonBitOff = 0; uint8_t  buttonCnt = 0;
    uint16_t xBitOff = 0;     uint8_t  xBits = 8;  int32_t xMin = -127, xMax = 127;
    uint16_t yBitOff = 0;     uint8_t  yBits = 8;  int32_t yMin = -127, yMax = 127;
    bool     hasWheel = false;
    uint16_t wBitOff = 0;     uint8_t  wBits = 8;

    uint16_t i = 0;
    while (i < len) {
        uint8_t prefix    = desc[i++];
        uint8_t bSize     = prefix & 0x03;
        uint8_t bType     = (prefix >> 2) & 0x03;
        uint8_t bTag      = (prefix >> 4) & 0x0F;
        uint8_t dataBytes = (bSize == 3) ? 4 : bSize;
        if (i + dataBytes > len) break;

        uint32_t uval = 0;
        for (uint8_t b = 0; b < dataBytes; b++) uval |= (uint32_t)desc[i + b] << (8 * b);
        int32_t sval = 0;
        if      (dataBytes == 1) sval = (int8_t)(uval & 0xFF);
        else if (dataBytes == 2) sval = (int16_t)(uval & 0xFFFF);
        else                     sval = (int32_t)uval;
        i += dataBytes;

        if (bType == 1) { // Global
            switch (bTag) {
                case 0: usagePage   = (uint16_t)uval; break;
                case 1: logMin      = sval;           break;
                case 2: logMax      = sval;           break;
                case 7: reportSize  = (uint8_t)uval;  break;
                case 8: reportId    = (uint8_t)uval;  break;
                case 9: reportCount = (uint8_t)uval;  break;
            }
        } else if (bType == 2) { // Local
            if (bTag == 0 && pendingUsageCnt < 16) { // Usage
                pendingUsages[pendingUsageCnt++] = (uint8_t)uval;
            } else if (bTag == 1) { pendingUsageMin = (uint8_t)uval; hasPendingRange = true; }
            else if   (bTag == 2) { pendingUsageMax = (uint8_t)uval; hasPendingRange = true; }
        } else if (bType == 0) { // Main
            if (bTag == 10) { // Collection
                collectionDepth++;
                // Detect Mouse application collection (Usage Page 0x01, Usage 0x02)
                if (!inMouseColl && usagePage == 0x01 &&
                    ((pendingUsageCnt > 0 && (pendingUsages[0] == 0x02 || pendingUsages[0] == 0x01)))) {
                    inMouseColl  = true;
                    mouseCollDepth = collectionDepth;
                }
            } else if (bTag == 12) { // End Collection
                if (inMouseColl && collectionDepth == mouseCollDepth) {
                    inMouseColl  = false;
                    mouseCollDepth = -1;
                }
                collectionDepth--;
            } else if (bTag == 8) { // Input
                uint16_t &bitOff = bitOffsets[reportId];

                bool isConstant = (uval & 0x01) != 0;
                if (inMouseColl && !isConstant) {
                    if (usagePage == 0x09) {
                        // Button page — record start bit and accumulate count
                        if (buttonCnt == 0) { buttonBitOff = bitOff; mouseReportId = reportId; }
                        buttonCnt += reportCount;
                    } else if (usagePage == 0x01) {
                        // Generic Desktop axes
                        for (uint8_t slot = 0; slot < reportCount; slot++) {
                            uint8_t usage = 0;
                            if (pendingUsageCnt > 0 && slot < pendingUsageCnt) {
                                usage = pendingUsages[slot];
                            } else if (hasPendingRange && pendingUsageMin + slot <= pendingUsageMax) {
                                usage = pendingUsageMin + slot;
                            }
                            uint16_t fieldOff = bitOff + (uint16_t)slot * reportSize;
                            if (usage == 0x30) {
                                // Starting a new X — reset Y/Wheel found flags so we don't
                                // mix fields from a previous report ID.
                                if (foundX && mouseReportId != reportId) { foundY=false; hasWheel=false; }
                                xBitOff=fieldOff; xBits=reportSize; xMin=logMin; xMax=logMax;
                                foundX=true; mouseReportId=reportId;
                            } else if (usage == 0x31) {
                                // Only accept Y from the same report as X.
                                if (foundX && mouseReportId == reportId) {
                                    yBitOff=fieldOff; yBits=reportSize; yMin=logMin; yMax=logMax; foundY=true;
                                }
                            } else if (usage == 0x38) {
                                // Only accept Wheel from the same report as X.
                                if (foundX && mouseReportId == reportId) {
                                    wBitOff=fieldOff; wBits=reportSize; hasWheel=true;
                                }
                            }
                        }
                    }
                }
                bitOff += (uint16_t)reportSize * reportCount;
            }
            // Clear local state after any Main item
            pendingUsageCnt = 0;
            pendingUsageMin = pendingUsageMax = 0;
            hasPendingRange = false;
        }
    }

    if (!foundX || !foundY) return false;
    out.valid          = true;
    out.reportId       = mouseReportId;
    out.buttonBitOffset = buttonBitOff;
    out.buttonCount    = (buttonCnt > 8) ? 8 : buttonCnt;
    out.xBitOffset     = xBitOff; out.xBitSize = xBits; out.xLogMin = xMin; out.xLogMax = xMax;
    out.yBitOffset     = yBitOff; out.yBitSize = yBits; out.yLogMin = yMin; out.yLogMax = yMax;
    out.wheelPresent   = hasWheel;
    out.wheelBitOffset = wBitOff; out.wheelBitSize = wBits;
    return true;
}

static const unsigned long DOUBLE_CLICK_WINDOW_MS = 800;

static const char *mouseButtonName(uint8_t buttonIndex) {
    switch (buttonIndex) {
        case 0: return "Left";
        case 1: return "Right";
        case 2: return "Middle";
        default: return "Unknown";
    }
}

void MyEspUsbHostClass::RecordMouseButtonEvent(const char *label, const char *action)
{
    snprintf(lastMouseButton.description,
             sizeof(lastMouseButton.description),
             "%s %s", label, action);
    lastMouseButton.time = millis();
}

void MyEspUsbHostClass::RecordMouseClick(uint8_t buttonIndex)
{
    unsigned long now = millis();
    unsigned long previousClickTime = lastMouseButton.lastClickTime;
    uint8_t previousButton = lastMouseButton.lastClickButton;

    lastMouseButton.totalClicks = lastMouseButton.totalClicks + 1;
    lastMouseButton.lastClickTime = now;
    lastMouseButton.lastClickButton = buttonIndex;
    lastMouseButton.lastClickIntervalMs = (previousClickTime != 0 && previousButton == buttonIndex)
        ? now - previousClickTime
        : 0;

    if (previousClickTime != 0 &&
        previousButton == buttonIndex &&
        now - previousClickTime <= DOUBLE_CLICK_WINDOW_MS) {
        RecordMouseDoubleClick(buttonIndex, now - previousClickTime);
    }
}

void MyEspUsbHostClass::RecordMouseDoubleClick(uint8_t buttonIndex, unsigned long intervalMs)
{
    unsigned long now = millis();
    lastMouseButton.lastDoubleClickTime = now;
    lastMouseButton.lastDoubleClickButton = buttonIndex;
    lastMouseButton.lastClickTime = now;
    lastMouseButton.lastClickButton = buttonIndex;
    lastMouseButton.lastClickIntervalMs = intervalMs;
    lastMouseButton.totalDoubleClicks = lastMouseButton.totalDoubleClicks + 1;
    snprintf(lastMouseButton.doubleClickDescription,
             sizeof(lastMouseButton.doubleClickDescription),
             "%s double-click", mouseButtonName(buttonIndex));
}

void MyEspUsbHostClass::LoadMouseSettings()
{
    JsonDocument doc = pmCommonLib.ConfigHandler.LoadConfigFile(MOUSE_SETTINGS_CONFIG_FILE);

    MouseCurve loadedCurve;
    loadedCurve.enabled = doc["curveEnabled"] | false;
    for (int i = 0; i < 5; ++i) {
        float value = doc["curveGain"][i] | 1.0f;
        loadedCurve.gain[i] = isfinite(value) && value >= 0.25f && value <= 3.0f ? value : 1.0f;
    }
    SetMouseCurve(loadedCurve);
    mouseSpeedPercent = (uint16_t)(doc["speedPercent"] | DEFAULT_MOUSE_SPEED_PERCENT);
    mouseClockHalfMicros = (uint16_t)(doc["clockHalfMicros"] | PS2Devices.GetMouseClockHalfPeriodMicros());
    mouseByteIntervalMicros = (uint16_t)(doc["byteIntervalMicros"] | PS2Devices.GetMouseByteIntervalMicros());

    if (mouseSpeedPercent < MIN_MOUSE_SPEED_PERCENT) mouseSpeedPercent = MIN_MOUSE_SPEED_PERCENT;
    if (mouseSpeedPercent > MAX_MOUSE_SPEED_PERCENT) mouseSpeedPercent = MAX_MOUSE_SPEED_PERCENT;
    if (mouseClockHalfMicros < 30 || mouseClockHalfMicros > 80) mouseClockHalfMicros = PS2Devices.GetMouseClockHalfPeriodMicros();
    if (mouseByteIntervalMicros < 50 || mouseByteIntervalMicros > 2000) mouseByteIntervalMicros = PS2Devices.GetMouseByteIntervalMicros();

    PS2Devices.SetMouseTiming(mouseClockHalfMicros, mouseByteIntervalMicros);
    pmLogging.LogLn("[USB] Mouse settings loaded: speed=" + String(mouseSpeedPercent) +
                    "% clockHalf=" + String(mouseClockHalfMicros) +
                    "us byteInterval=" + String(mouseByteIntervalMicros) + "us");
}

bool MyEspUsbHostClass::SaveMouseSettings()
{
    JsonDocument data;
    const auto curve = GetMouseCurve();
    data["curveEnabled"] = curve.enabled;
    for (int i = 0; i < 5; ++i) data["curveGain"][i] = curve.gain[i];
    data["speedPercent"] = mouseSpeedPercent;
    data["clockHalfMicros"] = mouseClockHalfMicros;
    data["byteIntervalMicros"] = mouseByteIntervalMicros;

    if (pmCommonLib.ConfigHandler.SaveConfigFile(MOUSE_SETTINGS_CONFIG_FILE, data)) {
        pmLogging.LogLn("[USB] Mouse settings saved: speed=" + String(mouseSpeedPercent) +
                        "% clockHalf=" + String(mouseClockHalfMicros) +
                        "us byteInterval=" + String(mouseByteIntervalMicros) + "us");
        return true;
    } else {
        pmLogging.LogLn("[USB] Mouse settings save failed");
        return false;
    }
}

void MyEspUsbHostClass::SetMouseSpeedPercent(uint16_t speedPercent)
{
    if (speedPercent < MIN_MOUSE_SPEED_PERCENT) speedPercent = MIN_MOUSE_SPEED_PERCENT;
    if (speedPercent > MAX_MOUSE_SPEED_PERCENT) speedPercent = MAX_MOUSE_SPEED_PERCENT;
    mouseSpeedPercent = speedPercent;
}

uint16_t MyEspUsbHostClass::GetMouseSpeedPercent()
{
    uint16_t speedPercent = mouseSpeedPercent;
    if (speedPercent < MIN_MOUSE_SPEED_PERCENT) return MIN_MOUSE_SPEED_PERCENT;
    if (speedPercent > MAX_MOUSE_SPEED_PERCENT) return MAX_MOUSE_SPEED_PERCENT;
    return speedPercent;
}

void MyEspUsbHostClass::init()
{
    usb.setKeyboardLayout(ESP_USB_HOST_KEYBOARD_LAYOUT_DE_DE);

    usb.onDeviceConnected([](const EspUsbHostDeviceInfo& info) {
        pmLogging.LogLn("[USB] Connected: " + String(info.product) +
                        " VID=0x" + String(info.vid, HEX) +
                        " PID=0x" + String(info.pid, HEX) +
                        (info.isHub ? " (hub)" : ""));

        // A hub enumerating isn't the end device we care about — keep the
        // watchdog armed so it can still recover if nothing shows up behind it.
        if (info.isHub) return;

        MyEspUsbHost.cachedAddress = info.address;
        MyEspUsbHost.cachedVid = info.vid;
        MyEspUsbHost.cachedPid = info.pid;
        strncpy(MyEspUsbHost.cachedManufacturer, info.manufacturer, sizeof(MyEspUsbHost.cachedManufacturer) - 1);
        MyEspUsbHost.cachedManufacturer[sizeof(MyEspUsbHost.cachedManufacturer) - 1] = '\0';
        strncpy(MyEspUsbHost.cachedProduct, info.product, sizeof(MyEspUsbHost.cachedProduct) - 1);
        MyEspUsbHost.cachedProduct[sizeof(MyEspUsbHost.cachedProduct) - 1] = '\0';

        auto *dev = findOrAddDevice(info.address);
        if (!dev) return;
        // The address may be reused without a disconnect having been seen.
        releaseHeldInputs(*dev);
        dev->libDeliversMouse = false;
        dev->curveMotion = {};
        dev->settling = true;
        dev->connectedAt = millis();
    });

    usb.onDeviceDisconnected([](const EspUsbHostDeviceInfo& info) {
        // Release first: logging writes to flash and may take a while.
        if (auto *dev = findDevice(info.address)) {
            releaseHeldInputs(*dev);
            *dev = {};
        }
        pmLogging.LogLn("[USB] Disconnected");

        if (MyEspUsbHost.cachedAddress == info.address) {
            MyEspUsbHost.cachedAddress = 0;
            MyEspUsbHost.cachedVid = 0;
            MyEspUsbHost.cachedPid = 0;
            MyEspUsbHost.cachedManufacturer[0] = '\0';
            MyEspUsbHost.cachedProduct[0] = '\0';
        }
        if (MyEspUsbHost.hidDesc.address == info.address) {
            MyEspUsbHost.hidDesc.valid = false;
            MyEspUsbHost.hidDesc.isMouse = false;
            MyEspUsbHost.hidDesc.address = 0;
            MyEspUsbHost.hidDesc.length = 0;
        }

        // Activity counters cover all devices; clear them with the last one.
        if (anyDeviceKnown()) return;
        MyEspUsbHost.lastKey.time = 0;
        MyEspUsbHost.lastKey.keycode = 0;
        MyEspUsbHost.lastKey.totalPresses = 0;
        MyEspUsbHost.lastMouseMove.time = 0;
        MyEspUsbHost.lastMouseMove.x = 0;
        MyEspUsbHost.lastMouseMove.y = 0;
        MyEspUsbHost.lastMouseMove.wheel = 0;
        MyEspUsbHost.lastMouseMove.ps2X = 0;
        MyEspUsbHost.lastMouseMove.ps2Y = 0;
        MyEspUsbHost.lastMouseMove.totalX = 0;
        MyEspUsbHost.lastMouseMove.totalY = 0;
        MyEspUsbHost.lastMouseMove.totalPs2X = 0;
        MyEspUsbHost.lastMouseMove.totalPs2Y = 0;
        MyEspUsbHost.lastMouseMove.totalWheel = 0;
        MyEspUsbHost.lastMouseMove.totalMoves = 0;
        MyEspUsbHost.lastMouseButton.time = 0;
        MyEspUsbHost.lastMouseButton.description[0] = '\0';
        MyEspUsbHost.lastMouseButton.lastClickTime = 0;
        MyEspUsbHost.lastMouseButton.lastClickIntervalMs = 0;
        MyEspUsbHost.lastMouseButton.lastDoubleClickTime = 0;
        MyEspUsbHost.lastMouseButton.totalClicks = 0;
        MyEspUsbHost.lastMouseButton.totalDoubleClicks = 0;
        MyEspUsbHost.lastMouseButton.lastClickButton = 0xFF;
        MyEspUsbHost.lastMouseButton.lastDoubleClickButton = 0xFF;
        MyEspUsbHost.lastMouseButton.doubleClickDescription[0] = '\0';
    });

    usb.onHIDReportDescriptor([](const EspUsbHostHIDReportDescriptor& desc) {
        // A device can have several HID interfaces (mouse + keyboard/media
        // keys), each with its own descriptor. Only a descriptor that really
        // contains a mouse may replace the stored layout; before, whichever
        // interface was read last wiped the mouse layout again.
        const uint16_t len = (uint16_t)min((size_t)desc.length, (size_t)UINT16_MAX);
        MyEspUsbHostClass::HidMouseLayout parsed;
        const bool ok = parseHIDMouseLayout(desc.data, len, parsed);

        auto &d = MyEspUsbHost.hidDesc;
        if (ok || !d.isMouse) {
            d.address = desc.address;
            d.isMouse = ok;
            d.interfaceNumber = desc.interfaceNumber;
            d.length = (len <= sizeof(d.data)) ? len : (uint16_t)sizeof(d.data);
            memcpy(d.data, desc.data, d.length);
            d.valid = true;
        }

        if (ok) {
            parsed.interfaceNumber = desc.interfaceNumber;
            if (auto *dev = findOrAddDevice(desc.address)) dev->mouseLayout = parsed;
            const auto &ml = parsed;
            pmLogging.LogLn("[USB] Mouse layout: iface=" + String(ml.interfaceNumber) +
                            " reportId=" + String(ml.reportId) +
                            " buttons=" + String(ml.buttonCount) + "@bit" + String(ml.buttonBitOffset) +
                            " X=" + String(ml.xBitSize) + "bit@" + String(ml.xBitOffset) +
                            " Y=" + String(ml.yBitSize) + "bit@" + String(ml.yBitOffset) +
                            (ml.wheelPresent ? " Wheel=" + String(ml.wheelBitSize) + "bit@" + String(ml.wheelBitOffset) : String(" noWheel")));
        } else {
            pmLogging.LogLn("[USB] HID descriptor: iface=" + String(desc.interfaceNumber) +
                            " len=" + String(desc.length) + " (no mouse layout in this interface)");
        }
    });

    usb.onHIDInput([](const EspUsbHostHIDInput& input) {
        // Capture the interface subclass/protocol alongside the descriptor
        if (MyEspUsbHost.hidDesc.address == input.address &&
            MyEspUsbHost.hidDesc.interfaceNumber == input.interfaceNumber) {
            MyEspUsbHost.hidDesc.subClass = input.subclass;
            MyEspUsbHost.hidDesc.protocol = input.protocol;
        }

        auto *dev = findDevice(input.address);
        if (!dev) return;

        // Boot-protocol keyboard reports: byte 0 is the modifier bitmask,
        // bytes 2-7 are up to 6 regular keycodes (composite devices that
        // prefix every report with a report-ID byte shift both by one).
        //
        // We diff both directly from the raw report here instead of relying
        // on EspUsbHost's own onKeyboard() callback (no longer registered),
        // for two reasons confirmed on real hardware:
        //  1. onKeyboard() only fires when one of the 6 keycode slots
        //     changes, so pressing/releasing a modifier alone produces no
        //     event there at all — Shift/Ctrl/Alt would "do nothing" pressed
        //     on their own.
        //  2. Worse, EspUsbHost's handleKeyboard() silently drops the
        //     *entire* report (regular keys included) whenever any of those
        //     6 bytes is >=0xE0 (see espUsbHostIsBootKeyboardReportValid() in
        //     EspUsbHostHid.cpp). Some keyboards echo a held modifier's own
        //     keycode (e.g. 0xE1 for Left Shift) into that array *in addition
        //     to* the bitmask — which trips that check and silently eats any
        //     regular key pressed at the same time. That's why keys typed
        //     while holding Shift never registered at all.
        // A report that the descriptor identifies as the mouse report is never
        // a keyboard report, whatever its first byte looks like.
        const auto &mouseLayout = dev->mouseLayout;
        const bool isMouseReport = mouseLayout.valid && input.data && input.length > 0 &&
                                   input.interfaceNumber == mouseLayout.interfaceNumber &&
                                   (mouseLayout.reportId == 0 || input.data[0] == mouseLayout.reportId);

        bool isReportIdKeyboard = !isMouseReport && input.data && input.length >= 9 &&
                                  input.data[0] == 0x01 /* ESP_USB_HOST_HID_REPORT_ID_KEYBOARD */;
        bool isBootKeyboard = !isMouseReport && input.protocol == 1 && !isReportIdKeyboard &&
                              input.data && input.length >= 8;
        if (isReportIdKeyboard || isBootKeyboard) {
            uint8_t mod = isReportIdKeyboard ? input.data[1] : input.data[0];
            const uint8_t *keys = isReportIdKeyboard ? (input.data + 3) : (input.data + 2);

            forwardModifiers(*dev, mod);

            // Keycodes 1-3 are error codes, not keys. A keyboard fills all six
            // slots with 1 (ErrorRollOver) while too many keys are held: keep
            // the previous key state until it sends a real report again.
            const bool keyError = keys[0] >= 1 && keys[0] <= 3;
            if (!keyError) forwardKeys(*dev, keys);
        }

        // Mouse reports normally arrive through onMouse() below. EspUsbHost
        // only calls that for reports it recognizes itself, though, so until
        // it has done so once for this mouse, decode the report here with our
        // own layout. (The earlier first-byte heuristic used here also caught
        // keyboard reports with a modifier held and non-report-ID mouse
        // reports with a button held, and moved the pointer from their bytes.)
        if (isMouseReport && !dev->libDeliversMouse) {
            int16_t x = 0, y = 0;
            int8_t wheel = 0;
            uint8_t buttons = 0;
            if (decodeMouseReport(mouseLayout, (const uint8_t *)input.data, (uint16_t)input.length,
                                  x, y, wheel, buttons)) {
                forwardMouseReport(*dev, (const uint8_t *)input.data, input.length,
                                   x, y, wheel, buttons, x, y, wheel, buttons);
            }
        }
    });

    // Regular key press/release is now handled entirely in onHIDInput()
    // above via our own raw 6-key diffing — see the comment there for why
    // EspUsbHost's own onKeyboard() isn't used (it silently drops reports
    // that should still deliver a regular key).

    usb.onMouse([](const EspUsbHostMouseEvent& evt) {
        auto *dev = findDevice(evt.address);
        if (!dev) return;

        // Start from the values EspUsbHost decoded, then prefer our own layout
        // (parsed from the HID report descriptor) for the fields it found.
        int16_t x     = evt.x;
        int16_t y     = evt.y;
        int8_t  wheel = (int8_t)constrain(evt.wheel, -128, 127);
        uint8_t buttons = evt.buttons;

        const auto &layout = dev->mouseLayout;
        if (layout.valid && evt.interfaceNumber == layout.interfaceNumber) {
            // From now on onHIDInput() leaves this mouse to us, so that no
            // report is forwarded twice.
            dev->libDeliversMouse = true;

            int16_t lx = 0, ly = 0;
            int8_t lwheel = 0;
            uint8_t lbuttons = 0;
            if (decodeMouseReport(layout, (const uint8_t *)evt.rawData, (uint16_t)evt.rawLength,
                                  lx, ly, lwheel, lbuttons)) {
                x = lx;
                y = ly;
                // Keep the library's wheel if our descriptor walk found none
                // (e.g. wheel wrapped in a Push/Pop global block).
                if (layout.wheelPresent) wheel = lwheel;
                if (layout.buttonCount > 0) buttons = lbuttons;
            }
        }

        forwardMouseReport(*dev, (const uint8_t *)evt.rawData, evt.rawLength,
                           evt.x, evt.y, (int8_t)constrain(evt.wheel, -128, 127), evt.buttons,
                           x, y, wheel, buttons);
    });

    // Start the USB host. Previously pinned to core 1 (alongside the PS2dev
    // bit-bang tasks at priority 10 and Task2code at priority 5) — that's
    // exactly the setup the library's own docs warn against; its documented
    // default is tskNO_AFFINITY, letting the scheduler place the task away
    // from contention instead. Trying that here since hardware (5V/D+/D-)
    // has been confirmed fine but nothing is enumerating even on hot-plug.
    EspUsbHostConfig config;
    config.taskCore = tskNO_AFFINITY;
    bool started = usb.begin(config);
    pmLogging.LogLn(started
        ? "[USB] Host started (ready)"
        : "[USB] Host FAILED to start/become ready, lastError=" + String(usb.lastErrorName()));
}

void MyEspUsbHostClass::DisplayInfo()
{
    pmLogging.LogLn("[*] USB information:");
    EspUsbHostDeviceInfo devices[ESP_USB_HOST_MAX_DEVICES];
    size_t devCount = usb.getDevices(devices, ESP_USB_HOST_MAX_DEVICES);
    if (devCount == 0) {
        pmLogging.LogLn("  No devices connected");
        return;
    }
    for (size_t d = 0; d < devCount; d++) {
        pmLogging.LogLn("  Device: VID=0x" + String(devices[d].vid, HEX) +
                        " PID=0x" + String(devices[d].pid, HEX) +
                        " " + String(devices[d].product));
        EspUsbHostInterfaceInfo intfs[ESP_USB_HOST_MAX_INTERFACES];
        size_t n = usb.getInterfaces(devices[d].address, intfs, ESP_USB_HOST_MAX_INTERFACES);
        for (size_t i = 0; i < n; i++) {
            pmLogging.LogLn("    IF " + String(intfs[i].number) +
                           " Class=0x" + String(intfs[i].interfaceClass, HEX) +
                           " Sub=0x" + String(intfs[i].interfaceSubClass, HEX) +
                           " Proto=0x" + String(intfs[i].interfaceProtocol, HEX));
        }
    }
}

MyEspUsbHostClass MyEspUsbHost;

MouseCurve MyEspUsbHostClass::GetMouseCurve() {
    taskENTER_CRITICAL(&curveMutex);
    MouseCurve result = mouseCurve;
    taskEXIT_CRITICAL(&curveMutex);
    return result;
}
void MyEspUsbHostClass::SetMouseCurve(const MouseCurve &curve) {
    taskENTER_CRITICAL(&curveMutex);
    mouseCurve = curve;
    taskEXIT_CRITICAL(&curveMutex);
}
