#pragma once
#include <ArduinoOTA.h>
#include "pmCommonLib.hpp"
#include "origin_check.h"
#include "async_log.h"

#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef WEB_USER
#define WEB_USER ""
#endif
#ifndef WEB_PASSWORD
#define WEB_PASSWORD ""
#endif
#ifndef OTA_PASSWORD
#define OTA_PASSWORD ""
#endif

// Protects every page of the web server, including the ones pmCommonLib
// registers (/config, WebSerial), and OTA uploads. Call between
// pmCommonLib.Setup() and pmCommonLib.Start().
inline void setupAccessControl() {
    static const char webUser[] = WEB_USER;
    static const char webPassword[] = WEB_PASSWORD;
    static const char otaPassword[] = OTA_PASSWORD;

    if (otaPassword[0] != '\0') ArduinoOTA.setPassword(otaPassword);
    else logAsync("[SEC] WARNING: OTA has no password, see src/secrets.example.h");
    if (webPassword[0] == '\0') logAsync("[SEC] WARNING: web interface has no password, see src/secrets.example.h");

    pmCommonLib.WebServer.GetServer()->addMiddleware([](AsyncWebServerRequest *request, ArMiddlewareNext next) {
        // Browsers send Origin with cross-site form posts and WebSocket
        // connects. Reject those, so that a foreign web page can't press keys
        // through the browser of someone on this network. Needed with a password
        // too, because the browser attaches stored credentials by itself.
        const AsyncWebHeader *origin = request->getHeader("Origin");
        if (origin && !originMatchesHost(origin->value().c_str(), request->host().c_str())) {
            request->send(403, "text/plain", "Cross-origin request rejected");
            return;
        }
        if (webPassword[0] != '\0' && !request->authenticate(webUser, webPassword)) {
            request->requestAuthentication(AsyncAuthType::AUTH_BASIC, "PS2 Adapter");
            return;
        }
        next();
    });
}
