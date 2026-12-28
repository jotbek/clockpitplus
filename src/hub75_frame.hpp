#pragma once
#include "hub75_gpio.hpp"
#include "brightness.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace hub75 {
constexpr int SIDE=64, ROWS=32, PLANES=2;
constexpr int PEAK=80;  // Upper bound on simultaneous colour channels in both halves.
constexpr int PARTS=(6*SIDE+PEAK-1)/PEAK;
using Pixels=std::array<std::uint8_t, SIDE*SIDE*3>;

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

// Two weighted pulses per pixel. Distribute sub-level energy over space only.
// An unchanged input always has the same output, including while paused.
struct Encoder {
    // Toroidal void-and-cluster ranks, one of each threshold per 16x16 tile.
    // All three channels share the threshold to keep greys neutral.
    static constexpr std::uint8_t rank[256]={
        230,143,209, 49,190,245, 42,179, 61,147,120,232,157, 22, 82, 59,
        110, 34, 74,234,154, 71,137, 97,251,208, 18, 46, 92,247,218,163,
        182,203,135,  7,119, 21,229,161,  1, 85,170,138,187, 37,131,  3,
         50,253, 95,169,212, 84,198, 51,126,196, 62,239,111, 66,199,102,
        151, 16, 65,227, 36,109,176, 27,233,103, 33,214, 10,166,243, 78,
        175,113,189,129,159, 58,224,134, 69,180,153,124, 86,141, 19,221,
         32,235, 44, 81,246, 12,148, 87,252,  8,200, 47,226,185, 56,122,
         91,204,146, 23,194,101,211, 41,164,116, 79,244, 26,106,207,158,
          0, 68,105,219,168, 67,123,186, 24,222, 60,133,173, 76, 39,240,
        140,178,249, 48,132,  6,242, 55,144, 98,193,155, 14,215,127,192,
         35,118, 17,156, 94,201, 83,225,177,  2,238, 43,112,255, 63, 88,
        237,202, 75,228,183, 29,139, 38,117, 72,213, 90,181,149, 11,167,
         52,100,145, 40,115,254,171, 96,205,162,128, 30, 54,197,104,220,
        160,188,  4,217, 57, 73, 20,236, 53, 13,248,142,231, 77,136, 28,
        121, 70,241,130,165,206,152,125,191, 80,172, 99,  5,210, 45,250,
         15, 93,174, 25,107, 89,  9,223,108, 31,216, 64,184,114,150,195
    };
    std::array<unsigned,256> curve{};
    std::array<unsigned,256> weighted{};
    int lastBrightness=-1,lastCeiling=0;
    Encoder() {
        for (int i=0;i<256;++i)
            curve[i]=unsigned(std::lround(768*std::pow(i/255.0,1.65)));
    }
    void encode(const Pixels &pixels, int timestamp, Frame &f, int brightness=255,int ceiling=20) {
        f=Frame{};
        f.timestamp=timestamp;
        brightness=std::clamp(brightness,0,brightnessLimit(ceiling));
        f.brightness=brightness;
        if(!brightness)return;
        if(brightness!=lastBrightness || ceiling!=lastCeiling) {
            // Apply the remaining gain after the colour curve. One unit of
            // exposure has 256 spatial steps.
            const double gain=double(brightness*referenceTicks(ceiling))/(255*exposureTicks(brightness,ceiling));
            for(unsigned i=0;i<256;++i)
                weighted[i]=unsigned(std::lround(curve[i]*gain));
            lastBrightness=brightness;
            lastCeiling=ceiling;
        }
        for (int y=0;y<ROWS;++y) {
            for (int x=0;x<SIDE;++x) {
                const unsigned threshold=rank[(y%16)*16+x%16];
                for (int half=0;half<2;++half) {
                    int i=(x*SIDE+y+half*ROWS)*3;
                    for (int c=0;c<3;++c,++i) {
                        const unsigned sum=weighted[pixels[i]]+threshold;
                        const Word channel=bit(lines[half*3+c]);
                        if (sum&256) f.rows[0][y].add(x,channel);
                        if (sum&512) f.rows[1][y].add(x,channel);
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
    if(f.brightness<0 || f.brightness>MAX_BRIGHTNESS || (!f.brightness && f.pulses))return false;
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
