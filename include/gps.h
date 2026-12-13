#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// Doc ca truong rong va kiem tra checksum truoc khi cap nhat van toc.
class GpsSpeed {
public:
    void feed(char c, uint32_t now) {
        lastByte=now; sawByte=true;
        if (c=='$') { used=0; collecting=true; return; }
        if (!collecting || c=='\r') return;
        if (c=='\n') {
            collecting=false; line[used]=0; parse(now); return;
        }
        if (used+1>=sizeof(line)) { collecting=false; return; }
        line[used++]=c;
    }
    float get(uint32_t now) const { return now-updated<=1500 ? speed : -1; }
    float rateHz(uint32_t now) const { return now-updated<=1500 ? measuredHz : 0; }
    const char *status(uint32_t now) const {
        if (!sawByte || now-lastByte>1500) return "NO UART";
        if (!received || now-updated>1500) return "NO RMC";
        if (!validNavigation) return "NO FIX";
        return speed>=0 ? "OK" : "NO SPEED";
    }
private:
    bool sawByte=false;
    uint32_t lastByte=0;
    char line[128]{};
    size_t used=0;
    bool collecting=false;
    float speed=-1;
    uint32_t updated=0;
    uint32_t windowStart=0;
    unsigned intervals=0;
    float measuredHz=0;
    bool received=false;
    bool validNavigation=false;
    void parse(uint32_t now) {
        if (strncmp(line,"GPRMC,",6) && strncmp(line,"GNRMC,",6)) return;
        char *star=strchr(line,'*');
        if (!star || strlen(star+1)!=2) return;
        unsigned sum=0;
        for (char *p=line;p<star;++p) sum^=uint8_t(*p);
        if (strspn(star+1,"0123456789abcdefABCDEF")!=2 || sum!=strtoul(star+1,nullptr,16)) return;
        *star=0;
        char *next=line, *fields[8]{};
        for (char *&field: fields) {
            if (!next) return;
            field=next; next=strchr(next,',');
            if (next) *next++=0;
        }
        if (!received || now-updated>1500) {
            received=true; windowStart=now; intervals=0; measuredHz=0;
        } else {
            ++intervals;
            if (now-windowStart>=1000) {
                measuredHz=1000.0f*intervals/(now-windowStart);
                windowStart=now; intervals=0;
            }
        }
        updated=now; speed=-1;
        validNavigation = strcmp(fields[2],"A")==0;
        if (!validNavigation || !*fields[7]) return;
        char *end;
        float knots=strtof(fields[7],&end);
        if (!*end && isfinite(knots) && knots>=0) speed=knots*1.852f;
    }
};
