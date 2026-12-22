#include "web_handlers.h"
#include "async_log.h"
#include "input_activity.h"
#include "mouse_buttons.h"
#include "mouse_settings.h"
#include "pmCommonLib.hpp"
#include "ps2_commands.h"
#include "ps2devices.h"
#include "usb_keymap.h"
#include "usbhost.h"
#include "web_page.h"

// ── Input: forms and requests ───────────────────────────────────────────────

static String postValue(AsyncWebServerRequest *request, const char *name, const String &fallback = "") {
    if (!request->hasParam(name, true)) return fallback;
    return request->getParam(name, true)->value();
}

static int16_t postInt(AsyncWebServerRequest *request, const char *name, const SettingRange &range, int fallback) {
    return range.clamp(postValue(request, name, String(fallback)).toInt());
}

static void sendError(AsyncWebServerRequest *request, int code, const char *message) {
    request->send(code, "text/plain", message);
}

static bool isWebKeyCodeSupported(uint8_t keycode) {
    if ((keycode >= 4 && keycode <= 49) ||
        (keycode >= 51 && keycode <= 57) ||
        (keycode >= 58 && keycode <= 99)) {
        return true;
    }
    return keycode == 0xE0 || keycode == 0xE1 || keycode == 0xE2 ||
           keycode == 0xE4 || keycode == 0xE5 || keycode == 0xE6;
}

// Returns the index into MOUSE_BUTTONS or -1. The page offers the first three.
static int parseMouseButton(const String &value) {
    if (value == "left") return 0;
    if (value == "right") return 1;
    if (value == "middle") return 2;
    return -1;
}

static void handleReboot(AsyncWebServerRequest *request) {
    request->send(200, "text/html",
        "<html><body><p>Rebooting&hellip;</p>"
        "<script>setTimeout(()=>location.href='/',6000)</script>"
        "</body></html>");
    delay(200);
    ESP.restart();
}

// The input handlers below do not log: every line is written to flash, which
// stalls code outside IRAM for a moment on each click, key or move. The activity
// cards show the same information.
static void handleKeyboardEvent(AsyncWebServerRequest *request) {
    const String text = postValue(request, "text");
    if (text.length() > 0) {
        ps2TypeText(text);
        request->redirect("/");
        return;
    }

    if (!request->hasParam("key", true)) return sendError(request, 400, "Missing keyboard text or key");
    const long keycode = postValue(request, "key").toInt();
    if (keycode < 0 || keycode > 255 || !isWebKeyCodeSupported((uint8_t)keycode)) {
        return sendError(request, 400, "Unsupported key code");
    }

    const auto key = USBKeyCodeToPS2ScanCode((uint8_t)keycode);
    const String action = postValue(request, "action", "tap");
    if (action == "down") ps2SendKey(KeyAction::DOWN, key);
    else if (action == "up") ps2SendKey(KeyAction::UP, key);
    else if (action == "tap") ps2SendKey(KeyAction::TAP, key);
    else return sendError(request, 400, "Unsupported keyboard action");

    InputActivity.RecordKey((uint8_t)keycode);
    request->redirect("/");
}

static void handleKeyboardSettings(AsyncWebServerRequest *request) {
    const String layout = postValue(request, "layout");
    if (layout != "us" && layout != "de") return sendError(request, 400, "Unsupported keyboard layout");
    PS2Devices.SetTextLayout(layout == "de" ? esp32_ps2dev::TextLayout::DE : esp32_ps2dev::TextLayout::US);
    if (!PS2Devices.SaveKeyboardSettings()) return sendError(request, 500, "Active until restart, but saving failed");
    request->redirect("/");
}

static void handleMouseMove(AsyncWebServerRequest *request) {
    const int16_t dx = postInt(request, "dx", WEB_MOVE, 0);
    const int16_t dy = postInt(request, "dy", WEB_MOVE, 0);
    const int8_t wheel = (int8_t)postInt(request, "wheel", WEB_WHEEL, 0);
    if (dx != 0 || dy != 0 || wheel != 0) {
        ps2MoveMouse(dx, dy, wheel);
        InputActivity.RecordMouseMove(dx, dy, wheel, dx, dy);
    }
    request->redirect("/");
}

static void handleMouseButton(AsyncWebServerRequest *request) {
    const int index = parseMouseButton(postValue(request, "button", "left"));
    if (index < 0) return sendError(request, 400, "Unsupported mouse button");
    const auto button = MOUSE_BUTTONS[index].button;

    const String action = postValue(request, "action", "click");
    if (action == "down") {
        ps2SendMouseButton(MouseButtonAction::PRESS, button);
        InputActivity.RecordButtonEvent(index, "pressed");
    } else if (action == "up") {
        ps2SendMouseButton(MouseButtonAction::RELEASE, button);
        InputActivity.RecordButtonEvent(index, "released");
        InputActivity.RecordClick(index);
    } else if (action == "click") {
        ps2SendMouseButton(MouseButtonAction::CLICK, button);
        InputActivity.RecordButtonEvent(index, "click");
        InputActivity.RecordClick(index);
    } else if (action == "doubleclick") {
        ps2SendMouseButton(MouseButtonAction::DOUBLE_CLICK, button);
        InputActivity.RecordButtonEvent(index, "double-click");
        InputActivity.RecordDoubleClick(index, PS2Devices.GetMouseDoubleClickGapMillis());
    } else {
        return sendError(request, 400, "Unsupported mouse button action");
    }
    request->redirect("/");
}

static void handleMouseEvent(AsyncWebServerRequest *request) {
    const String event = postValue(request, "event", "move");
    if (event == "move") handleMouseMove(request);
    else if (event == "button") handleMouseButton(request);
    else sendError(request, 400, "Unsupported mouse event");
}

static void handleMouseCurve(AsyncWebServerRequest *request) {
    const String action = postValue(request, "action");
    if (action != "test" && action != "save") return sendError(request, 400, "Invalid action");

    MouseCurve curve;
    curve.enabled = postValue(request, "enabled") == "1";
    for (int i = 0; i < MouseCurve::POINTS; ++i) {
        const String name = "g" + String(i);
        const String input = postValue(request, name.c_str());
        char *end = nullptr;
        const float gain = strtof(input.c_str(), &end);
        if (end == input.c_str() || *end || !MouseCurve::isValidGain(gain)) {
            const String message = "Gain must be between " + String(MouseCurve::MIN_GAIN) + " and " + String(MouseCurve::MAX_GAIN);
            return sendError(request, 400, message.c_str());
        }
        curve.gain[i] = gain;
    }
    MouseSettings.SetCurve(curve);
    if (action == "test") {
        request->send(200, "text/plain", "Active until restart; not saved");
    } else if (MouseSettings.Save()) {
        request->send(200, "text/plain", "Saved and active");
    } else {
        sendError(request, 500, "Active in RAM, but saving failed");
    }
}

static void handleMouseSettings(AsyncWebServerRequest *request) {
    MouseSettings.SetSpeedPercent(postInt(request, "speedPercent", MOUSE_SPEED_PERCENT, MouseSettings.GetSpeedPercent()));
    MouseSettings.clockHalfMicros =
        postInt(request, "clockHalf", MOUSE_CLOCK_HALF_MICROS, PS2Devices.GetMouseClockHalfPeriodMicros());
    MouseSettings.byteIntervalMicros =
        postInt(request, "byteInterval", MOUSE_BYTE_INTERVAL_MICROS, PS2Devices.GetMouseByteIntervalMicros());
    ps2SetMouseTiming(MouseSettings.clockHalfMicros, MouseSettings.byteIntervalMicros);
    if (!MouseSettings.Save()) return sendError(request, 500, "Mouse settings could not be saved");
    request->redirect("/");
}

// ── Output: page and status ─────────────────────────────────────────────────

static void handleRoot(AsyncWebServerRequest *request) {
    // Sent in small chunks directly from flash, without a copy in RAM.
    request->send(200, "text/html", (const uint8_t *)WEB_PAGE, sizeof(WEB_PAGE) - 1);
}

// Milliseconds since an event, or -1 if it has not happened yet (time 0).
static int64_t eventAge(unsigned long time) {
    return time == 0 ? -1 : (int64_t)(uint32_t)(millis() - time);
}

static String toHex(const uint8_t *data, size_t length) {
    static const char DIGITS[] = "0123456789ABCDEF";
    String hex;
    hex.reserve(length * 2);
    for (size_t i = 0; i < length; i++) {
        hex += DIGITS[data[i] >> 4];
        hex += DIGITS[data[i] & 0x0F];
    }
    return hex;
}

static void addTimingStats(JsonObject target, const esp32_ps2dev::PS2TimingStats &stats) {
    target["sent"] = stats.sent;
    target["dropped"] = stats.dropped;
    target["pending"] = stats.pending;
    target["maxQueueUs"] = stats.max_queue_us;
    target["maxTotalUs"] = stats.max_total_us;
}

static void addUsbDevices(JsonDocument &doc) {
    EspUsbHostDeviceInfo devices[ESP_USB_HOST_MAX_DEVICES];
    const size_t devCount = MyEspUsbHost.usb.getDevices(devices, ESP_USB_HOST_MAX_DEVICES);
    bool anyHid = false, hasKeyboard = false, hasMouse = false;

    JsonArray interfaces = doc["interfaces"].to<JsonArray>();
    for (size_t d = 0; d < devCount; d++) {
        EspUsbHostInterfaceInfo intfs[ESP_USB_HOST_MAX_INTERFACES];
        const size_t n = MyEspUsbHost.usb.getInterfaces(devices[d].address, intfs, ESP_USB_HOST_MAX_INTERFACES);
        for (size_t i = 0; i < n; i++) {
            JsonObject entry = interfaces.add<JsonObject>();
            entry["number"] = intfs[i].number;
            entry["cls"] = intfs[i].interfaceClass;
            entry["sub"] = intfs[i].interfaceSubClass;
            entry["proto"] = intfs[i].interfaceProtocol;
            if (intfs[i].interfaceClass != 0x03) continue;
            anyHid = true;
            if (intfs[i].interfaceProtocol == 0x01) hasKeyboard = true;
            if (intfs[i].interfaceProtocol == 0x02) hasMouse = true;
        }
    }
    // HID without a boot protocol does not say what it is: show both cards.
    const bool unknownHid = anyHid && !hasKeyboard && !hasMouse;
    doc["connected"] = devCount > 0;
    doc["hasKeyboard"] = hasKeyboard || unknownHid;
    doc["hasMouse"] = hasMouse || unknownHid;

    JsonObject device = doc["device"].to<JsonObject>();
    device["vid"] = MyEspUsbHost.cachedVid;
    device["pid"] = MyEspUsbHost.cachedPid;
    // String: copies the text, which a disconnect may clear at any time.
    device["product"] = String(MyEspUsbHost.cachedProduct);
    device["manufacturer"] = String(MyEspUsbHost.cachedManufacturer);
}

static void addSettings(JsonDocument &doc) {
    doc["layout"] = PS2Devices.GetTextLayout() == esp32_ps2dev::TextLayout::DE ? "de" : "us";
    JsonObject settings = doc["settings"].to<JsonObject>();
    settings["speed"] = MouseSettings.GetSpeedPercent();
    settings["clock"] = PS2Devices.GetMouseClockHalfPeriodMicros();
    settings["gap"] = PS2Devices.GetMouseByteIntervalMicros();

    const auto curve = MouseSettings.GetCurve();
    JsonObject curveJson = doc["curve"].to<JsonObject>();
    curveJson["enabled"] = curve.enabled;
    JsonArray gain = curveJson["gain"].to<JsonArray>();
    for (float value : curve.gain) gain.add(value);
    JsonArray speeds = curveJson["speeds"].to<JsonArray>();
    for (float value : MouseCurve::speed) speeds.add(value);
}

template <class T>
static void addRange(JsonObject target, const char *name, T min, T max) {
    target[name][0] = min;
    target[name][1] = max;
}

// Input limits, so that the page does not repeat them. The names of the first
// group are the IDs of the input fields.
static void addLimits(JsonDocument &doc) {
    JsonObject inputs = doc["limits"]["inputs"].to<JsonObject>();
    addRange(inputs, "speed", MOUSE_SPEED_PERCENT.min, MOUSE_SPEED_PERCENT.max);
    addRange(inputs, "clock", MOUSE_CLOCK_HALF_MICROS.min, MOUSE_CLOCK_HALF_MICROS.max);
    addRange(inputs, "gap", MOUSE_BYTE_INTERVAL_MICROS.min, MOUSE_BYTE_INTERVAL_MICROS.max);
    addRange(inputs, "dx", WEB_MOVE.min, WEB_MOVE.max);
    addRange(inputs, "dy", WEB_MOVE.min, WEB_MOVE.max);
    addRange(inputs, "wheel", WEB_WHEEL.min, WEB_WHEEL.max);
    addRange(doc["limits"].as<JsonObject>(), "gain", MouseCurve::MIN_GAIN, MouseCurve::MAX_GAIN);
    doc["limits"]["textBytes"] = PS2_MAX_TEXT_BYTES;
}

static void addActivity(JsonDocument &doc) {
    const auto &lastKey = InputActivity.key;
    JsonObject key = doc["key"].to<JsonObject>();
    key["age"] = eventAge(lastKey.time);
    key["code"] = (uint8_t)lastKey.keycode;
    key["total"] = (uint32_t)lastKey.totalPresses;

    const auto &lastMove = InputActivity.mouseMove;
    JsonObject move = doc["move"].to<JsonObject>();
    move["age"] = eventAge(lastMove.time);
    move["x"] = (int16_t)lastMove.x;
    move["y"] = (int16_t)lastMove.y;
    move["wheel"] = (int16_t)lastMove.wheel;
    move["ps2X"] = (int16_t)lastMove.ps2X;
    move["ps2Y"] = (int16_t)lastMove.ps2Y;
    move["totalX"] = (int32_t)lastMove.totalX;
    move["totalY"] = (int32_t)lastMove.totalY;
    move["totalPs2X"] = (int32_t)lastMove.totalPs2X;
    move["totalPs2Y"] = (int32_t)lastMove.totalPs2Y;
    move["totalWheel"] = (int32_t)lastMove.totalWheel;
    move["count"] = (uint32_t)lastMove.totalMoves;

    const auto &lastButton = InputActivity.mouseButton;
    JsonObject button = doc["button"].to<JsonObject>();
    button["age"] = eventAge(lastButton.time);
    button["text"] = String(lastButton.description);
    button["clicks"] = (uint32_t)lastButton.totalClicks;
    button["interval"] = (uint32_t)lastButton.lastClickIntervalMs;
    button["doubleAge"] = eventAge(lastButton.lastDoubleClickTime);
    button["doubleText"] = String(lastButton.doubleClickDescription);
    button["doubles"] = (uint32_t)lastButton.totalDoubleClicks;
}

static void addPs2State(JsonDocument &doc) {
    addTimingStats(doc["timing"]["keyboard"].to<JsonObject>(), PS2Devices.GetKeyboardTimingStats());
    addTimingStats(doc["timing"]["mouse"].to<JsonObject>(), PS2Devices.GetMouseTimingStats());

    JsonObject ps2 = doc["ps2"].to<JsonObject>();
    ps2["rate"] = PS2Devices.GetMouseSampleRate();
    ps2["interval"] = PS2Devices.GetMouseReportIntervalMs();
    ps2["clickMs"] = PS2Devices.GetMouseClickPressMillis();
    ps2["doubleGapMs"] = PS2Devices.GetMouseDoubleClickGapMillis();
    ps2["resolution"] = PS2Devices.GetMouseResolutionCode();
    ps2["scale"] = PS2Devices.GetMouseScaleCode();
    ps2["mode"] = PS2Devices.GetMouseModeCode();
    ps2["reporting"] = PS2Devices.IsMouseDataReportingEnabled();
    ps2["id"] = PS2Devices.GetMouseDeviceId();
}

static void addDescriptor(JsonDocument &doc, bool withData) {
    const auto &hidDesc = MyEspUsbHost.hidDesc;
    JsonObject descriptor = doc["descriptor"].to<JsonObject>();
    // Read before the data: if it changes meanwhile, the page asks again.
    descriptor["revision"] = (uint32_t)hidDesc.revision;
    descriptor["valid"] = hidDesc.valid;
    descriptor["iface"] = hidDesc.interfaceNumber;
    descriptor["sub"] = hidDesc.subClass;
    descriptor["proto"] = hidDesc.protocol;
    descriptor["length"] = hidDesc.length;
    if (withData) descriptor["hex"] = toHex(hidDesc.data, hidDesc.length);
}

static void addRawReports(JsonDocument &doc) {
    const uint8_t size = InputActivityClass::RAW_LOG_SIZE;
    const uint8_t head = InputActivity.rawHead;
    JsonArray raw = doc["raw"].to<JsonArray>();
    for (uint8_t i = 0; i < size; i++) {  // newest first
        const auto entry = InputActivity.rawLog[(head + size - 1 - i) % size];
        if (entry.time == 0) continue;
        JsonObject row = raw.add<JsonObject>();
        row["age"] = eventAge(entry.time);
        row["length"] = entry.length;
        row["data"] = toHex(entry.data, entry.length);
        row["x"] = entry.fromLibrary.x;
        row["y"] = entry.fromLibrary.y;
        row["wheel"] = entry.fromLibrary.wheel;
        row["buttons"] = entry.fromLibrary.buttons;
        row["decoded"] = entry.decodedButtons;
    }
}

// Everything the page shows. Rarely needed parts only on request:
// ?descriptor=1 adds the HID descriptor bytes, ?raw=1 the last raw reports.
static void handleStatus(AsyncWebServerRequest *request) {
    JsonDocument doc;
    doc["host"] = String(WiFi.getHostname());
    doc["uptime"] = millis();
    addUsbDevices(doc);
    addSettings(doc);
    addLimits(doc);
    addActivity(doc);
    addPs2State(doc);
    addDescriptor(doc, request->hasParam("descriptor"));
    if (request->hasParam("raw")) addRawReports(doc);

    String json;
    json.reserve(measureJson(doc) + 1);
    serializeJson(doc, json);
    AsyncWebServerResponse *response = request->beginResponse(200, "application/json", json);
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
}

void registerWebRoutes() {
    // The server also matches prefixes and takes the first hit: a longer path
    // comes before its own prefix, "/" last. pmCommonLib.Start() has registered
    // /config before.
    auto &server = pmCommonLib.WebServer;
    server.RegisterOn("/reboot", handleReboot, HTTP_POST);
    server.RegisterOn("/ps2/keyboard/settings", handleKeyboardSettings, HTTP_POST);
    server.RegisterOn("/ps2/keyboard", handleKeyboardEvent, HTTP_POST);
    server.RegisterOn("/ps2/mouse/curve", handleMouseCurve, HTTP_POST);
    server.RegisterOn("/ps2/mouse/settings", handleMouseSettings, HTTP_POST);
    server.RegisterOn("/ps2/mouse/timing", handleMouseSettings, HTTP_POST);  // former name
    server.RegisterOn("/ps2/mouse", handleMouseEvent, HTTP_POST);
    server.RegisterOn("/api/status", handleStatus, HTTP_GET);
    server.RegisterOn("/", handleRoot, HTTP_GET);
}
