#pragma once
#include <Arduino.h>
#include "EspUsbHost.h"

// Receives USB keyboard and mouse input and forwards it to PS2Devices.
class MyEspUsbHostClass {
public:
    EspUsbHost usb;

    // Last connected device that is not a hub, 0/empty if there is none.
    uint8_t cachedAddress = 0;
    uint16_t cachedVid = 0;
    uint16_t cachedPid = 0;
    char cachedManufacturer[64] = {};
    char cachedProduct[64] = {};

    // HID report descriptor, captured when a device connects.
    struct HidDescInfo {
        volatile uint32_t revision = 0;  // changes with every update
        uint8_t  address = 0;
        bool     isMouse = false;
        uint8_t  interfaceNumber = 0;
        uint8_t  subClass = 0;     // known with the first input report
        uint8_t  protocol = 0;     // same
        uint16_t length = 0;
        uint8_t  data[512] = {};
        bool     valid = false;
    } hidDesc;

    // Registers the callbacks and starts the library's own task.
    void init();
    // Restarts the USB port if a hub has lost its devices. Call from loop().
    void recoverLostHub();
    void DisplayInfo();
};

extern MyEspUsbHostClass MyEspUsbHost;
