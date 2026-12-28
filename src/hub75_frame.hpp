#pragma once
#include "hub75_gpio.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace hub75 {
constexpr int SIDE=64, ROWS=32, PLANES=2;
constexpr int PEAK=80;  // Upper bound on simultaneous colour channels in both halves.
constexpr int PARTS=(6*SIDE+PEAK-1)/PEAK;
using Pixels=std::array<std::uint8_t, SIDE*SIDE*3>;

// Each worker has a local ceiling. Use a short OE window to dim the whole
// panel before reducing individual RGB levels. Keep at least 2 us per pulse.
constexpr int exposureTicks(int brightness,int ceiling){
    return std::max(20,(brightness*ceiling+254)/255);
}

struct Row {
    Word mask[PARTS][SIDE]{};
    int count=0;
    int parts() const { return (count+PEAK-1)/PEAK; }
    void add(int x, Word channel) {
        mask[count/PEAK][x]|=channel;
        ++count;
    }
};
struct Frame {
    Row rows[PLANES][ROWS];
    int timestamp=0;
    int pulses=0;
    int peak=0;
    int brightness=255;
};

// Two weighted pulses per pixel. A fixed-point residual carries sub-level
// detail into subsequent scans. Stagger initial phase spatially to break up
// large synchronous flashes. The same seed for RGB keeps grey pixels neutral.
struct Encoder {
    std::array<unsigned,256> curve{};
    std::array<std::uint16_t,SIDE*SIDE*3> residual{};
    std::array<unsigned,256> weighted{};
    int lastBrightness=-1,lastCeiling=0;
    Encoder() {
        for (int i=0;i<256;++i)
            curve[i]=unsigned(std::lround(768*std::pow(i/255.0,1.65)));
        unsigned seed=0x5EED823u;
        for (int i=0;i<SIDE*SIDE;++i) {
            seed=1664525u*seed+1013904223u;
            for (int c=0;c<3;++c) residual[3*i+c]=seed>>16;
        }
    }
    void encode(const Pixels &pixels, int timestamp, Frame &f, int brightness=255,int ceiling=20) {
        f=Frame{};
        f.timestamp=timestamp;
        f.brightness=brightness;
        if(!brightness)return;
        if(brightness!=lastBrightness || ceiling!=lastCeiling) {
            // Apply the residual gain after the colour curve, with another
            // eight fractional bits. No rounding of dim RGB values to bytes.
            const double gain=double(brightness*ceiling)/(255*exposureTicks(brightness,ceiling));
            for(unsigned i=0;i<256;++i)
                weighted[i]=unsigned(std::lround(256*curve[i]*gain));
            lastBrightness=brightness;
            lastCeiling=ceiling;
        }
        for (int y=0;y<ROWS;++y) {
            for (int x=0;x<SIDE;++x) {
                for (int half=0;half<2;++half) {
                    int i=(x*SIDE+y+half*ROWS)*3;
                    for (int c=0;c<3;++c,++i) {
                        const unsigned sum=weighted[pixels[i]]+residual[i];
                        residual[i]=std::uint16_t(sum);
                        const Word channel=bit(lines[half*3+c]);
                        if (sum&65536) f.rows[0][y].add(x,channel);
                        if (sum&131072) f.rows[1][y].add(x,channel);
                    }
                }
            }
            for (int p=0;p<PLANES;++p) {
                const Row &row=f.rows[p][y];
                f.pulses+=row.parts();
                f.peak=std::max(f.peak,std::min(PEAK,row.count));
            }
        }
    }
};

// Validate the packed masks without touching GPIO, including split rows.
inline bool valid(const Frame &f) {
    if(f.brightness<0 || f.brightness>255 || (!f.brightness && f.pulses))return false;
    int pulses=0,peak=0;
    for (auto &plane:f.rows) for (auto &row:plane) {
        if (row.count<0 || row.count>SIDE*6) return false;
        Word seen[SIDE]={};
        int total=0;
        for (int part=0;part<row.parts();++part) {
            int n=0;
            for (int x=0;x<SIDE;++x) {
                const Word m=row.mask[part][x];
                if (m&(~DATA|seen[x])) return false;
                n+=__builtin_popcount(m);
                seen[x]|=m;
            }
            if (n<=0 || n>PEAK) return false;
            peak=std::max(peak,n);
            total+=n;
            ++pulses;
        }
        if (total!=row.count) return false;
    }
    return peak==f.peak && pulses==f.pulses;
}
}
