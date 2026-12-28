#pragma once
#include "brightness.hpp"
#include "game_wire.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace cp::game {
using Picture=std::array<std::uint8_t,64*64*3>;
constexpr int defaultContrast=38, sceneRows=53;

// Draw the counters in physical pixels after tone mapping. Original 4x7
// digits sit on a black strip for legible numbers even in a bright room.
inline void counters(Picture& rgb,const Status& status){
    if(!status.visible())return;
    static constexpr unsigned digits[10][7]={
        {6,9,9,9,9,9,6}, {2,6,2,2,2,2,7}, {6,9,1,2,4,8,15},
        {14,1,1,6,1,1,14}, {1,3,5,9,15,1,1}, {15,8,8,14,1,1,14},
        {6,8,8,14,9,9,6}, {15,1,1,2,4,4,4}, {6,9,9,6,9,9,6}, {6,9,9,7,1,1,6}
    };
    static constexpr unsigned icons[3][7]={
        {0,10,31,31,14,4,0}, {31,17,21,21,17,14,4}, {4,14,14,14,14,0,14}
    };
    static constexpr unsigned color[]={0xff0000,0x00dfff,0xffcb00};
    auto pixel=[&](int x,int y,unsigned c){
        const int i=3*(64*x+y);
        rgb[i]=std::uint8_t(c>>16);rgb[i+1]=std::uint8_t(c>>8);rgb[i+2]=std::uint8_t(c);
    };
    for(int x=0;x<64;x++)for(int y=sceneRows;y<64;y++)pixel(x,y,0);
    const int value[]={status.health,status.armor,status.ammo};
    for(int k=0;k<3;k++){
        int n=std::min(999,value[k]);
        const int len=n>=100?3:n>=10?2:1;
        const int left=22*k+(3-len)*5/2;
        for(int y=0;y<7;y++)for(int x=0;x<5;x++)
            if(icons[k][y]&(16>>x))pixel(left+x,55+y,color[k]);
        const auto ink=(!k && n<=25) || (k==2 && !n)?0xff7000:0xf8f8f8;
        if(n<0){ // A weapon without an ammo counter.
            for(int x=0;x<4;x++)pixel(left+6+x,58,ink);
            continue;
        }
        for(int pos=len-1;pos>=0;--pos,n/=10)
            for(int y=0;y<7;y++)for(int x=0;x<4;x++)
                if(digits[n%10][y]&(8>>x))pixel(left+6+pos*5+x,55+y,ink);
    }
}

// Work in the energy domain of the two-plane panel. A logarithmic reference
// keeps dim textures above black and leaves room above the wall midtones.
// A bounded fraction of the scene histogram spreads similar shades apart.
// The slider controls the slope about middle grey, independent of PWM.
class Contrast {
    std::array<std::array<std::uint8_t,256>,256> response{};
    std::array<float,256> reference{},adapted{};
    bool initialized=false;
public:
    Contrast(){
        for(int p=0;p<256;p++){
            reference[p]=float(std::log1p(p/4.)/std::log1p(255./4));
            for(int c=0;c<256;c++){
                const double energy=p/255.*std::pow(c/255.,1.36);
                response[p][c]=std::uint8_t(std::lround(255*std::pow(energy,1./hub75::CHANNEL_GAMMA)));
            }
        }
    }
    void reset(){initialized=false;}
    void apply(Picture& rgb,int slider=defaultContrast,bool fresh=true){
        const float gain=0.46f+.0135f*std::clamp(slider,0,100);
        std::array<unsigned,257> histogram{};
        std::array<std::uint8_t,4096> peak{};
        for(int i=0;i<4096;i++){
            peak[i]=std::max({rgb[3*i],rgb[3*i+1],rgb[3*i+2]});
            if(i%64<sceneRows && peak[i])++histogram[peak[i]+1];
        }
        for(int i=1;i<=256;i++)histogram[i]+=histogram[i-1];
        std::array<int,256> level{};
        for(int p=1;p<256;p++){
            if(!initialized || fresh){
                const int radius=2+p/8;
                const int lo=std::max(0,p-radius),hi=std::min(256,p+radius+1);
                const float rank=(histogram[lo]+histogram[hi])/(2.f*std::max(1u,histogram[256]));
                const float target=.68f*reference[p]+.32f*rank;
                adapted[p]=initialized?.87f*adapted[p]+.13f*target:target;
            }
            const float distance=adapted[p]-.5f;
            float light=.5f+distance*gain/(1+2*std::abs(distance)*(gain-1));
            // Taper into real black and retain isolated white flashes.
            light=std::min(light,p/9.f);
            light=std::max(light,(p-150)/105.f);
            level[p]=int(std::lround(255*light));
        }
        initialized=true;
        for(int x=0;x<64;x++)for(int y=0;y<64;y++){
            const int i=x*64+y,p=peak[i];
            if(p==0)continue;
            const int l=level[p];
            const int around=level[peak[x?i-64:i]]+level[peak[x<63?i+64:i]]
                +level[peak[y?i-1:i]]+level[peak[y<63 && y!=sceneRows-1?i+1:i]];
            // Sharpen boundaries, with a soft limit at both ends.
            const int edge=std::clamp((4*l-around)/5,-std::min(28,l/3),std::min(28,(255-l)/3));
            const auto& row=response[l+edge];
            for(int c=3*i;c<3*i+3;c++)rgb[c]=row[(int(rgb[c])*255+p/2)/p];
        }
    }
};
} // namespace cp::game
