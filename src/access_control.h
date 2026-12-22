#pragma once

// Protects every page of the web server, including the ones pmCommonLib
// registers (/config, WebSerial), and OTA uploads. Call between
// pmCommonLib.Setup() and pmCommonLib.Start().
void setupAccessControl();
