#include "logic.h"
#include "gps.h"
#include <cassert>
#include <vector>
#include <deque>
#include <cstdio>
struct ReplayPort {
    std::deque<int> input;
    int available() const {return int(input.size());}
    int availableForWrite() const {return 0;}
    int read() {int b=input.front();input.pop_front();return b;}
    void send(std::initializer_list<int> data){input.insert(input.end(),data);}
} Serial1,Serial2;
void requestGpsRate(ReplayPort&) {}
bool state[40]={};
void digitalWrite(int pin,bool high){state[pin]=high;}
#include "extracted.h"

int main(){
    puts("group,ms,status,level,D,N,filtered,green,yellow,red,sound");
    auto probe=[](const char *group,unsigned now,Reading r){
        outputs(r.level,now);
        printf("%s,%u,%s,%d,%.0f,%d,%d,%d,%d,%d,%d\n",group,now,r.status,int(r.level),r.distance,r.radarCount,r.filteredCount,state[GREEN],state[YELLOW],state[RED],state[BUZZER]);
    };
    auto expect=[&](unsigned ms,const char *status, Level level, int d){
        auto r=realReading(ms);
        probe("frame",ms,r);
        assert(!strcmp(r.status,status)&&r.level==level&&r.distance==d);
    };
    expect(0,"RADAR NO UART",UNKNOWN,-1);
    Serial2.send({1,2});
    expect(10,"RADAR NO FRAME",UNKNOWN,-1);
    Serial2.send({244,243,242,241,7,0,1,1,128,2,1,3,10,248,247,246,245});
    expect(100,"CAUTION",CAUTION,2);
    expect(320,"CAUTION",CAUTION,2);
    expect(321,"HOLD",CAUTION,-1);
    expect(399,"HOLD",CAUTION,-1);
    expect(400,"STALE",UNKNOWN,-1);
    expect(2600,"STALE",UNKNOWN,-1);
    expect(2601,"RADAR NO UART",UNKNOWN,-1);
    Serial2.send({244,243,242,241,0,0,248,247,246,245});
    expect(2700,"NO TARGET",UNKNOWN,-1);
    for(int v:{1,2,3}){
        Reading r;r.level=Level(v);r.status=v==1?"CLEAR":v==2?"CAUTION":"DANGER";
        for(unsigned i:{0,49,50,99,100,249,250,499,500,999,1000}){
            probe("pin",3000+2000*v+i,r);
            assert(state[GREEN]==(v==1));
            assert(state[YELLOW]==(v==2 && (i<250 || (i>=500 && i<750) || i==1000)));
            assert(state[RED]==(v==3 && (i==0||i==49||i==100||i==249||i==500||i==1000)));
            assert(state[BUZZER]==(v==3 || (v==2 && (i<100 || i==1000))));
        }
    }
    Target a{9,0,0,5},b{15,0,1,36};
    Target orders[][2]={{a,b},{b,a}};
    for(auto &pair:orders){
        auto r=evaluate(pair,2,36,1);
        probe("order",12000,r);
        assert(r.distance==15 && r.relative==36 && r.level==DANGER && r.filteredCount==2);
    }
}
