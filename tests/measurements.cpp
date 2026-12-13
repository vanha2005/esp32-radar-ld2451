#include <cassert>
#include <cmath>
#include "logic.h"
#include "gps.h"

int main() {
    RadarReader radar;
    uint8_t frame[]={0xf4,0xf3,0xf2,0xf1,7,0,1,0,128,5,1,20,10,0xf8,0xf7,0xf6,0xf5};
    bool complete=false;
    for (auto b : frame) complete=radar.feed(b);
    assert(complete && radar.count==1);
    assert(evaluate(radar.targets,1,36,-1).level==DANGER);
    assert(evaluate(radar.targets,1,0,-1).level==UNKNOWN);
    Reading closing=evaluate(radar.targets,1,-1,1);
    assert(fabs(closing.ttc-0.9f)<0.001f && closing.level==DANGER);
    assert(evaluate(radar.targets,0,-1,1).ttc<0);
    Target otherDirection={5,0,0,20};
    assert(evaluate(&otherDirection,1,-1,1).ttc<0);
    Target batch[]={{100,0,1,12},{90,2,1,10},{101,0,1,20},{30,0,1,45},{5,12,1,5}};
    Reading edge=evaluate(batch,1,-1,1);
    assert(edge.filteredCount==1 && edge.distance==100 && edge.relative==12);
    Reading multi=evaluate(batch,5,-1,1);
    assert(multi.radarCount==5 && multi.filteredCount==2 && multi.distance==30 && multi.relative==45);
    Reading outside=evaluate(batch+1,2,-1,1);
    assert(outside.radarCount==2 && outside.filteredCount==0 && outside.relative==-1);
    Reading empty=evaluate(nullptr,0,-1,1);
    assert(empty.radarCount==0 && empty.filteredCount==0 && empty.relative==-1);
    Reading unavailable;
    assert(unavailable.radarCount==-1 && unavailable.filteredCount==-1);
    GpsSpeed gps;
    assert(strcmp(gps.status(0),"NO UART")==0);
    gps.feed('?',1);
    assert(strcmp(gps.status(1),"NO RMC")==0);
    const char *rmc="$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A\r\n";
    for (unsigned ms=100;ms<=1100;ms+=100)
        for (const char *p=rmc;*p;++p) gps.feed(*p,ms);
    assert(fabs(gps.get(1100)-41.4848)<.001);
    assert(gps.rateHz(1100)==10);
    assert(strcmp(gps.status(1100),"OK")==0);
    assert(gps.get(2601)<0);
    assert(strcmp(gps.status(2601),"NO UART")==0);
    const char *noFix="$GPRMC,123519,V,,,,,,,230394*33\r\n";
    for (const char *p=noFix;*p;++p) gps.feed(*p,2700);
    assert(strcmp(gps.status(2700),"NO FIX")==0);
}
