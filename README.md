# USB HID to PS/2 adapter

This is an adapter to use USB Mouse and Keyboard on old computers with PS/2 connectors, based on an ESP32-S3.

This is currently very much WIP and a lot of things don't work as expected.

## Libraries

This project makes use of the following libs:
 - https://github.com/hrko/esp32-ps2dev (heavily modified copy in `lib/esp32-ps2dev`)
 - https://github.com/tanakamasayuki/EspUsbHost
 - https://github.com/mortara/pmCommonLib (WiFi, OTA, web server, MQTT, logging), which uses
   ESPAsyncWebServer, AsyncTCP, MycilaWebSerial, PubSubClient3 and ArduinoJson

## Development

I was using PlatformIO initially but since i need more recent USB features of esp-idf, i switched to pioarduino:
https://github.com/pioarduino

`pio run -e esp32s3` builds the adapter. The platform, the Arduino core and the
direct libraries are pinned to fixed versions in `platformio.ini`; the comments
there say why.

### Source files

File in `src/`          | Purpose
------------------------|----------------
`main.cpp`              | Pins, DIP switches, tasks, debug keys
`usbhost`               | USB callbacks, state per device, forwarding to PS/2
`hid_mouse.h`           | HID report descriptor parser and mouse report decoder
`hub_watchdog.h`        | Decides when to restart the USB port after a hub failure
`usb_keymap.h`          | USB key codes to PS/2 keys
`mousecurve.h`          | Mouse speed and response curve
`mouse_settings`, `setting_range.h` | Stored mouse settings; limits and defaults of all settings
`ps2devices`            | Access to the PS/2 keyboard and mouse
`ps2_commands`          | Queue for input from the web page and MQTT
`input_activity`        | Last input and counters for the web page
`web_handlers`, `web_page.h` | HTTP handlers and the static page
`mqtt_control`          | Home Assistant buttons and text field
`access_control`, `origin_check.h` | Password and cross-origin protection
`async_log`             | Logging without waiting for flash writes
`usb_host_probe.cpp`    | Separate diagnostic firmware, see below

### Tests

The files in `test/` check the hardware-independent logic with `static_assert`.
They are compiled with every `pio run`, so a failing test breaks the build.

## Hardware

I am using a ESP32-S3-WROOM-1. 

### PS/2 cables 

The PS/2 cables are wired like this:

PS/2          |   ESP32-S3 PIN
--------------|----------------
Mouse CLK     |   17
Mouse DATA    |   16
Mouse GND     |   GND
Mouse +5v     |   5v 
Keyboard CLK  |   5
Keyboard DATA |   4
Keyboard GND  |   GND
Keyboard +5v  |   VBUS of USB socket

### USB Socket
There is a USB Type-A socket connected like this:

USB          |   ESP32-S3 PIN
-------------|-----------------
D+           |   21
D-           |   20
GND          |   GND
VBus         |   PS/2 Keyboard 5v

I have routed the +5v lines of the PS/2 cables through a dip switch block so i can decide if the ESP or the USB device
will be powered by the PS/2 cables or not.

### Configuration

I've also attached 4 Pins of the ESP to a DIP Switch block in order to have config options:

ESP32 PIN    |   Option
-------------|----------------
38           |  Puts the device in OTA only mode
39           |  Swaps the PS/2 cables pins
40           |  Deactivates wifi, webserver, ota, webserial
41           |  currently unused

The Pins are set to HIGH with internal pullups and the dip switch connects them to GND when set to ON

### Access protection

The web interface can type on the connected PC, so set a password: copy
`src/secrets.example.h` to `src/secrets.h` (ignored by git), fill in the values
and rebuild. It then covers all pages including `/config` and WebSerial. For OTA
uploads add `upload_flags = --auth=<password>` to `[env:esp32s3-ota]` once a
firmware with an OTA password is running. The connection is plain HTTP, so only
use it in a network you trust. Requests from foreign web pages are always
rejected, with or without a password.

A password can also be set on the device, at `/config/security.html`. It then
replaces the ones from `src/secrets.h` for the web interface and OTA.

### Typing text

Text sent from the web interface or MQTT is typed as key presses, so the adapter
has to know which keyboard layout is active on the PC. Choose US (default) or
German in the Keyboard section of the web interface. Characters without a key in
that layout are skipped, and their number is logged.

### Status as JSON

The web page itself is static and polls `GET /api/status`, which returns the
connected USB device, settings, last activity and PS/2 timing statistics.
`?descriptor=1` adds the HID descriptor bytes, `?raw=1` the last raw mouse reports.

### Debug page

`/config/debug.html` (tab "Debug" of the configuration) shows every GPIO pin live:
name, use, direction and level, including the PS/2 lines and the DIP switches. It
only looks and never switches a pin. The debug mode of pmCommonLib is not offered.

## Mouse detection

When a USB mouse connects, the adapter reads its **HID report descriptor** — the machine-readable table the device provides that describes the exact binary layout of its input reports. The descriptor is parsed once at connect time to extract:

- **Buttons** — bit offset and count of button fields (usage page 0x09)
- **X / Y axes** — bit offset, bit width, and logical min/max (Generic Desktop usages 0x30 / 0x31)
- **Scroll wheel** — bit offset and bit width (usage 0x38), if present

This means the adapter works correctly with any mouse regardless of whether it uses 8-bit, 12-bit, 16-bit, or other coordinate widths, and regardless of how many padding or extra fields the report contains. The parsed layout is logged at connect time, for example:

```
[USB] Mouse layout: reportId=2 buttons=8@bit0 X=12bit@16 Y=12bit@28 Wheel=8bit@52
```

Each incoming report is then decoded by extracting signed integers at the exact bit positions the descriptor specified, without any assumptions about byte boundaries or field order.

If the descriptor cannot be parsed (e.g. the device does not expose one, or it contains no recognisable X/Y axes), the adapter falls back to the values the underlying EspUsbHost library provides, which handles standard boot-protocol mice correctly.

Fast movements are not cut off: a PS/2 packet carries a limited distance, and the rest follows in the next packets.

## Problems

### USB enumeration diagnostic

Two standalone environments isolate the ESP-IDF USB host driver from PS/2,
WiFi and EspUsbHost. Upload through the board's UART/programming connection;
these test firmwares do not provide OTA or the adapter functions.

```sh
pio run -e usb-probe -t upload
pio device monitor -b 115200
```

Reset the board after opening the monitor. Connect one mouse or keyboard directly,
without a hub, and preserve the device's normal 5 V supply. `[PROBE] NEW_DEV`
shows that enumeration completed. The periodic `alive` line reports the number
of enumerated devices, not electrical attachment detection.

All environments use Arduino 3.3.10 with ESP-IDF 5.5.4, because USB host
detection is broken in 3.3.11:
https://github.com/espressif/arduino-esp32/issues/12778
`enumeration callback OFF` is expected with this version, and `[PROBE] ENUM` is
therefore absent even when detection works.

To try a newer Arduino version, change `platform_packages` in `[env:esp32s3]`.
`usb-probe` then tests that version. `usb-probe-no-filter` does the same without
the enumeration callback: if only `usb-probe` detects the device, the version
still has the bug from the issue above. For a comparison with the known good
version, enter the 3.3.10 packages in `[env:usb-probe-3310]`.

Restore the adapter afterwards with `pio run -e esp32s3 -t upload` via UART.

Currently my main problem is the USB Host implementation on the ESP32:
 - It seems to have problems with USB hubs. After a single failed status transfer
   ESP-IDF drops all devices behind the hub and ignores it until it is replugged.
   The adapter notices this and restarts the USB port, so keyboard and mouse
   return after a few seconds (`[USB] Hub has lost all devices` in the log). If it
   happens often, check the 5 V supply: use a self-powered hub, and do not charge
   other devices, such as game controllers, on it.


### Mouse response curve

The Mouse Settings web panel includes a five-point graph. Drag points vertically
or edit the numeric gains (0.25–3.0). The speed knots are 0, 100, 300, 1000 and
3000 USB counts/second, shown with compressed spacing. Gain is linearly
interpolated between knots and multiplied by the existing Speed % setting.
The last gain applies above 3000 counts/second.

The curve is disabled by default, including when loading older settings files.
Linear sets all gains to 1. Fine control boosts slow movement and reduces fast
movement. Test applies the editor in RAM without flash writes. Save activates
and persists it with the mouse settings. Reset editor restores the page-load
values; press Test to apply those values again. Saving the general mouse
calibration also persists the currently active curve.

Velocity uses the combined X/Y magnitude and elapsed time between movement
reports, smoothed with a 20 ms time constant. After 100 ms without movement the
estimator restarts; its first report uses a 10 ms interval. Both axes receive
the same gain, fractional counts are retained, and large vectors are limited
proportionally. Wheel movement does not enter the curve. Counts/second depend
on the physical mouse DPI, so tune for the connected mouse. This cannot remove
acceleration in the downstream RISC OS driver or transport stalls.
