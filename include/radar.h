#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

struct Target {
    int distance, angle, direction, speed;
};

class RadarReader {
public:
    bool feed(uint8_t b) {
        data[used++] = b;
        while (used >= 4) {
            if (memcmp(data, "\xF4\xF3\xF2\xF1", 4)) { drop(1); continue; }
            if (used < 6) return false;
            size_t len = data[4] | (size_t(data[5]) << 8);
            if (len > sizeof(data)-10 || (len && (len<2 || (len-2)%5))) {
                drop(1); continue;
            }
            if (used < len+10) return false;
            if ((len && len != size_t(2+5*data[6])) ||
                memcmp(data+6+len, "\xF8\xF7\xF6\xF5", 4)) {
                drop(1); continue;
            }
            count = len ? data[6] : 0;
            for (unsigned i=0; i<count; ++i) {
                const uint8_t *p=data+8+5*i;
                targets[i]={p[1], int(p[0])-128, p[2], p[3]};
            }
            drop(len+10);
            return true;
        }
        return false;
    }
    unsigned count=0;
    Target targets[23]{};
private:
    uint8_t data[128]{};
    size_t used=0;
    void drop(size_t n) { used-=n; memmove(data,data+n,used); }
};
