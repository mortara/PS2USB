#include <Arduino.h>
#include "access_control.h"
#include "async_log.h"
#include "mouse_settings.h"
#include "mqtt_control.h"
#include "pmCommonLib.hpp"
#include "ps2_commands.h"
#include "ps2devices.h"
#include "usbhost.h"
#include "web_handlers.h"

// Lindy cable
// 1: Data   -> yellow
// 2: Unused -> orange
// 3: GND    -> green
// 4: VCC    -> red
// 5: Clock  -> black
// 6: Unused -> brown
static const int MOUSE_CLK = 17;
static const int MOUSE_DATA = 16;
static const int KEYBOARD_CLK = 5;
static const int KEYBOARD_DATA = 4;

// DIP switches connect the pin to GND when set to ON. The fourth is unused.
static const int SWITCH_OTA_ONLY = 38;
static const int SWITCH_SWAP_CABLES = 39;
static const int SWITCH_NO_NETWORK = 40;
static const int SWITCH_UNUSED = 41;

// Fixed by the USB peripheral of the ESP32-S3.
static const int USB_D_MINUS = 19;
static const int USB_D_PLUS = 20;

static bool isSwitchOn(int pin) { return digitalRead(pin) == LOW; }

// Pin names for the debug page (/config/debug.html). Call before
// pmCommonLib.Setup(). EnableDebugMode() is left out on purpose: the page only
// looks. Its debug mode needs the PS/2 and USB setup to wait for
// pmCommonLib.Setup(), but the PC looks for a keyboard right after power-on.
static void nameDebugPins(bool cablesSwapped) {
    auto &debug = pmCommonLib.Debug;
    debug.NamePin(MOUSE_CLK, cablesSwapped ? "PS/2 keyboard CLK (swapped)" : "PS/2 mouse CLK", true);
    debug.NamePin(MOUSE_DATA, cablesSwapped ? "PS/2 keyboard DATA (swapped)" : "PS/2 mouse DATA", true);
    debug.NamePin(KEYBOARD_CLK, cablesSwapped ? "PS/2 mouse CLK (swapped)" : "PS/2 keyboard CLK", true);
    debug.NamePin(KEYBOARD_DATA, cablesSwapped ? "PS/2 mouse DATA (swapped)" : "PS/2 keyboard DATA", true);
    debug.NamePin(USB_D_MINUS, "USB D-", true);
    debug.NamePin(USB_D_PLUS, "USB D+", true);
    debug.NamePin(SWITCH_OTA_ONLY, "DIP: OTA only (low = on)", true);
    debug.NamePin(SWITCH_SWAP_CABLES, "DIP: swap cables (low = on)", true);
    debug.NamePin(SWITCH_NO_NETWORK, "DIP: no network (low = on)", true);
    debug.NamePin(SWITCH_UNUSED, "DIP: unused (low = on)", true);
}

// Everything that uses the network: OTA, web server, WebSerial, MQTT.
static void networkTask(void *) {
    pmCommonLib.Setup();
    setupAccessControl();
    setupMqttControl();
    MouseSettings.Load();
    ps2SetMouseTiming(MouseSettings.clockHalfMicros, MouseSettings.byteIntervalMicros);
    PS2Devices.LoadKeyboardSettings();
    pmCommonLib.Start();
    registerWebRoutes();

    for (;;) {
        delay(50);
        pmCommonLib.Loop();
        pmCommonLib.Debug.Loop();
        updateMqttControl();
    }
}

// Sets up PS/2 and USB, then runs the commands from the web page and MQTT.
static void inputTask(void *) {
    if (PS2Devices.CablesSwapped) {
        PS2Devices.InitKeyboard(MOUSE_CLK, MOUSE_DATA);
        PS2Devices.InitMouse(KEYBOARD_CLK, KEYBOARD_DATA);
    } else {
        PS2Devices.InitKeyboard(KEYBOARD_CLK, KEYBOARD_DATA);
        PS2Devices.InitMouse(MOUSE_CLK, MOUSE_DATA);
    }
    MyEspUsbHost.init();
    runPs2Commands();
}

void setup() {
    initPs2Commands();
    Serial.begin(115200);
    startAsyncLog();
    Serial.printf("PS2USB, SDK %s\r\n", ESP.getSdkVersion());

    for (int pin : {SWITCH_OTA_ONLY, SWITCH_SWAP_CABLES, SWITCH_NO_NETWORK, SWITCH_UNUSED}) pinMode(pin, INPUT_PULLUP);
    const bool otaOnly = isSwitchOn(SWITCH_OTA_ONLY);
    const bool swapCables = isSwitchOn(SWITCH_SWAP_CABLES);
    const bool noNetwork = isSwitchOn(SWITCH_NO_NETWORK);
    Serial.printf("DIP switches: OTA only=%d, swap cables=%d, no network=%d\r\n", otaOnly, swapCables, noNetwork);

    nameDebugPins(swapCables);

    if (otaOnly) {
        pmCommonLib.Setup(false, false, true, false);
        pmCommonLib.OTAHandler.OTAOnly = true;
        setupAccessControl();
        pmCommonLib.Start();
        return;
    }

    PS2Devices.CablesSwapped = swapCables;
    xTaskCreatePinnedToCore(inputTask, "input", 10000, nullptr, 5, nullptr, 1);
    if (!noNetwork) xTaskCreatePinnedToCore(networkTask, "network", 10000, nullptr, 0, nullptr, 0);
}

// Single-key commands on the serial console and WebSerial.
static void handleDebugKeys() {
    const char key = Serial.available() > 0 ? (char)Serial.read() : pmCommonLib.WebSerial.GetInput();
    switch (key) {
        case 'i':
            MyEspUsbHost.DisplayInfo();
            break;
        case 'I':
            pmCommonLib.WiFiManager.DisplayInfo();
            break;
        case 'R':
            logAsync("Resetting WiFi and starting captive portal ...");
            pmCommonLib.WiFiManager.Disconnect();
            pmCommonLib.WiFiManager.StartCaptivePortal();
            break;
        case 'w':
            PS2Devices.MoveMouse(0, 10, 0);
            logAsync("w");
            break;
        case 's':
            PS2Devices.MoveMouse(0, -10, 0);
            logAsync("s");
            break;
        case 'a':
            PS2Devices.MoveMouse(-10, 0, 0);
            logAsync("a");
            break;
        case 'd':
            PS2Devices.MoveMouse(10, 0, 0);
            logAsync("d");
            break;
    }
}

void loop() {
    if (pmCommonLib.OTAHandler.OTAOnly) {
        pmCommonLib.Loop();
        pmCommonLib.Debug.Loop();
        return;
    }
    handleDebugKeys();
    MyEspUsbHost.recoverLostHub();
    // Without a pause this loop would keep core 1 busy with nothing but polling.
    delay(10);
}
