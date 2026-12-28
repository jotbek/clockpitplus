#pragma once
#include <algorithm>
#include <cmath>

namespace hub75 {
// On the extended profile, 255 still means 8/16 us. Previously saved scenes
// and the whole low-light curve stay unchanged. One tick is 100 ns.
constexpr int EXTENDED_TICKS=160, MAX_BRIGHTNESS=510;
constexpr double CHANNEL_GAMMA=1.65;
constexpr int brightnessLimit(int ceiling){return ceiling==EXTENDED_TICKS?MAX_BRIGHTNESS:255;}
constexpr int referenceTicks(int ceiling){return std::min(ceiling,80);}
constexpr int exposureTicks(int brightness,int ceiling){
    const int level=std::clamp(brightness,0,brightnessLimit(ceiling));
    return std::max(20,(level*referenceTicks(ceiling)+254)/255);
}
constexpr double colorGain(int level,int ceiling){
    return double(level*referenceTicks(ceiling))/(255*exposureTicks(level,ceiling));
}
// Smallest source value guaranteed one full step on the two-plane panel.
// Return 256 when even full intensity needs spatial dithering.
inline int stableChannel(int level,int ceiling){
    const double gain=colorGain(level,ceiling);
    if(gain<1./3)return 256;
    return int(std::ceil(255*std::pow(1./(3*gain),1./CHANNEL_GAMMA)));
}
}
