#include "logic.h"
#include "gps.h"
#include <cassert>
#include <cstdio>
int main() {
    struct Test {int d,angle,dir,relative; float speed; Level expected;};
    Test cases[]={{10,0,1,12,-1,CAUTION},{5,0,1,12,-1,DANGER},{11,0,1,12,-1,UNKNOWN},
        {5,0,0,12,5.4f,CLEAR},{3,0,0,10,5.4f,CAUTION},{3,0,0,0,12.6f,DANGER},
        {30,0,1,90,36,DANGER},{2,0,1,3,-1,CAUTION},{10,10,0,0,18,CLEAR},
        {11,10,0,0,18,UNKNOWN},{100,1,1,10,36,CLEAR},{100,2,1,10,36,UNKNOWN},
        {20,0,0,50,2.99f,UNKNOWN},{20,0,0,50,3,CLEAR},{15,0,1,0,36,CLEAR}};
    puts("id,D,angle,dir,Vrel,v,Dsafe,TTC,status,expected,level");
    int id=0;
    for(auto c:cases){
        Target t{c.d,c.angle,c.dir,c.relative};
        Reading r=evaluate(&t,1,c.speed,APPROACH_RAW);
        printf("%d,%d,%d,%d,%d,%.2f,%.4f,%.4f,%s,%d,%d\n",++id,c.d,c.angle,c.dir,c.relative,c.speed,r.threshold,r.ttc,r.status,c.expected,r.level);
        assert(r.level==c.expected);
    }
    RadarReader radar;
    unsigned char bytes[]={0xaa,0xf4,0xf3,0xf2,0xf1,0xff,0xff,0xf4,0xf3,0xf2,0xf1,0,0,0xf8,0xf7,0xf6,0xf0,0xf4,0xf3,0xf2,0xf1,0,0,0xf8,0xf7,0xf6,0xf5};
    int frames=0;
    for(auto b:bytes) if(radar.feed(b))++frames;
    assert(frames==1 && radar.count==0);
    GpsSpeed gps;
    for(char c:"$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*00\r\n")gps.feed(c,123);
    assert(gps.get(123)<0 && !strcmp(gps.status(123),"NO RMC"));
    fprintf(stderr,"Passed: %d cases, radar recovery, GPS invalid checksum.\n",id);
}
