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
    int radarCount=-1, filteredCount=-1; // -1: no current frame; 0: valid empty count
    float gpsHz=0;
    const char *gpsStatus="NO UART";
};

inline float safeDistance(float kmh) {
    if (kmh<STOP_SPEED_KMH || !isfinite(kmh)) return -1;
    return kmh/3.6f*HEADWAY_S+BUFFER_M;
}

inline Level distanceLevel(float distance, float threshold) {
    if (threshold<0) return UNKNOWN;
    if (distance<=DANGER_RATIO*threshold) return DANGER;
    return distance<=threshold ? CAUTION : CLEAR;
}

inline Reading evaluate(const Target *targets, unsigned count, float kmh, int approaching) {
    Reading r;
    r.speed=kmh;
    // LD2451 reports whole metres; it cannot resolve the stop threshold.
    r.threshold=safeDistance(kmh);
    r.status=count ? "OUTSIDE" : "NO TARGET";
    r.radarCount=count;
    r.filteredCount=0;
    for (unsigned i=0; i<count; ++i) {
        Target t=targets[i];
        float lateral=t.distance*sinf(t.angle*0.017453293f);
        if (t.distance>RADAR_MAX_DISTANCE_M || abs(t.angle)>10 || fabsf(lateral)>1.75f) continue;
        ++r.filteredCount;
        Level severity=distanceLevel(t.distance,r.threshold);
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
