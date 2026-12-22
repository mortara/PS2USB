#include "../src/hid_mouse.h"

// Boot mouse: 3 buttons, 5 bits padding, 8-bit X/Y/wheel, no report ID.
constexpr uint8_t BOOT_MOUSE[] = {
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00,
    0x25, 0x01, 0x95, 0x03, 0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x05, 0x81, 0x01, 0x05, 0x01, 0x09, 0x30,
    0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06, 0xC0, 0xC0};
// Keyboard with report ID 1, then a mouse with report ID 2: 5 buttons, 12-bit
// X/Y given as a usage range, 8-bit wheel.
constexpr uint8_t COMBO[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x01, 0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x75, 0x01, 0x95, 0x08,
    0x81, 0x02, 0x95, 0x07, 0x75, 0x08, 0x81, 0x00, 0xC0,
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x02, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x05,
    0x95, 0x05, 0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x03, 0x81, 0x01, 0x05, 0x01, 0x19, 0x30, 0x29, 0x31,
    0x75, 0x0C, 0x95, 0x02, 0x81, 0x06, 0x09, 0x38, 0x75, 0x08, 0x95, 0x01, 0x81, 0x06, 0xC0, 0xC0};

constexpr HidMouseLayout boot = parseHidMouseLayout(BOOT_MOUSE, sizeof(BOOT_MOUSE));
static_assert(boot.valid && boot.reportId == 0 && boot.buttonCount == 3 && boot.buttonBitOffset == 0, "Boot: buttons");
static_assert(boot.x.bitOffset == 8 && boot.y.bitOffset == 16 && boot.wheel.bitOffset == 24 && boot.wheelPresent &&
              boot.x.bitSize == 8, "Boot: axes after the padding");

constexpr HidMouseLayout combo = parseHidMouseLayout(COMBO, sizeof(COMBO));
static_assert(combo.valid && combo.reportId == 2 && combo.buttonCount == 5, "Combo: mouse report found");
static_assert(combo.x.bitOffset == 8 && combo.x.bitSize == 12 && combo.y.bitOffset == 20 && combo.y.bitSize == 12 &&
              combo.wheel.bitOffset == 32, "Combo: offsets count per report ID");

static_assert(!parseHidMouseLayout(COMBO, 27).valid, "Keyboard only: no mouse");
static_assert(!parseHidMouseLayout(nullptr, 0).valid, "Empty descriptor");
static_assert(!parseHidMouseLayout(BOOT_MOUSE, 37).valid, "Descriptor cut off within the axes");

template <int N>
constexpr MouseReport decode(const HidMouseLayout &layout, const uint8_t (&data)[N], uint16_t len = N) {
    MouseReport report;
    if (!decodeMouseReport(layout, data, len, report)) report.buttons = 0xEE;  // marks a rejected report
    return report;
}
constexpr uint8_t BOOT_REPORT[] = {0x05, 0xFF, 0x7F, 0x80};
constexpr MouseReport bootReport = decode(boot, BOOT_REPORT);
static_assert(bootReport.buttons == 5 && bootReport.x == -1 && bootReport.y == 127 && bootReport.wheel == -128, "Boot report");
static_assert(decode(boot, BOOT_REPORT, 3).y == 127 && decode(boot, BOOT_REPORT, 3).wheel == 0, "Missing wheel byte reads as 0");
static_assert(decode(boot, BOOT_REPORT, 2).buttons == 0xEE, "Too short for Y: rejected");

constexpr uint8_t COMBO_REPORT[] = {0x02, 0x11, 0xFE, 0x0F, 0x80, 0x01};  // X = -2, Y = -2048
constexpr MouseReport comboReport = decode(combo, COMBO_REPORT);
static_assert(comboReport.buttons == 0x11 && comboReport.x == -2 && comboReport.y == -2048 && comboReport.wheel == 1,
              "12-bit axes are sign-extended");
constexpr uint8_t KEYBOARD_REPORT[] = {0x01, 0x00, 0x00, 0x04, 0x00, 0x00};
static_assert(decode(combo, KEYBOARD_REPORT).buttons == 0xEE, "Other report ID: rejected");
