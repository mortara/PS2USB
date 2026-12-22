#pragma once
#include <stdint.h>
#include "elapsed.h"

// Notices when the USB host driver has given up on a hub, and decides when to
// restart the root port.
//
// After a single failed status transfer of a hub, ESP-IDF (ext_hub.c,
// device_error()) drops all devices behind it at once and then only waits for the
// hub to be unplugged. The hub itself stays listed. Switching the root port off
// and on has the same effect as replugging it.
//
// This looks the same as someone unplugging all devices from the hub. A restart
// does no harm then, and is not repeated endlessly.
class HubWatchdog {
public:
    enum class Action : uint8_t { NONE, POWER_OFF, POWER_ON, REBOOT };

    static constexpr uint32_t LOST_MS = 1500;    // without devices before the first restart
    static constexpr uint32_t RETRY_MS = 10000;  // same after a restart, enumeration takes a while
    static constexpr uint32_t SETTLE_MS = 500;   // between release of all devices and power on
    static constexpr uint32_t STUCK_MS = 10000;  // port off for too long
    static constexpr int MAX_ATTEMPTS = 3;

    // Call regularly. hub: a hub is listed; devices: anything else is listed;
    // released: the driver holds no device at all.
    // POWER_ON is repeated until poweredOn() reports success.
    constexpr Action update(uint32_t now, bool hub, bool devices, bool released) {
        if (portOff) return updatePortOff(now, released);

        if (devices) {
            hadDevices = true;
            waiting = false;
            attempts = 0;
            return Action::NONE;
        }
        if (!hub || !hadDevices) {
            waiting = false;
            return Action::NONE;
        }
        if (!waiting) {
            waiting = true;
            since = now;
            return Action::NONE;
        }
        if (withinMillis(now, since, attempts == 0 ? LOST_MS : RETRY_MS)) return Action::NONE;

        waiting = false;
        if (attempts >= MAX_ATTEMPTS) {
            hadDevices = false;
            attempts = 0;
            return Action::NONE;
        }
        attempts++;
        portOff = true;
        offSince = now;
        return Action::POWER_OFF;
    }

    constexpr void poweredOn() {
        portOff = false;
        waiting = false;
    }

private:
    constexpr Action updatePortOff(uint32_t now, bool released) {
        if (!withinMillis(now, offSince, STUCK_MS)) return Action::REBOOT;
        if (!released) {
            waiting = false;
            return Action::NONE;
        }
        if (!waiting) {
            waiting = true;
            since = now;
        }
        return withinMillis(now, since, SETTLE_MS) ? Action::NONE : Action::POWER_ON;
    }

    bool hadDevices = false;
    bool portOff = false;
    bool waiting = false;  // 'since' is valid
    uint32_t since = 0;
    uint32_t offSince = 0;
    int attempts = 0;
};
