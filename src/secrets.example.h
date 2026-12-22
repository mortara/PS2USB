#pragma once
// Copy this file to src/secrets.h (ignored by git) and choose your own values.
// Without src/secrets.h, or with an empty password, anyone on the network can
// use the web interface (and so type on the connected PC) and upload firmware.

#define WEB_USER ""
#define WEB_PASSWORD ""

// PlatformIO needs the same password for uploads with esp32s3-ota:
//   upload_flags = --auth=<password>
#define OTA_PASSWORD ""
