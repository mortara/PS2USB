#include "Webserver/webserver.hpp"
#include "ps2devices.h"
#include "usbhost.h"
#include "main.h"
#include "web_page.h"


String postValue(AsyncWebServerRequest *request, const char *name, const String& fallback = "") {
    if (!request->hasParam(name, true)) return fallback;
    return request->getParam(name, true)->value();
}

int postInt(AsyncWebServerRequest *request, const char *name, int fallback, int minValue, int maxValue) {
    int value = postValue(request, name, String(fallback)).toInt();
    if (value < minValue) return minValue;
    if (value > maxValue) return maxValue;
    return value;
}

bool isWebKeyCodeSupported(uint8_t keycode) {
    if ((keycode >= 4 && keycode <= 49) ||
        (keycode >= 51 && keycode <= 57) ||
        (keycode >= 58 && keycode <= 99)) {
        return true;
    }
    return keycode == 0xE0 || keycode == 0xE1 || keycode == 0xE2 ||
           keycode == 0xE4 || keycode == 0xE5 || keycode == 0xE6;
}

bool parseMouseButton(const String& value, esp32_ps2dev::PS2Mouse::Button& button, const char *&label) {
    if (value == "left") {
        button = esp32_ps2dev::PS2Mouse::Button::LEFT;
        label = "Left";
        return true;
    }
    if (value == "right") {
        button = esp32_ps2dev::PS2Mouse::Button::RIGHT;
        label = "Right";
        return true;
    }
    if (value == "middle") {
        button = esp32_ps2dev::PS2Mouse::Button::MIDDLE;
        label = "Middle";
        return true;
    }
    return false;
}

uint8_t mouseButtonIndex(esp32_ps2dev::PS2Mouse::Button button) {
    if (button == esp32_ps2dev::PS2Mouse::Button::LEFT) return 0;
    if (button == esp32_ps2dev::PS2Mouse::Button::RIGHT) return 1;
    if (button == esp32_ps2dev::PS2Mouse::Button::MIDDLE) return 2;
    return 0xFF;
}

void handleReboot(AsyncWebServerRequest *request) {
    request->send(200, "text/html",
        "<html><body><p>Rebooting&hellip;</p>"
        "<script>setTimeout(()=>location.href='/',6000)</script>"
        "</body></html>");
    delay(200);
    ESP.restart();
}

// The input handlers below do not log: every line is written to flash, which
// stalls code outside IRAM for a moment on each click, key or move. The activity cards show the same information.
void handleKeyboardEvent(AsyncWebServerRequest *request) {
    String text = postValue(request, "text");
    if (text.length() > 0) {
        PS2Cmd cmd;
        cmd.type = PS2CmdType::TYPE_TEXT;
        strncpy(cmd.text, text.c_str(), sizeof(cmd.text) - 1);
        cmd.text[sizeof(cmd.text) - 1] = '\0';
        ps2Enqueue(cmd);
        request->redirect("/");
        return;
    }

    if (!request->hasParam("key", true)) {
        request->send(400, "text/plain", "Missing keyboard text or key");
        return;
    }

    int keyParam = postValue(request, "key").toInt();
    if (keyParam < 0 || keyParam > 255 || !isWebKeyCodeSupported((uint8_t)keyParam)) {
        request->send(400, "text/plain", "Unsupported key code");
        return;
    }

    uint8_t keycode = (uint8_t)keyParam;
    auto key = USBKeyCodeToPS2ScanCode(keycode);
    String action = postValue(request, "action", "tap");

    PS2Cmd cmd;
    if (action == "down") {
        cmd.type = PS2CmdType::KEY_DOWN; cmd.key.key = key;
        ps2Enqueue(cmd);
    } else if (action == "up") {
        cmd.type = PS2CmdType::KEY_UP; cmd.key.key = key;
        ps2Enqueue(cmd);
    } else if (action == "tap") {
        // One command, so a full queue can't drop the release only.
        cmd.type = PS2CmdType::KEY_TAP; cmd.key.key = key;
        ps2Enqueue(cmd);
    } else {
        request->send(400, "text/plain", "Unsupported keyboard action");
        return;
    }

    MyEspUsbHost.lastKey.time = millis();
    MyEspUsbHost.lastKey.keycode = keycode;
    MyEspUsbHost.lastKey.totalPresses = MyEspUsbHost.lastKey.totalPresses + 1;
    request->redirect("/");
}

void handleKeyboardSettings(AsyncWebServerRequest *request) {
    const String layout = postValue(request, "layout");
    if (layout != "us" && layout != "de") {
        request->send(400, "text/plain", "Unsupported keyboard layout");
        return;
    }
    PS2Devices.SetTextLayout(layout == "de" ? esp32_ps2dev::TextLayout::DE : esp32_ps2dev::TextLayout::US);
    if (!PS2Devices.SaveKeyboardSettings()) {
        request->send(500, "text/plain", "Active until restart, but saving failed");
        return;
    }
    request->redirect("/");
}

void handleMouseEvent(AsyncWebServerRequest *request) {
    String event = postValue(request, "event", "move");

    if (event == "move") {
        int16_t dx = (int16_t)postInt(request, "dx", 0, -500, 500);
        int16_t dy = (int16_t)postInt(request, "dy", 0, -500, 500);
        int8_t wheel = (int8_t)postInt(request, "wheel", 0, -20, 20);

        if (dx != 0 || dy != 0 || wheel != 0) {
            PS2Cmd cmd;
            cmd.type = PS2CmdType::MOUSE_MOVE;
            cmd.move.x = dx; cmd.move.y = dy; cmd.move.wheel = wheel;
            ps2Enqueue(cmd);
            MyEspUsbHost.lastMouseMove.time = millis();
            MyEspUsbHost.lastMouseMove.x = dx;
            MyEspUsbHost.lastMouseMove.y = dy;
            MyEspUsbHost.lastMouseMove.wheel = wheel;
            MyEspUsbHost.lastMouseMove.ps2X = dx;
            MyEspUsbHost.lastMouseMove.ps2Y = dy;
            MyEspUsbHost.lastMouseMove.totalX += dx;
            MyEspUsbHost.lastMouseMove.totalY += dy;
            MyEspUsbHost.lastMouseMove.totalPs2X += dx;
            MyEspUsbHost.lastMouseMove.totalPs2Y += dy;
            MyEspUsbHost.lastMouseMove.totalWheel += wheel;
            MyEspUsbHost.lastMouseMove.totalMoves = MyEspUsbHost.lastMouseMove.totalMoves + 1;
        }

        request->redirect("/");
        return;
    }

    if (event == "button") {
        esp32_ps2dev::PS2Mouse::Button button;
        const char *label = "";
        if (!parseMouseButton(postValue(request, "button", "left"), button, label)) {
            request->send(400, "text/plain", "Unsupported mouse button");
            return;
        }

        String action = postValue(request, "action", "click");
        PS2Cmd cmd;
        cmd.mouseBtn.button = button;
        if (action == "down") {
            cmd.type = PS2CmdType::MOUSE_PRESS;
            ps2Enqueue(cmd);
            MyEspUsbHost.RecordMouseButtonEvent(label, "pressed");
        } else if (action == "up") {
            cmd.type = PS2CmdType::MOUSE_RELEASE;
            ps2Enqueue(cmd);
            MyEspUsbHost.RecordMouseButtonEvent(label, "released");
            MyEspUsbHost.RecordMouseClick(mouseButtonIndex(button));
        } else if (action == "click") {
            cmd.type = PS2CmdType::MOUSE_CLICK;
            ps2Enqueue(cmd);
            MyEspUsbHost.RecordMouseButtonEvent(label, "click");
            MyEspUsbHost.RecordMouseClick(mouseButtonIndex(button));
        } else if (action == "doubleclick") {
            cmd.type = PS2CmdType::MOUSE_DOUBLE_CLICK;
            ps2Enqueue(cmd);
            MyEspUsbHost.RecordMouseButtonEvent(label, "double-click");
            MyEspUsbHost.RecordMouseDoubleClick(mouseButtonIndex(button), PS2Devices.GetMouseDoubleClickGapMillis());
        } else {
            request->send(400, "text/plain", "Unsupported mouse button action");
            return;
        }
        request->redirect("/");
        return;
    }

    request->send(400, "text/plain", "Unsupported mouse event");
}

#include "mousecurve_web.hpp"

void handleMouseSettings(AsyncWebServerRequest *request) {
    uint16_t clockHalf = (uint16_t)postInt(request, "clockHalf", PS2Devices.GetMouseClockHalfPeriodMicros(), 30, 80);
    uint16_t byteInterval = (uint16_t)postInt(request, "byteInterval", PS2Devices.GetMouseByteIntervalMicros(), 50, 2000);
    uint16_t speedPercent = (uint16_t)postInt(request, "speedPercent", MyEspUsbHost.GetMouseSpeedPercent(), 25, 200);

    MyEspUsbHost.mouseClockHalfMicros = clockHalf;
    MyEspUsbHost.mouseByteIntervalMicros = byteInterval;
    MyEspUsbHost.SetMouseSpeedPercent(speedPercent);
    bool saved = MyEspUsbHost.SaveMouseSettings();

    PS2Cmd cmd;
    cmd.type = PS2CmdType::SET_MOUSE_TIMING;
    cmd.mouseTiming.clockHalfMicros = clockHalf;
    cmd.mouseTiming.byteIntervalMicros = byteInterval;
    ps2Enqueue(cmd);

    logAsync("[WEB] Mouse settings speed=" + String(speedPercent) +
                    "% clockHalf=" + String(clockHalf) +
                    "us byteInterval=" + String(byteInterval) + "us");
    if (!saved) {
        request->send(500, "text/plain", "Mouse settings could not be saved");
        return;
    }
    request->redirect("/");
}

void handleMouseTiming(AsyncWebServerRequest *request) {
    handleMouseSettings(request);
}

void handleRoot(AsyncWebServerRequest *request) {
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
    settings["speed"] = MyEspUsbHost.GetMouseSpeedPercent();
    settings["clock"] = PS2Devices.GetMouseClockHalfPeriodMicros();
    settings["gap"] = PS2Devices.GetMouseByteIntervalMicros();

    const auto curve = MyEspUsbHost.GetMouseCurve();
    JsonObject curveJson = doc["curve"].to<JsonObject>();
    curveJson["enabled"] = curve.enabled;
    JsonArray gain = curveJson["gain"].to<JsonArray>();
    for (float value : curve.gain) gain.add(value);
}

static void addActivity(JsonDocument &doc) {
    const auto &lastKey = MyEspUsbHost.lastKey;
    JsonObject key = doc["key"].to<JsonObject>();
    key["age"] = eventAge(lastKey.time);
    key["code"] = (uint8_t)lastKey.keycode;
    key["total"] = (uint32_t)lastKey.totalPresses;

    const auto &lastMove = MyEspUsbHost.lastMouseMove;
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

    const auto &lastButton = MyEspUsbHost.lastMouseButton;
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
    const uint8_t size = MyEspUsbHostClass::MOUSE_RAW_LOG_SIZE;
    const uint8_t head = MyEspUsbHost.mouseRawHead;
    JsonArray raw = doc["raw"].to<JsonArray>();
    for (uint8_t i = 0; i < size; i++) {  // newest first
        const auto entry = MyEspUsbHost.mouseRawLog[(head + size - 1 - i) % size];
        if (entry.time == 0) continue;
        JsonObject row = raw.add<JsonObject>();
        row["age"] = eventAge(entry.time);
        row["length"] = entry.rawLen;
        row["data"] = toHex(entry.rawData, entry.rawLen);
        row["x"] = entry.libX;
        row["y"] = entry.libY;
        row["wheel"] = entry.libWheel;
        row["buttons"] = entry.libButtons;
        row["decoded"] = entry.decodedButtons;
    }
}

// Everything the page shows. Rarely needed parts only on request:
// ?descriptor=1 adds the HID descriptor bytes, ?raw=1 the last raw reports.
void handleStatus(AsyncWebServerRequest *request) {
    JsonDocument doc;
    doc["host"] = String(WiFi.getHostname());
    doc["uptime"] = millis();
    addUsbDevices(doc);
    addSettings(doc);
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
