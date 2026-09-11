// Built only by the usb-probe environments; inert in the adapter firmware.
#ifdef USB_HOST_PROBE
#include <Arduino.h>
#include <esp_arduino_version.h>
#include <usb/usb_host.h>

static usb_host_client_handle_t probeClient;
static bool probeReady = false;

#if defined(CONFIG_USB_HOST_ENABLE_ENUM_FILTER_CALLBACK) && CONFIG_USB_HOST_ENABLE_ENUM_FILTER_CALLBACK
static bool probeEnumFilter(const usb_device_desc_t *desc, uint8_t *configuration) {
    Serial.printf("[PROBE] ENUM VID=%04x PID=%04x configuration=%u\n",
                  desc->idVendor, desc->idProduct, *configuration);
    return true; // Keep the driver's default configuration and accept the device.
}
#endif

static void probeClientEvent(const usb_host_client_event_msg_t *event, void *) {
    if (event->event == USB_HOST_CLIENT_EVENT_NEW_DEV) {
        Serial.printf("[PROBE] NEW_DEV address=%u\n", event->new_dev.address);
    } else if (event->event == USB_HOST_CLIENT_EVENT_DEV_GONE) {
        Serial.println("[PROBE] DEV_GONE");
    }
}

static void probeDaemon(void *) {
    for (;;) {
        uint32_t flags = 0;
        esp_err_t err = usb_host_lib_handle_events(portMAX_DELAY, &flags);
        if (err != ESP_OK && err != ESP_ERR_TIMEOUT) {
            Serial.printf("[PROBE] daemon error: %s\n", esp_err_to_name(err));
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

static void probeClientTask(void *) {
    for (;;) {
        esp_err_t err = usb_host_client_handle_events(probeClient, portMAX_DELAY);
        if (err != ESP_OK && err != ESP_ERR_TIMEOUT) {
            Serial.printf("[PROBE] client error: %s\n", esp_err_to_name(err));
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.printf("\n[PROBE] Arduino=%s IDF=%s; USB-only diagnostic\n",
                  ESP_ARDUINO_VERSION_STR, ESP.getSdkVersion());
    usb_host_config_t host = {};
    host.skip_phy_setup = false;
    host.intr_flags = ESP_INTR_FLAG_LOWMED;
#if defined(CONFIG_USB_HOST_ENABLE_ENUM_FILTER_CALLBACK) && CONFIG_USB_HOST_ENABLE_ENUM_FILTER_CALLBACK && !defined(USB_PROBE_NO_FILTER)
    host.enum_filter_cb = probeEnumFilter;
    Serial.println("[PROBE] enumeration callback ON");
#else
    Serial.println("[PROBE] enumeration callback OFF");
#endif
    esp_err_t err = usb_host_install(&host);
    Serial.printf("[PROBE] install: %s\n", esp_err_to_name(err));
    if (err != ESP_OK) return;

    usb_host_client_config_t client = {};
    client.is_synchronous = false;
    client.max_num_event_msg = 10;
    client.async.client_event_callback = probeClientEvent;
    err = usb_host_client_register(&client, &probeClient);
    Serial.printf("[PROBE] register: %s\n", esp_err_to_name(err));
    if (err != ESP_OK) return;

    if (xTaskCreate(probeDaemon, "probeDaemon", 4096, nullptr, 5, nullptr) != pdPASS ||
        xTaskCreate(probeClientTask, "probeClient", 4096, nullptr, 5, nullptr) != pdPASS) {
        Serial.println("[PROBE] FAILED to create USB tasks; reset required");
        return;
    }
    probeReady = true;
    Serial.println("[PROBE] Ready: attach one mouse/keyboard directly (no hub)");
}

void loop() {
    delay(2000);
    if (!probeReady) return;
    usb_host_lib_info_t info = {};
    esp_err_t err = usb_host_lib_info(&info);
    if (err == ESP_OK) {
        Serial.printf("[PROBE] alive: devices=%d clients=%d heap=%u\n",
                      info.num_devices, info.num_clients, ESP.getFreeHeap());
    } else {
        Serial.printf("[PROBE] info error: %s\n", esp_err_to_name(err));
    }
}
#endif
