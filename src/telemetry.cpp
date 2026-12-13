#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <time.h>
#include "telemetry.h"

// Bí mật chỉ nằm trong tệp cục bộ; bản build chưa cấu hình vẫn chạy radar.
#if __has_include("blynk_secrets.h")
#include "blynk_secrets.h"
#else
#include "blynk_secrets.example.h"
#endif

// Root certificates shipped with the ESP32 framework.
extern const uint8_t rootBundle[] asm("_binary_x509_crt_bundle_start");

namespace {
QueueHandle_t pending = nullptr;

void networkTask(void *) {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    configTime(0, 0, "pool.ntp.org", "time.google.com");

    WiFiClientSecure tls;
    tls.setCACertBundle(rootBundle);
    tls.setHandshakeTimeout(5);
    PubSubClient mqtt(tls);
    mqtt.setServer(BLYNK_HOST, 8883);
    mqtt.setKeepAlive(60);
    mqtt.setSocketTimeout(2);
    mqtt.setBufferSize(512);
    char id[32];
    snprintf(id, sizeof(id), "ld2451-%012llx", (unsigned long long)ESP.getEfuseMac());
    uint32_t lastAttempt = millis() - 30000;
    uint32_t lastPublishAttempt = 0, lastSuccess = 0;
    char lastPayload[320] = {};

    bool hadWifi = false;
    uint32_t lastWifiAttempt = millis();
    Serial.println("Blynk: connecting to Wi-Fi (2.4 GHz)");
    for (;;) {
        if (WiFi.status() == WL_CONNECTED) {
            uint32_t now = millis();
            if (!hadWifi) {
                hadWifi = true;
                Serial.println("Blynk: Wi-Fi connected; waiting for Internet time (NTP)");
            }
            // TLS cần thời gian hệ thống đúng để kiểm tra chứng chỉ.
            if (!mqtt.connected() && time(nullptr) > 1700000000 && now - lastAttempt >= 30000) {
                lastAttempt = now;
                if (mqtt.connect(id, "device", BLYNK_AUTH_TOKEN))
                    Serial.println("Blynk connected");
                else
                    Serial.printf("Blynk connect rc=%d\n", mqtt.state());
            }
            Reading r;
            if (mqtt.connected() && mqtt.loop() && now - lastPublishAttempt >= BLYNK_MIN_SEND_MS &&
                xQueueReceive(pending, &r, 0) == pdTRUE) {
                // Missing readings are -1; Blynk numeric datastreams cannot take null.
                char payload[sizeof(lastPayload)];
                snprintf(payload, sizeof(payload),
                         "{\"Status\":\"%s\",\"Level\":%d,\"Distance\":%.0f,"
                         "\"Speed\":%.1f,\"Dsafe\":%.1f,\"TTC\":%.1f,"
                         "\"RadarCount\":%d,\"FilteredCount\":%d,\"Vrel\":%.0f}",
                         r.status, int(r.level), r.distance, r.speed, r.threshold, r.ttc,
                         r.radarCount, r.filteredCount, r.relative);
                if (strcmp(payload, lastPayload) != 0 || now - lastSuccess >= BLYNK_HEARTBEAT_MS) {
                    lastPublishAttempt = now;
                    if (mqtt.publish("batch_ds", payload)) {
                        strcpy(lastPayload, payload);
                        lastSuccess = now;
                    } else {
                        Serial.println("Blynk publish failed");
                    }
                }
            }
        } else if (millis() - lastWifiAttempt >= 30000 || hadWifi) {
            hadWifi = false;
            lastWifiAttempt = millis();
            Serial.printf("Blynk: Wi-Fi not connected (status=%d); retrying\n", int(WiFi.status()));
            WiFi.reconnect();
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
}

void startTelemetry() {
    if (!*WIFI_SSID || !*BLYNK_HOST || !*BLYNK_AUTH_TOKEN) {
        Serial.println("Blynk off: configure include/blynk_secrets.h");
        return;
    }
    pending = xQueueCreate(1, sizeof(Reading));
    if (!pending) {
        Serial.println("MQTT queue allocation failed");
        return;
    }
    if (xTaskCreatePinnedToCore(networkTask, "mqtt", 12288, nullptr, 1, nullptr, 0) != pdPASS) {
        vQueueDelete(pending);
        pending = nullptr;
        Serial.println("MQTT task creation failed");
    }
}

void queueTelemetry(const Reading &reading, uint32_t now) {
    static uint32_t lastSample = 0;
    if (!pending || now - lastSample < 1000) return;
    lastSample = now;
    xQueueOverwrite(pending, &reading);
}
