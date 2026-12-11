#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include "logic.h"
#include "gps.h"
#if ENABLE_MQTT
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <time.h>
#include "secrets.h"
#endif

#if OLED_SSD1306
U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0,U8X8_PIN_NONE);
#else
U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(U8G2_R0,U8X8_PIN_NONE);
#endif
QueueHandle_t displayQueue;
#if ENABLE_MQTT
QueueHandle_t networkQueue;
#endif
RadarReader radar;
GpsSpeed gps;
Reading held;
bool seenFrame=false, haveAlert=false, oledReady=false;
uint32_t lastFrame=0, lastAlert=0;
unsigned savedCount=0;

void outputs(Level level, uint32_t now) {
#if ENABLE_OUTPUTS
    // Bat ngay khi doi muc, sau do tao nhip bang millis().
    static Level previous=UNKNOWN;
    static uint32_t start=0;
    if (level!=previous) { previous=level; start=now; }
    uint32_t elapsed=now-start;
    digitalWrite(GREEN,(level==CLEAR)==LED_ACTIVE_HIGH);
    digitalWrite(YELLOW,(level==CAUTION && elapsed%500<250)==LED_ACTIVE_HIGH);
    digitalWrite(RED,(level==DANGER && elapsed%100<50)==LED_ACTIVE_HIGH);
    digitalWrite(BUZZER,(level==DANGER || (level==CAUTION && elapsed%1000<100))==BUZZER_ACTIVE_HIGH);
#endif
}

Reading realReading(uint32_t now) {
    // Khong doi UART; gioi han so byte moi luot de hai cong deu duoc doc.
    for (int i=0; i<256 && Serial1.available(); ++i) gps.feed(Serial1.read(),now);
    bool fresh=false;
    for (int i=0; i<512 && Serial2.available(); ++i) {
        if (radar.feed(Serial2.read())) {
            seenFrame=true; fresh=true; lastFrame=now; savedCount=radar.count;
        }
    }
    float kmh=gps.get(now);
    Reading r;
    r.speed=kmh;
    if (!seenFrame || now-lastFrame>2500) {
        r.status="RADAR OFFLINE"; haveAlert=false; return r;
    }
    if (savedCount && now-lastFrame>220) r.status="STALE";
    else r=evaluate(radar.targets,savedCount,kmh,APPROACH_RAW);
    if (fresh && r.distance>=0) {
        haveAlert=r.level>=CAUTION;
        if (haveAlert) { held=r; lastAlert=now; }
    }
    if (r.distance<0 && haveAlert && now-lastAlert<300) {
        r.level=held.level; r.status="HOLD"; // Chi giu canh bao, khong lap lai phep do cu
    }
    return r;
}

Reading benchReading(uint32_t now) {
    // Ba muc voi van toc gia lap 36 km/h, Dsafe=11.5 m. Sau do mat muc tieu.
    unsigned phase=(now/4000)%4;
    const int distances[]={15,9,5,0};
    Target test={distances[phase],0,0,0};
    return evaluate(&test,phase==3 ? 0 : 1,36,-1);
}

void numberOrDash(char *dst, size_t n, float value) {
    if (value<0) snprintf(dst,n,"--");
    else snprintf(dst,n,"%.1f",value);
}

void displayTask(void*) {
    Reading r;
    for (;;) {
        if (xQueueReceive(displayQueue,&r,portMAX_DELAY)!=pdTRUE) continue;
        char d[18],v[18],t[18],s[18],buf[64];
        numberOrDash(d,sizeof(d),r.distance); numberOrDash(v,sizeof(v),r.speed);
        numberOrDash(t,sizeof(t),r.ttc); numberOrDash(s,sizeof(s),r.threshold);
        Serial.printf("%s %s | D=%s m | GPS=%s km/h | Dsafe=%s | TTC=%s | dir=%d\n",
                      BENCH_TEST?"TEST":"LIVE",r.status,d,v,s,t,r.direction);
        if (!oledReady) continue;
        oled.clearBuffer(); oled.setFont(u8g2_font_6x12_tf);
        snprintf(buf,sizeof(buf),"%s %s",BENCH_TEST?"TEST":"LIVE",r.status);
        oled.drawStr(0,12,buf);
        snprintf(buf,sizeof(buf),"D: %s m",d); oled.drawStr(0,27,buf);
        snprintf(buf,sizeof(buf),"GPS: %s km/h",v); oled.drawStr(0,42,buf);
        snprintf(buf,sizeof(buf),"TTC: %s s",t); oled.drawStr(0,57,buf);
        oled.sendBuffer();
    }
}

#if ENABLE_MQTT
void networkTask(void*) {
    WiFi.mode(WIFI_STA); WiFi.setAutoReconnect(true); WiFi.begin(WIFI_SSID,WIFI_PASSWORD);
    WiFiClientSecure tls; tls.setCACert(MQTT_ROOT_CA);
    PubSubClient client(tls); client.setServer(MQTT_HOST,MQTT_PORT); client.setSocketTimeout(2);
    client.setBufferSize(512);
    char id[32]; snprintf(id,sizeof(id),"ld2451-%012llx",(unsigned long long)ESP.getEfuseMac());
    bool clockStarted=false;
    uint32_t lastAttempt=0, lastSend=0;
    for (;;) {
        uint32_t now=millis();
        if (WiFi.status()==WL_CONNECTED) {
            if (!clockStarted) { configTime(0,0,"pool.ntp.org","time.google.com"); clockStarted=true; }
            if (!client.connected() && time(nullptr)>1700000000 && now-lastAttempt>=5000) {
                lastAttempt=now;
                if (!client.connect(id,MQTT_USER,MQTT_PASSWORD))
                    Serial.printf("MQTT connect rc=%d\n",client.state());
            }
            if (client.connected()) {
                client.loop();
                Reading r;
                if (now-lastSend>=1000 && xQueuePeek(networkQueue,&r,0)==pdTRUE) {
                    lastSend=now;
                    char json[320], d[20], v[20], t[20], rel[20];
                    auto val=[](char *p,float x){ if (x<0) strcpy(p,"null"); else snprintf(p,20,"%.2f",x); };
                    val(d,r.distance); val(v,r.speed); val(t,r.ttc); val(rel,r.relative);
                    snprintf(json,sizeof(json),"{\"ts\":%lld,\"uptime_ms\":%lu,\"status\":\"%s\",\"level\":%d,\"distance_m\":%s,\"speed_kmh\":%s,\"relative_kmh\":%s,\"ttc_s\":%s}",
                       (long long)time(nullptr),(unsigned long)r.timeMs,r.status,int(r.level),d,v,rel,t);
                    if (!client.publish(MQTT_TOPIC,json)) Serial.println("MQTT publish failed");
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
#endif

void setup() {
    Serial.begin(115200);
#if ENABLE_OUTPUTS
    for (int pin : {GREEN,YELLOW,RED,BUZZER}) {
        digitalWrite(pin, pin==BUZZER ? !BUZZER_ACTIVE_HIGH : !LED_ACTIVE_HIGH);
        pinMode(pin,OUTPUT);
    }
    outputs(UNKNOWN,0);
#endif
    Serial1.begin(GPS_BAUD,SERIAL_8N1,GPS_RX,GPS_TX);
    Serial2.begin(115200,SERIAL_8N1,RADAR_RX,RADAR_TX);
    Wire.begin(SDA_PIN,SCL_PIN);
    for (uint8_t address=0x3C;address<=0x3D;address++) {
        Wire.beginTransmission(address);
        if (Wire.endTransmission()==0) {
            oled.setI2CAddress(address<<1); oled.begin(); oledReady=true; break;
        }
    }
    if (!oledReady) Serial.println("OLED offline; xem Serial Monitor");
    displayQueue=xQueueCreate(1,sizeof(Reading));
    if (displayQueue) xTaskCreatePinnedToCore(displayTask,"oled",4096,nullptr,1,nullptr,0);
#if ENABLE_MQTT
    networkQueue=xQueueCreate(1,sizeof(Reading));
    if (networkQueue) xTaskCreatePinnedToCore(networkTask,"mqtt",12288,nullptr,1,nullptr,0);
#endif
}

// Arduino loop chay tren core 1 voi board va framework cua du an.
void loop() {
    uint32_t now=millis();
    Reading r=BENCH_TEST ? benchReading(now) : realReading(now);
    r.timeMs=now;
    outputs(r.level,now);
    static uint32_t lastDisplay=0;
    if (now-lastDisplay>=250) {
        lastDisplay=now;
        if (displayQueue) xQueueOverwrite(displayQueue,&r);
#if ENABLE_MQTT
        if (networkQueue) xQueueOverwrite(networkQueue,&r);
#endif
    }
    delay(1);
}
