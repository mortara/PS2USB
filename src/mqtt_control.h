#pragma once

// Home Assistant buttons and text field that control the adapter over MQTT.
// Call between pmCommonLib.Setup() and pmCommonLib.Start().
void setupMqttControl();
// Call regularly: announces the controls after every (re)connect.
void updateMqttControl();
