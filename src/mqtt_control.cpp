#include "mqtt_control.h"
#include "async_log.h"
#include "pmCommonLib.hpp"
#include "ps2_commands.h"
#include "usbhost.h"

static const int16_t MOVE_STEP = 10;

static void onButton(const String &topic) {
    if (topic == "homeassistant/button/PS2Adapter_Mouse/LEFT") ps2MoveMouse(-MOVE_STEP, 0, 0);
    else if (topic == "homeassistant/button/PS2Adapter_Mouse/RIGHT") ps2MoveMouse(MOVE_STEP, 0, 0);
    else if (topic == "homeassistant/button/PS2Adapter_Mouse/UP") ps2MoveMouse(0, MOVE_STEP, 0);
    else if (topic == "homeassistant/button/PS2Adapter_Mouse/DOWN") ps2MoveMouse(0, -MOVE_STEP, 0);
    else if (topic == "homeassistant/button/PS2Adapter_Adapter/INFO") MyEspUsbHost.DisplayInfo();
    else if (topic == "homeassistant/button/PS2Adapter_Adapter/REBOOT") ESP.restart();
}

static void onMessage(char *topicName, byte *payload, unsigned int length) {
    const String topic(topicName);
    String message;
    message.concat((const char *)payload, length);

    if (message == "PRESS") onButton(topic);
    else if (topic == "homeassistant/text/PS2Adapter_Keyboard/INPUT") ps2TypeText(message);

    // Not the payload: text sent to the keyboard may be a password, and the log
    // is stored in flash.
    logAsync("[MQTT] " + topic + " (" + String(length) + " bytes)");
}

void setupMqttControl() {
    pmCommonLib.MQTTConnector.ConfigureCallback(onMessage);
    pmCommonLib.MQTTConnector.ConfigureDevice("PS2Adapter", "MK1", "Patrick Mortara");
}

void updateMqttControl() {
    // The broker forgets our subscriptions when the connection is lost, so set
    // the controls up again after every reconnect.
    static bool announced = false;
    auto &mqtt = pmCommonLib.MQTTConnector;
    if (!mqtt.isActive()) {
        announced = false;
        return;
    }
    if (announced) return;
    mqtt.SetupButton("REBOOT", "Adapter", "", "");
    mqtt.SetupButton("LEFT", "Mouse", "", "");
    mqtt.SetupButton("RIGHT", "Mouse", "", "");
    mqtt.SetupButton("UP", "Mouse", "", "");
    mqtt.SetupButton("DOWN", "Mouse", "", "");
    mqtt.SetupButton("INFO", "Adapter", "", "");
    mqtt.SetupText("INPUT", "Keyboard", "", "");
    announced = true;
}
