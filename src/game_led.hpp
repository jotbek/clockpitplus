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
} // namespace cp::game
