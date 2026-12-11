#pragma once
#include "settings.h"
#include "radar.h"
#include <math.h>

enum Level { UNKNOWN, CLEAR, CAUTION, DANGER };
struct Reading {
    const char *status="START";
    Level level=UNKNOWN;
    float distance=-1, speed=-1, relative=-1, ttc=-1, threshold=-1;
    int direction=-1;
    uint32_t timeMs=0;
};

inline Reading evaluate(const Target *targets, unsigned count, float kmh, int approaching) {
    Reading r;
    r.speed=kmh;
    bool dynamic=kmh>=3;
    r.threshold=dynamic ? kmh/3.6f+1.5f : -1;
    r.status=count ? "OUTSIDE" : "NO TARGET";
    for (unsigned i=0; i<count; ++i) {
        Target t=targets[i];
        float lateral=t.distance*sinf(t.angle*0.017453293f);
        if (t.distance>50 || abs(t.angle)>10 || fabsf(lateral)>1.75f) continue;
        Level severity=UNKNOWN;
        if (dynamic) {
            severity=t.distance<=0.6f*r.threshold ? DANGER :
                     t.distance<=r.threshold ? CAUTION : CLEAR;
        }
        float ttc=-1;
        if (approaching>=0 && t.direction==approaching && t.speed>0) {
            ttc=t.distance/(t.speed/3.6f);
            if (ttc<=TTC_DANGER) severity=DANGER;
            else if (ttc<=TTC_WARN && severity<CAUTION) severity=CAUTION;
        }
        if (r.distance>=0 && (severity<r.level ||
            (severity==r.level && t.distance>=r.distance))) continue;
        r.distance=t.distance; r.relative=t.speed; r.direction=t.direction; r.ttc=ttc; r.level=severity;
        r.status=severity==DANGER ? "DANGER" : severity==CAUTION ? "CAUTION" :
                 severity==CLEAR ? "CLEAR" : kmh<0 ? "GPS INVALID" : "LOW SPEED";
    }
    return r;
}
