#pragma once
#include "brightness.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace cp::game {
// Box filtering to 64 pixels wide averages small highlights into very dark
// texels. Lift the shadow range in LED energy, then invert the panel curve.
// Keep the original RGB565 preview, physical pulse limit and black unchanged.
class LedTone {
    std::array<std::array<std::uint8_t,256>,256> levels{};
public:
    LedTone(){
        for(int p=1;p<256;p++){
            const double x=std::max(0,p-6)/249.;
            const double exposure=.84*(1.06*x)/(x+.06)+.16*x;
            for(int c=1;c<=p;c++){
                double v=3*exposure*std::pow(double(c)/p,1.32);
                // Favor the stable levels of the two-plane panel in nearly
                // flat regions. Intermediate values still use fixed ranks.
                double step=std::floor(v);
                v=step+std::clamp((v-step-.19)/.62,0.,1.);
                levels[p][c]=std::uint8_t(std::lround(255*std::pow(v/3.,1./hub75::CHANNEL_GAMMA)));
            }
        }
    }
    void apply(std::array<std::uint8_t,64*64*3>& rgb)const{
        for(auto p=rgb.begin();p!=rgb.end();p+=3){
            const auto peak=std::max({p[0],p[1],p[2]});
            const auto& row=levels[peak];
            for(int c=0;c<3;c++)p[c]=row[p[c]];
        }
    }
};

// Resolve stairs, doors and silhouettes on a two-bit display. Adapt to the
// upper midtones in the room, excluding the brighter status strip. Limit
// the rate of change so a brief flash cannot darken the entire next view.
class Contrast {
    std::array<std::array<std::uint8_t,256>,256> response{};
    int exposure=0;
public:
    Contrast(){
        for(int p=0;p<256;p++){
            const double x=std::max(0,p-6)/249.;
            const double light=.86*(1.009*x*x)/(x*x+.009)+.14*x;
            for(int c=0;c<256;c++){
                const double channel=light*std::pow(c/255.,1.62);
                response[p][c]=std::uint8_t(std::lround(255*std::pow(std::min(1.,channel),1./hub75::CHANNEL_GAMMA)));
            }
        }
    }
    void apply(std::array<std::uint8_t,64*64*3>& rgb){
        std::array<int,256> histogram{};
        std::array<int,4096> peak{};
        for(int i=0;i<4096;i++){
            peak[i]=std::max({rgb[3*i],rgb[3*i+1],rgb[3*i+2]});
            if(i%64<53)++histogram[peak[i]];
        }
        int cutoff=0,n=0;
        while(cutoff<255 && (n+=histogram[cutoff])<64*53*3/4)++cutoff;
        const int target=std::clamp((cutoff-6)*7/10,20,78);
        exposure=exposure?std::clamp(target,exposure-2,exposure+2):target;
        std::array<int,256> level{};
        // Anchor black and white. Spread the central range across the
        // threshold for a first and a second sustained LED pulse.
        for(int i=7;i<=255;i++){
            const int v=i-6;
            level[i]=6+(v*24*249)/(exposure*(249-v)+24*v);
        }
        for(int x=0;x<64;x++)for(int y=0;y<64;y++){
            const int i=x*64+y,p=peak[i];
            if(p==0)continue;
            const int around=peak[x?i-64:i]+peak[x<63?i+64:i]+peak[y?i-1:i]+peak[y<63?i+1:i];
            const int local=std::clamp((4*p-around)/9,-p/4,p/4);
            const auto& row=response[level[std::clamp(p+local,0,255)]];
            for(int c=3*i;c<3*i+3;c++)rgb[c]=row[(int(rgb[c])*255+p/2)/p];
        }
    }
};
} // namespace cp::game
