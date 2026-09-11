#include "../lib/esp32-ps2dev/src/MouseDeviceId.hpp"
using esp32_ps2dev::mouse_device_id;
static_assert(mouse_device_id(0, 200, 100, 80) == 3, "Enable wheel");
static_assert(mouse_device_id(3, 100, 80, 100) == 3, "Rate change must retain wheel");
static_assert(mouse_device_id(3, 200, 200, 80) == 4, "Enable extra buttons");
static_assert(mouse_device_id(4, 200, 100, 80) == 4, "ID query must not downgrade");
static_assert(mouse_device_id(0, 0, 0, 100) == 0, "Standard mouse after reset");
static_assert(mouse_device_id(0, 200, 200, 80) == 0, "Explorer requires wheel mode");
