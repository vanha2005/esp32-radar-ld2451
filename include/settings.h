#pragma once
#include <stdint.h>
// Chan ESP32 DevKit V1
constexpr int RADAR_RX=16, RADAR_TX=17, GPS_RX=32, GPS_TX=33;
constexpr int SDA_PIN=21, SCL_PIN=22;
constexpr int GREEN=25, YELLOW=26, RED=27, BUZZER=14;
constexpr int GPS_BAUD=9600;
constexpr uint32_t SERIAL_MIN_MS=1000, SERIAL_HEARTBEAT_MS=10000;
// Blynk: khi so lieu thay doi / khi so lieu giu nguyen (mili giay).
constexpr uint32_t BLYNK_MIN_SEND_MS = 2000;
constexpr uint32_t BLYNK_HEARTBEAT_MS = 60000;
constexpr uint32_t OLED_LAST_TARGET_MS = 5000;
constexpr int RADAR_MAX_DISTANCE_M = 100;
constexpr float STOP_SPEED_KMH=3.0f;
constexpr float HEADWAY_S=1.0f, BUFFER_M=1.5f, DANGER_RATIO=0.6f;
constexpr bool LED_ACTIVE_HIGH=true, BUZZER_ACTIVE_HIGH=true;
// Thu tren bo nay: khi khoang cach giam, radar bao dir=1. Dat -1 de tat TTC.
constexpr int APPROACH_RAW=1;
static_assert(APPROACH_RAW>=-1 && APPROACH_RAW<=1, "Invalid direction");
constexpr float TTC_WARN=3.0f, TTC_DANGER=1.5f;  // nguong thu tren ban
