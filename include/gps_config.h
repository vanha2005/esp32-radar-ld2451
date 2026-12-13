#pragma once
#include <Arduino.h>

// UBX-CFG messages affect RAM only (no CFG-CFG save).
inline void sendGpsConfig(HardwareSerial &port, uint8_t id, const uint8_t *payload, uint8_t len) {
    uint8_t header[]={0xb5,0x62,0x06,id,len,0};
    uint8_t a=0,b=0;
    for (unsigned i=2;i<sizeof(header);++i) { a+=header[i]; b+=a; }
    for (unsigned i=0;i<len;++i) { a+=payload[i]; b+=a; }
    port.write(header,sizeof(header));
    port.write(payload,len);
    port.write(a);
    port.write(b);
}

inline void requestGpsRate(HardwareSerial &port) {
    // At 9600 baud there is room for RMC at 10 Hz, not the full NMEA stream.
    for (uint8_t id : {0,1,2,3,4,5,8}) {
        uint8_t message[]={0xf0,id,static_cast<uint8_t>(id==4)};
        sendGpsConfig(port,0x01,message,sizeof(message));
    }
    const uint8_t rate[]={100,0,1,0,1,0};
    sendGpsConfig(port,0x08,rate,sizeof(rate));
}
