#include "../src/hub_watchdog.h"

using Action = HubWatchdog::Action;

namespace {

const uint32_t LOST = HubWatchdog::LOST_MS;
const uint32_t RETRY = HubWatchdog::RETRY_MS;
const uint32_t SETTLE = HubWatchdog::SETTLE_MS;
const uint32_t STUCK = HubWatchdog::STUCK_MS;

// A hub with keyboard and mouse, both lost at 'now'.
constexpr HubWatchdog lostAt(uint32_t now) {
    HubWatchdog dog;
    dog.update(now - 1, true, true, false);
    dog.update(now, true, false, false);
    return dog;
}

constexpr bool recovers(uint32_t t) {
    HubWatchdog dog = lostAt(t);
    if (dog.update(t + LOST - 1, true, false, false) != Action::NONE) return false;
    if (dog.update(t + LOST, true, false, false) != Action::POWER_OFF) return false;
    t += LOST;
    // The port stays off until the driver has released everything, plus a pause.
    if (dog.update(t + 100, true, false, false) != Action::NONE) return false;
    if (dog.update(t + 200, false, false, true) != Action::NONE) return false;
    if (dog.update(t + 200 + SETTLE - 1, false, false, true) != Action::NONE) return false;
    // Repeated until the driver has accepted it.
    if (dog.update(t + 200 + SETTLE, false, false, true) != Action::POWER_ON) return false;
    if (dog.update(t + 300 + SETTLE, false, false, true) != Action::POWER_ON) return false;
    dog.poweredOn();
    return dog.update(t + 400 + SETTLE, true, true, false) == Action::NONE;
}
static_assert(recovers(10000), "Restarts the port after all devices were lost");
static_assert(recovers(0xFFFFFF00u), "Also across the wrap of millis()");

constexpr bool leavesHealthyHubAlone() {
    HubWatchdog dog;
    for (uint32_t t = 0; t < 100000; t += 1000) {
        if (dog.update(t, true, true, false) != Action::NONE) return false;
    }
    return true;
}
static_assert(leavesHealthyHubAlone(), "No action while devices are present");

constexpr bool leavesEmptyHubAlone() {
    HubWatchdog dog;
    for (uint32_t t = 0; t < 100000; t += 1000) {
        if (dog.update(t, true, false, false) != Action::NONE) return false;
    }
    return true;
}
static_assert(leavesEmptyHubAlone(), "No action for a hub that never had devices");

constexpr bool ignoresUnpluggedHub() {
    HubWatchdog dog = lostAt(1000);
    dog.update(1100, false, false, true);
    return dog.update(1000 + LOST, false, false, true) == Action::NONE &&
           dog.update(1100 + LOST, true, false, false) == Action::NONE;
}
static_assert(ignoresUnpluggedHub(), "Unplugging the hub restarts the waiting time");

constexpr int countRestarts() {
    HubWatchdog dog = lostAt(1000);
    int restarts = 0;
    bool off = false;
    for (uint32_t t = 1000; t < 1000 + 20 * RETRY; t += 100) {
        const Action action = dog.update(t, !off, false, off);
        if (action == Action::POWER_OFF) {
            restarts++;
            off = true;
        } else if (action == Action::POWER_ON) {
            dog.poweredOn();
            off = false;
        }
    }
    return restarts;
}
static_assert(countRestarts() == HubWatchdog::MAX_ATTEMPTS, "Gives up when the devices were really unplugged");

constexpr bool reportsStuckDriver() {
    HubWatchdog dog = lostAt(1000);
    dog.update(1000 + LOST, true, false, false);
    return dog.update(1000 + LOST + STUCK - 1, true, false, false) == Action::NONE &&
           dog.update(1000 + LOST + STUCK, true, false, false) == Action::REBOOT;
}
static_assert(reportsStuckDriver(), "Never leaves the port switched off");

}  // namespace
