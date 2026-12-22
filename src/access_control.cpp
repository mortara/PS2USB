#include "access_control.h"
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

void setupAccessControl() {
    static const char webUser[] = WEB_USER;
    static const char webPassword[] = WEB_PASSWORD;
    static const char otaPassword[] = OTA_PASSWORD;

    // A password saved on pmCommonLib's page /config/security.html replaces the
    // ones from secrets.h: the library then checks web logins and OTA itself.
    const bool libraryPassword = pmCommonLib.Security.Enabled();

    if (otaPassword[0] != '\0') ArduinoOTA.setPassword(otaPassword);
    else if (!libraryPassword) logAsync("[SEC] WARNING: OTA has no password, see src/secrets.example.h");
    if (webPassword[0] == '\0' && !libraryPassword) logAsync("[SEC] WARNING: web interface has no password, see src/secrets.example.h");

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
        // Not both: a browser can send only one login per request, so two
        // different passwords would lock everyone out.
        if (webPassword[0] != '\0' && !pmCommonLib.Security.Enabled() && !request->authenticate(webUser, webPassword)) {
            request->requestAuthentication(AsyncAuthType::AUTH_BASIC, "PS2 Adapter");
            return;
        }
        next();
    });
}
