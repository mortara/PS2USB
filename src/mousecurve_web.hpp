#pragma once

void handleMouseCurve(AsyncWebServerRequest *request) {
    const String action = postValue(request, "action");
    if (action != "test" && action != "save") {
        request->send(400, "text/plain", "Invalid action"); return;
    }
    MouseCurve curve;
    curve.enabled = postValue(request, "enabled") == "1";
    for (int i = 0; i < 5; ++i) {
        String name = "g" + String(i);
        String input = postValue(request, name.c_str());
        char *end = nullptr;
        float value = strtof(input.c_str(), &end);
        if (input.isEmpty() || end == input.c_str() || *end || !isfinite(value) || value < 0.25f || value > 3.0f) {
            request->send(400, "text/plain", "Gain must be between 0.25 and 3.00"); return;
        }
        curve.gain[i] = value;
    }
    MyEspUsbHost.SetMouseCurve(curve);
    if (action == "save" && !MyEspUsbHost.SaveMouseSettings()) {
        request->send(500, "text/plain", "Active in RAM, but saving failed"); return;
    }
    request->send(200, "text/plain", action == "save" ? "Saved and active" : "Active until restart; not saved");
}
