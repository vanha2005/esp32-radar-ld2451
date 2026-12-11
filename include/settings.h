#pragma once
// Chan ESP32 DevKit V1
constexpr int RADAR_RX=16, RADAR_TX=17, GPS_RX=25, GPS_TX=26;
constexpr int SDA_PIN=21, SCL_PIN=22;
constexpr int GREEN=14, YELLOW=32, RED=13, BUZZER=27;
constexpr int GPS_BAUD=9600;
#define OLED_SSD1306 0  // 0: SH1106, 1: SSD1306 (128x64 I2C)
constexpr bool LED_ACTIVE_HIGH=true, BUZZER_ACTIVE_HIGH=true;
// -1: chua xac minh. Doi thanh 0 hoac 1 sau khi thu tien/lui.
constexpr int APPROACH_RAW=-1;
static_assert(APPROACH_RAW>=-1 && APPROACH_RAW<=1, "Invalid direction");
constexpr float TTC_WARN=3.0f, TTC_DANGER=1.5f;  // nguong thu tren ban
#ifndef BENCH_TEST
#define BENCH_TEST 0
#endif
#ifndef ENABLE_MQTT
#define ENABLE_MQTT 0
#endif
