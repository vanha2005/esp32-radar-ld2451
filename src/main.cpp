#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include "logic.h"
#include "gps.h"
#include "gps_config.h"
#include "telemetry.h"
U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(U8G2_R0,U8X8_PIN_NONE);
QueueHandle_t displayQueue;
struct DisplaySample {
    Reading live;
    float lastDistance;
};
GpsSpeed gps;
RadarReader radar;
Reading held;
bool seenFrame = false, haveAlert = false;
uint32_t lastFrame = 0, lastAlert = 0;
uint32_t lastRadarByte = 0;
bool radarRxActive = false;
unsigned savedCount = 0;
bool oledReady = false;

void outputs(Level level, uint32_t now)
{
    // Bat ngay khi doi muc, sau do tao nhip bang millis().
    static Level previous = UNKNOWN;
    static uint32_t start = 0;
    if (level != previous)
    {
        previous = level;
        start = now;
    }
    uint32_t elapsed = now - start;
    digitalWrite(GREEN, (level == CLEAR) == LED_ACTIVE_HIGH);
    digitalWrite(YELLOW, (level == CAUTION && elapsed % 500 < 250) == LED_ACTIVE_HIGH);
    digitalWrite(RED, (level == DANGER && elapsed % 100 < 50) == LED_ACTIVE_HIGH);
    bool sound = level == DANGER || (level == CAUTION && elapsed % 1000 < 100);
    digitalWrite(BUZZER, (sound) == BUZZER_ACTIVE_HIGH);
}

Reading realReading(uint32_t now)
{
    // Khong doi UART; gioi han so byte moi luot de hai cong deu duoc doc.
    for (int i = 0; i < 256 && Serial1.available(); ++i)
        gps.feed(Serial1.read(), now);
    // A cold-starting receiver can miss the first RAM configuration request.
    static uint32_t lastConfig = 0;
    if (now - lastConfig >= 10000 && gps.rateHz(now) < 8 && Serial1.availableForWrite() >= 96)
    {
        lastConfig = now;
        requestGpsRate(Serial1);
    }
    bool fresh = false;
    for (int i = 0; i < 512 && Serial2.available(); ++i)
    {
        int byteRead = Serial2.read();
        if (byteRead < 0) break;
        lastRadarByte = now;
        radarRxActive = true;
        if (radar.feed(static_cast<uint8_t>(byteRead)))
        {
            seenFrame = true;
            fresh = true;
            lastFrame = now;
            savedCount = radar.count;
        }
    }
    float kmh = gps.get(now);
    Reading r;
    r.speed = kmh;
    r.threshold = safeDistance(kmh);
    if (!seenFrame || now - lastFrame > 2500)
    {
        if (now - lastRadarByte > 2500) radarRxActive = false;
        r.status = radarRxActive ? "RADAR NO FRAME" : "RADAR NO UART";
        haveAlert = false;
        seenFrame = false;
        return r;
    }
    if (savedCount && now - lastFrame > 220)
        r.status = "STALE";
    else
        r = evaluate(radar.targets, savedCount, kmh, APPROACH_RAW);
    if (fresh && r.distance >= 0)
    {
        haveAlert = r.level >= CAUTION;
        if (haveAlert)
        {
            held = r;
            lastAlert = now;
        }
    }
    if (r.distance < 0 && haveAlert && now - lastAlert < 300)
    {
        r.level = held.level;
        r.status = "HOLD"; // Chi giu canh bao, khong lap lai phep do cu
    }
    return r;
}

void numberOrDash(char *dst, size_t n, float value)
{
    if (value < 0)
        snprintf(dst, n, "--");
    else
        snprintf(dst, n, "%.2f", value);
}

void displayTask(void *)
{
    char lastLine[256] = {};
    uint32_t lastPrint = 0;
    for (;;)
    {
        DisplaySample sample;
        if (xQueueReceive(displayQueue, &sample, portMAX_DELAY) != pdTRUE)
            continue;
        const Reading &r = sample.live;
        char d[18], v[18], t[18], s[18], buf[64];
        numberOrDash(d, sizeof(d), r.distance);
        numberOrDash(v, sizeof(v), r.speed);
        numberOrDash(t, sizeof(t), r.ttc);
        numberOrDash(s, sizeof(s), r.threshold);
        uint32_t now = millis();
        uint32_t elapsed = now - lastPrint;
        if (!lastLine[0] || elapsed >= SERIAL_MIN_MS) {
            char line[sizeof(lastLine)];
            char counts[32] = "--/--", relative[18];
            if (r.radarCount >= 0)
                snprintf(counts, sizeof(counts), "%d/%d", r.radarCount, r.filteredCount);
            numberOrDash(relative, sizeof(relative), r.relative);
            snprintf(line, sizeof(line), "LIVE RADAR %s | D=%s m | GPS=%s km/h (%s, %.1f Hz) | Dsafe=%s m | TTC=%s | dir=%d | radar/filtered=%s | Vrel=%s km/h",
                     r.status, d, v, r.gpsStatus, r.gpsHz, s, APPROACH_RAW < 0 ? "OFF" : t, r.direction, counts, relative);
            if (strcmp(line, lastLine) != 0 || elapsed >= SERIAL_HEARTBEAT_MS) {
                Serial.println(line);
                strcpy(lastLine, line);
                lastPrint = now;
            }
        }
        if (!oledReady)
            continue;
        oled.clearBuffer();
        oled.setFont(u8g2_font_6x12_tf);
        snprintf(buf, sizeof(buf), "LIVE %s", r.status);
        oled.drawStr(0, 12, buf);
        if (r.distance < 0 && sample.lastDistance >= 0)
            snprintf(buf, sizeof(buf), "D last: %.0f m", sample.lastDistance);
        else
            snprintf(buf, sizeof(buf), "D: %s m", d);
        oled.drawStr(0, 27, buf);
        if (r.speed < 0)
            snprintf(buf, sizeof(buf), "GPS: %s", r.gpsStatus);
        else
            snprintf(buf, sizeof(buf), "GPS: %s km/h", v);
        oled.drawStr(0, 42, buf);
        snprintf(buf, sizeof(buf), "Dsafe: %s m", s);
        oled.drawStr(0, 54, buf);
        if (r.level >= CAUTION)
        {
            oled.drawTriangle(115, 2, 108, 15, 122, 15);
            oled.setDrawColor(0);
            oled.drawStr(112, 14, "!");
            oled.setDrawColor(1);
        }
        oled.drawFrame(0, 58, 128, 6);
        if (r.distance >= 0 && r.threshold > 0)
        {
            int width = (int)(126 * fminf(r.distance / (2 * r.threshold), 1));
            oled.drawBox(1, 59, width, 4);
        }
        oled.sendBuffer();
    }
}


void setup()
{
    Serial.begin(115200);
    for (int pin : {GREEN, YELLOW, RED, BUZZER})
    {
        digitalWrite(pin, pin == BUZZER ? !BUZZER_ACTIVE_HIGH : !LED_ACTIVE_HIGH);
        pinMode(pin, OUTPUT);
    }
    outputs(UNKNOWN, 0);
    Serial1.setTxBufferSize(256);
    Serial1.begin(GPS_BAUD, SERIAL_8N1, GPS_RX, GPS_TX);
    requestGpsRate(Serial1);
    Serial2.begin(115200, SERIAL_8N1, RADAR_RX, RADAR_TX);
    Serial2.setRxFIFOFull(1);
    Wire.begin(SDA_PIN, SCL_PIN);
    for (uint8_t address = 0x3C; address <= 0x3D; address++)
    {
        Wire.beginTransmission(address);
        if (Wire.endTransmission() == 0)
        {
            oled.setI2CAddress(address << 1);
            oled.begin();
            oledReady = true;
            break;
        }
    }
    if (!oledReady)
        Serial.println("OLED offline; xem Serial Monitor");
    displayQueue = xQueueCreate(1, sizeof(DisplaySample));
    if (displayQueue)
        xTaskCreatePinnedToCore(displayTask, "oled", 4096, nullptr, 1, nullptr, 0);
    startTelemetry();
}

// Arduino loop chay tren core 1 voi board va framework cua du an.
void loop()
{
    uint32_t now = millis();
    Reading r = realReading(now);
    outputs(r.level, now);
    queueTelemetry(r, now);
    static float lastDistance = -1;
    static uint32_t lastDistanceAt = 0;
    if (r.distance >= 0) {
        lastDistance = r.distance;
        lastDistanceAt = now;
    } else if (now - lastDistanceAt >= OLED_LAST_TARGET_MS) {
        lastDistance = -1;
    }
    static uint32_t lastDisplay = 0;
    if (now - lastDisplay >= 250)
    {
        lastDisplay = now;
        r.gpsHz = gps.rateHz(now);
        r.gpsStatus = gps.status(now);
        if (displayQueue) {
            DisplaySample sample{r, lastDistance};
            xQueueOverwrite(displayQueue, &sample);
        }
    }
    delay(1);
}
