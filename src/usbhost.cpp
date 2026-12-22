#include "usbhost.h"
#include "async_log.h"
#include "elapsed.h"
#include "hid_mouse.h"
#include "hub_watchdog.h"
#include "input_activity.h"
#include "mouse_buttons.h"
#include "mouse_settings.h"
#include "ps2devices.h"
#include "usb_keymap.h"
#include "usb/usb_host.h"

MyEspUsbHostClass MyEspUsbHost;

namespace {

// ── State per device ────────────────────────────────────────────────────────

const uint32_t MOUSE_SETTLE_MS = 3000;
const uint8_t BOOT_KEY_COUNT = 6;

// Input state of one connected USB device. Interface numbers are only unique
// within a device (behind a hub, keyboard and mouse usually both use interface
// 0), so everything here is looked up by device address.
// Only touched from EspUsbHost's client task, which runs all callbacks.
struct DeviceInputState {
    uint8_t address = 0;  // 0 = free slot

    // What the device held down in its last report.
    uint8_t modifiers = 0;
    uint8_t buttons = 0;
    uint8_t keys[BOOT_KEY_COUNT] = {};

    // Movement is ignored for a moment after connecting.
    bool settling = false;
    uint32_t connectedAt = 0;

    // Set once EspUsbHost's onMouse() has delivered a report for the mouse
    // interface; until then onHidInput() decodes mouse reports itself.
    bool libDeliversMouse = false;
    HidMouseLayout mouseLayout;
    MouseCurveMotion curveMotion;
};

DeviceInputState deviceStates[ESP_USB_HOST_MAX_DEVICES];

DeviceInputState *findDevice(uint8_t address) {
    if (address == 0) return nullptr;
    for (auto &dev : deviceStates) {
        if (dev.address == address) return &dev;
    }
    return nullptr;
}

DeviceInputState *findOrAddDevice(uint8_t address) {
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

bool anyDeviceKnown() {
    for (const auto &dev : deviceStates) {
        if (dev.address != 0) return true;
    }
    return false;
}

// ── Keyboard ────────────────────────────────────────────────────────────────

void forwardModifiers(DeviceInputState &dev, uint8_t modifiers) {
    const uint8_t changed = modifiers ^ dev.modifiers;
    for (uint8_t bit = 0; bit < 8; bit++) {
        if (!(changed & (1u << bit))) continue;
        const auto key = USBKeyCodeToPS2ScanCode(0xE0 + bit);  // same order as the bitmask
        if (modifiers & (1u << bit)) PS2Devices.KeyDown(key);
        else                         PS2Devices.KeyUp(key);
    }
    dev.modifiers = modifiers;
}

bool containsKey(const uint8_t *keys, uint8_t key) {
    for (uint8_t i = 0; i < BOOT_KEY_COUNT; i++) {
        if (keys[i] == key) return true;
    }
    return false;
}

// Slots below 4 are empty or error codes; slots >=0xE0 are a modifier's own
// keycode echoed into the array (handled via the bitmask), not a regular key.
bool isRegularKey(uint8_t key) { return key >= 4 && key < 0xE0; }

// Diff a boot-protocol 6-key array against the previous one of this device.
//
// Keys are deliberately not logged: every line ends up in a flash file, and what
// is typed does not belong there. InputActivity gives lightweight visibility.
void forwardKeys(DeviceInputState &dev, const uint8_t *keys) {
    for (uint8_t oldKey : dev.keys) {
        if (isRegularKey(oldKey) && !containsKey(keys, oldKey)) PS2Devices.KeyUp(USBKeyCodeToPS2ScanCode(oldKey));
    }
    for (uint8_t i = 0; i < BOOT_KEY_COUNT; i++) {
        const uint8_t newKey = keys[i];
        if (!isRegularKey(newKey) || containsKey(dev.keys, newKey)) continue;
        PS2Devices.KeyDown(USBKeyCodeToPS2ScanCode(newKey));
        InputActivity.RecordKey(newKey);
    }
    memcpy(dev.keys, keys, sizeof(dev.keys));
}

// Forwards the report if it is a keyboard report: a modifier bitmask, a reserved
// byte and up to six keycodes. Composite devices put a report-ID byte in front.
//
// We don't use EspUsbHost's own onKeyboard(), for two reasons confirmed on real
// hardware:
//  1. It only fires when one of the six keycode slots changes, so Shift, Ctrl or
//     Alt pressed on their own do nothing.
//  2. It silently drops the *entire* report whenever one of the six bytes is
//     >=0xE0 (see espUsbHostIsBootKeyboardReportValid()). Some keyboards echo a
//     held modifier's own keycode (e.g. 0xE1 for Left Shift) into that array, so
//     keys typed while holding Shift never arrived.
void forwardKeyboardReport(DeviceInputState &dev, const EspUsbHostHIDInput &input) {
    const uint8_t KEYBOARD_REPORT_ID = 0x01;  // ESP_USB_HOST_HID_REPORT_ID_KEYBOARD
    const uint8_t *report = nullptr;
    if (input.length >= 9 && input.data[0] == KEYBOARD_REPORT_ID) report = input.data + 1;
    else if (input.length >= 8 && input.protocol == 1) report = input.data;
    if (!report) return;

    forwardModifiers(dev, report[0]);

    // Keycodes 1-3 are error codes, not keys. A keyboard fills all six slots
    // with 1 (ErrorRollOver) while too many keys are held: keep the previous key
    // state until it sends a real report again.
    const uint8_t *keys = report + 2;
    const bool isError = keys[0] >= 1 && keys[0] <= 3;
    if (!isError) forwardKeys(dev, keys);
}

// ── Mouse ───────────────────────────────────────────────────────────────────

void forwardMouseButtons(DeviceInputState &dev, uint8_t buttons) {
    const uint8_t changed = buttons ^ dev.buttons;
    dev.buttons = buttons;
    for (uint8_t i = 0; i < MOUSE_BUTTON_COUNT; i++) {
        if (!(changed & (1u << i))) continue;
        if (buttons & (1u << i)) {
            InputActivity.RecordButtonEvent(i, "pressed");
            PS2Devices.PressMouseButton(MOUSE_BUTTONS[i].button);
        } else {
            InputActivity.RecordButtonEvent(i, "released");
            InputActivity.RecordClick(i);
            PS2Devices.ReleaseMouseButton(MOUSE_BUTTONS[i].button);
        }
    }
}

void forwardMouseMove(DeviceInputState &dev, int16_t x, int16_t y, int8_t wheel) {
    if (x == 0 && y == 0 && wheel == 0) return;
    if (dev.settling) {
        if (withinMillis(millis(), dev.connectedAt, MOUSE_SETTLE_MS)) return;
        dev.settling = false;
    }

    int32_t scaledX = 0, scaledY = 0;
    if (x != 0 || y != 0) {
        dev.curveMotion.transform(x, y, micros(), MouseSettings.GetSpeedPercent() / 100.0f, MouseSettings.GetCurve(),
                                  scaledX, scaledY);
    }

    // Sanity limit only (whole vector, so diagonals keep their direction). The
    // PS/2 side carries whatever does not fit into one packet over to the next.
    const int32_t MAX_STEP = 2000;
    const int32_t largest = max(abs(scaledX), abs(scaledY));
    if (largest > MAX_STEP) {
        scaledX = int32_t(int64_t(scaledX) * MAX_STEP / largest);
        scaledY = int32_t(int64_t(scaledY) * MAX_STEP / largest);
    }
    const int16_t ps2X = scaledX;
    const int16_t ps2Y = -scaledY;  // USB counts down as positive, PS/2 up

    if (ps2X != 0 || ps2Y != 0 || wheel != 0) PS2Devices.MoveMouse(ps2X, ps2Y, wheel);
    InputActivity.RecordMouseMove(x, y, wheel, ps2X, ps2Y);
}

// Single place where a decoded mouse report turns into PS/2 output, whichever
// callback it came from, so both share one button state.
void forwardMouseReport(DeviceInputState &dev, const uint8_t *rawData, size_t rawLength,
                        const MouseReport &fromLibrary, const MouseReport &report) {
    // Buttons PS/2 can't report must not create spurious press/release events.
    const uint8_t buttons = report.buttons & MOUSE_BUTTON_MASK;
    InputActivity.RecordRawReport(rawData, rawLength, fromLibrary, buttons);
    forwardMouseMove(dev, report.x, report.y, report.wheel);
    forwardMouseButtons(dev, buttons);
}

bool isMouseReport(const HidMouseLayout &layout, const EspUsbHostHIDInput &input) {
    return layout.valid && input.length > 0 && input.interfaceNumber == layout.interfaceNumber &&
           (layout.reportId == 0 || input.data[0] == layout.reportId);
}

// ── EspUsbHost callbacks ────────────────────────────────────────────────────

// Tell the PS/2 host that everything this device still holds is released.
// Without this, a key or button held while unplugging stays down on the PC.
void releaseHeldInputs(DeviceInputState &dev) {
    static const uint8_t NO_KEYS[BOOT_KEY_COUNT] = {};
    forwardKeys(dev, NO_KEYS);
    forwardModifiers(dev, 0);
    forwardMouseButtons(dev, 0);
}

void onDeviceConnected(const EspUsbHostDeviceInfo &info) {
    logAsync("[USB] Connected: " + String(info.product) + " VID=0x" + String(info.vid, HEX) + " PID=0x" +
             String(info.pid, HEX) + (info.isHub ? " (hub)" : ""));
    if (info.isHub) return;

    MyEspUsbHost.cachedAddress = info.address;
    MyEspUsbHost.cachedVid = info.vid;
    MyEspUsbHost.cachedPid = info.pid;
    strlcpy(MyEspUsbHost.cachedManufacturer, info.manufacturer, sizeof(MyEspUsbHost.cachedManufacturer));
    strlcpy(MyEspUsbHost.cachedProduct, info.product, sizeof(MyEspUsbHost.cachedProduct));

    auto *dev = findOrAddDevice(info.address);
    if (!dev) return;
    // The address may be reused without a disconnect having been seen.
    releaseHeldInputs(*dev);
    dev->libDeliversMouse = false;
    dev->curveMotion = {};
    dev->settling = true;
    dev->connectedAt = millis();
}

void onDeviceDisconnected(const EspUsbHostDeviceInfo &info) {
    if (auto *dev = findDevice(info.address)) {
        releaseHeldInputs(*dev);
        *dev = {};
    }
    logAsync("[USB] Disconnected: " + String(info.product) + " VID=0x" + String(info.vid, HEX) + " PID=0x" +
             String(info.pid, HEX) + (info.isHub ? " (hub)" : ""));

    if (MyEspUsbHost.cachedAddress == info.address) {
        MyEspUsbHost.cachedAddress = 0;
        MyEspUsbHost.cachedVid = 0;
        MyEspUsbHost.cachedPid = 0;
        MyEspUsbHost.cachedManufacturer[0] = '\0';
        MyEspUsbHost.cachedProduct[0] = '\0';
    }
    auto &hidDesc = MyEspUsbHost.hidDesc;
    if (hidDesc.address == info.address) {
        hidDesc.valid = false;
        hidDesc.isMouse = false;
        hidDesc.address = 0;
        hidDesc.length = 0;
        hidDesc.revision = hidDesc.revision + 1;
    }

    // The counters cover all devices; clear them with the last one.
    if (!anyDeviceKnown()) InputActivity.Reset();
}

void logMouseLayout(const HidMouseLayout &layout) {
    auto field = [](const HidMouseLayout::Field &f) { return String(f.bitSize) + "bit@" + String(f.bitOffset); };
    logAsync("[USB] Mouse layout: iface=" + String(layout.interfaceNumber) + " reportId=" + String(layout.reportId) +
             " buttons=" + String(layout.buttonCount) + "@bit" + String(layout.buttonBitOffset) +
             " X=" + field(layout.x) + " Y=" + field(layout.y) +
             (layout.wheelPresent ? " Wheel=" + field(layout.wheel) : String(" noWheel")));
}

// A device can have several HID interfaces (mouse + keyboard/media keys), each
// with its own descriptor. Only a descriptor that really contains a mouse may
// replace the stored mouse layout.
void onHidReportDescriptor(const EspUsbHostHIDReportDescriptor &desc) {
    const uint16_t len = (uint16_t)min((size_t)desc.length, (size_t)UINT16_MAX);
    HidMouseLayout layout = parseHidMouseLayout(desc.data, len);
    layout.interfaceNumber = desc.interfaceNumber;

    auto &hidDesc = MyEspUsbHost.hidDesc;
    if (layout.valid || !hidDesc.isMouse) {
        hidDesc.address = desc.address;
        hidDesc.isMouse = layout.valid;
        hidDesc.interfaceNumber = desc.interfaceNumber;
        hidDesc.length = (uint16_t)min((size_t)len, sizeof(hidDesc.data));
        memcpy(hidDesc.data, desc.data, hidDesc.length);
        hidDesc.valid = true;
        hidDesc.revision = hidDesc.revision + 1;
    }

    if (layout.valid) {
        if (auto *dev = findOrAddDevice(desc.address)) dev->mouseLayout = layout;
        logMouseLayout(layout);
    } else {
        logAsync("[USB] HID descriptor: iface=" + String(desc.interfaceNumber) + " len=" + String(desc.length) +
                 " (no mouse layout in this interface)");
    }
}

void onHidInput(const EspUsbHostHIDInput &input) {
    auto &hidDesc = MyEspUsbHost.hidDesc;
    if (hidDesc.address == input.address && hidDesc.interfaceNumber == input.interfaceNumber) {
        hidDesc.subClass = input.subclass;
        hidDesc.protocol = input.protocol;
    }

    auto *dev = findDevice(input.address);
    if (!dev || !input.data) return;

    // A report that the descriptor identifies as the mouse report is never a
    // keyboard report, whatever its first byte looks like.
    if (!isMouseReport(dev->mouseLayout, input)) {
        forwardKeyboardReport(*dev, input);
        return;
    }

    // Mouse reports normally arrive through onMouse() below. EspUsbHost only
    // calls that for reports it recognizes itself, though, so until it has done
    // so once for this mouse, decode the report here.
    MouseReport report;
    if (!dev->libDeliversMouse && decodeMouseReport(dev->mouseLayout, input.data, input.length, report)) {
        forwardMouseReport(*dev, input.data, input.length, report, report);
    }
}

void onMouse(const EspUsbHostMouseEvent &event) {
    auto *dev = findDevice(event.address);
    if (!dev) return;

    MouseReport fromLibrary;
    fromLibrary.x = event.x;
    fromLibrary.y = event.y;
    fromLibrary.wheel = (int8_t)constrain(event.wheel, -128, 127);
    fromLibrary.buttons = event.buttons;

    // Prefer our own decoding for the fields that the descriptor describes.
    MouseReport report = fromLibrary;
    const HidMouseLayout &layout = dev->mouseLayout;
    if (layout.valid && event.interfaceNumber == layout.interfaceNumber) {
        // From now on onHidInput() leaves this mouse to us, so that no report is
        // forwarded twice.
        dev->libDeliversMouse = true;
        MouseReport decoded;
        if (decodeMouseReport(layout, event.rawData, event.rawLength, decoded)) {
            report = decoded;
            // Not found by the parser, e.g. a wheel wrapped in a Push/Pop block.
            if (!layout.wheelPresent) report.wheel = fromLibrary.wheel;
            if (layout.buttonCount == 0) report.buttons = fromLibrary.buttons;
        }
    }
    forwardMouseReport(*dev, event.rawData, event.rawLength, fromLibrary, report);
}

}  // namespace

void MyEspUsbHostClass::init() {
    usb.setKeyboardLayout(ESP_USB_HOST_KEYBOARD_LAYOUT_DE_DE);
    usb.onDeviceConnected(onDeviceConnected);
    usb.onDeviceDisconnected(onDeviceDisconnected);
    usb.onHIDReportDescriptor(onHidReportDescriptor);
    usb.onHIDInput(onHidInput);
    usb.onMouse(onMouse);

    // No affinity is the library's documented default. It warns against pinning
    // the task to a core that is busy with other work.
    EspUsbHostConfig config;
    config.taskCore = tskNO_AFFINITY;
    const bool started = usb.begin(config);
    logAsync(started ? String("[USB] Host started (ready)")
                     : "[USB] Host FAILED to start/become ready, lastError=" + String(usb.lastErrorName()));
}

void MyEspUsbHostClass::recoverLostHub() {
    const uint32_t CHECK_INTERVAL_MS = 250;
    static HubWatchdog watchdog;
    static uint32_t lastCheck = 0;
    const uint32_t now = millis();
    if (withinMillis(now, lastCheck, CHECK_INTERVAL_MS)) return;
    lastCheck = now;

    // Fails until the host has been started.
    usb_host_lib_info_t hostInfo;
    if (usb_host_lib_info(&hostInfo) != ESP_OK) return;

    EspUsbHostDeviceInfo devices[ESP_USB_HOST_MAX_DEVICES];
    const size_t count = usb.getDevices(devices, ESP_USB_HOST_MAX_DEVICES);
    bool hasHub = false, hasOther = false;
    for (size_t i = 0; i < count; i++) (devices[i].isHub ? hasHub : hasOther) = true;

    switch (watchdog.update(now, hasHub, hasOther, count == 0 && hostInfo.num_devices == 0)) {
        case HubWatchdog::Action::NONE:
            break;
        case HubWatchdog::Action::POWER_OFF:
            logAsync("[USB] Hub has lost all devices, restarting the USB port");
            usb_host_lib_set_root_port_power(false);
            break;
        case HubWatchdog::Action::POWER_ON:
            if (usb_host_lib_set_root_port_power(true) == ESP_OK) watchdog.poweredOn();
            break;
        case HubWatchdog::Action::REBOOT:
            logAsync("[USB] USB port does not restart, rebooting");
            delay(2000);  // lets the log reach the flash
            ESP.restart();
            break;
    }
}

void MyEspUsbHostClass::DisplayInfo() {
    logAsync("[*] USB information:");
    EspUsbHostDeviceInfo devices[ESP_USB_HOST_MAX_DEVICES];
    const size_t deviceCount = usb.getDevices(devices, ESP_USB_HOST_MAX_DEVICES);
    if (deviceCount == 0) logAsync("  No devices connected");
    for (size_t d = 0; d < deviceCount; d++) {
        logAsync("  Device: VID=0x" + String(devices[d].vid, HEX) + " PID=0x" + String(devices[d].pid, HEX) + " " +
                 String(devices[d].product));
        EspUsbHostInterfaceInfo interfaces[ESP_USB_HOST_MAX_INTERFACES];
        const size_t count = usb.getInterfaces(devices[d].address, interfaces, ESP_USB_HOST_MAX_INTERFACES);
        for (size_t i = 0; i < count; i++) {
            logAsync("    IF " + String(interfaces[i].number) + " Class=0x" + String(interfaces[i].interfaceClass, HEX) +
                     " Sub=0x" + String(interfaces[i].interfaceSubClass, HEX) +
                     " Proto=0x" + String(interfaces[i].interfaceProtocol, HEX));
        }
    }
}
