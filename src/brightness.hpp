#pragma once
#include <algorithm>

namespace hub75 {
// On the extended profile, 255 still means 8/16 us. Previously saved scenes
// and the whole low-light curve stay unchanged. One tick is 100 ns.
constexpr int EXTENDED_TICKS=160, MAX_BRIGHTNESS=510;
constexpr int brightnessLimit(int ceiling){return ceiling==EXTENDED_TICKS?MAX_BRIGHTNESS:255;}
constexpr int referenceTicks(int ceiling){return std::min(ceiling,80);}
constexpr int exposureTicks(int brightness,int ceiling){
    const int level=std::clamp(brightness,0,brightnessLimit(ceiling));
    return std::max(20,(level*referenceTicks(ceiling)+254)/255);
}
}
