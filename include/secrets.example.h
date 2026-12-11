#pragma once
#define WIFI_SSID "TEN_HOTSPOT"
#define WIFI_PASSWORD "MAT_KHAU_WIFI"
#define MQTT_HOST "ten-broker-cua-ban"
#define MQTT_PORT 8883
#define MQTT_USER "ten-dang-nhap"
#define MQTT_PASSWORD "mat-khau-broker"
#define MQTT_TOPIC "doan/ld2451/telemetry"
static const char MQTT_ROOT_CA[] = R"PEM(-----BEGIN CERTIFICATE-----
Thay bang noi dung chung chi CA goc PEM cua broker
-----END CERTIFICATE-----)PEM";
