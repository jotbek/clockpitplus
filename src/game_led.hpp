#pragma once
#include "brightness.hpp"
#include "game_view.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace cp::game {
constexpr int defaultContrast=38;

// Draw the counters in physical pixels after tone mapping. Original 4x7
// digits sit on a black strip for legible numbers even in a bright room.
inline void counters(Picture& rgb,const Status& status,int top=sceneRows){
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
    top=std::clamp(top,0,sceneRows);
    for(int x=0;x<64;x++)for(int y=top;y<64;y++)pixel(x,y,0);
    const int value[]={status.health,status.armor,status.ammo};
    for(int k=0;k<3;k++){
        int n=std::min(999,value[k]);
        const int len=n>=100?3:n>=10?2:1;
        const int left=22*k+(3-len)*5/2;
        for(int y=0;y<7;y++)for(int x=0;x<5;x++)
            if(icons[k][y]&(16>>x))pixel(left+x,top+2+y,color[k]);
        const auto ink=(!k && n<=25) || (k==2 && !n)?0xff7000:0xf8f8f8;
        if(n<0){ // A weapon without an ammo counter.
            for(int x=0;x<4;x++)pixel(left+6+x,top+5,ink);
            continue;
        }
        for(int pos=len-1;pos>=0;--pos,n/=10)
            for(int y=0;y<7;y++)for(int x=0;x<4;x++)
                if(digits[n%10][y]&(8>>x))pixel(left+6+pos*5+x,top+2+y,ink);
    }
}

// Shape the light delivered by the two PWM planes. A stable reference
// anchors exposure as we turn. The room histogram separates nearby shades.
// Neither the HUD nor the phone's palette goes through this curve.
class Contrast {
    std::array<std::array<std::uint8_t,256>,256> response{};
    std::array<float,256> reference{},adapted{};
    bool initialized=false;
public:
    Contrast(){
        for(int p=0;p<256;p++){
            reference[p]=float(p*395./(255.*(140+p)));
            for(int c=0;c<256;c++){
                double energy=p*std::pow(c/255.,1.47);
                // Near a native level use fewer isolated dither dots. Preserve
                // a slope between levels and retain real black and white.
                const double nearest=85*std::round(energy/85.);
                if(nearest==85 || nearest==170)
                    energy+=(nearest-energy)*std::max(0.,.58-std::abs(nearest-energy)/35.);
                response[p][c]=std::uint8_t(std::lround(255*std::pow(energy/255.,1./hub75::CHANNEL_GAMMA)));
            }
        }
    }
    void reset(){initialized=false;}
    void apply(Picture& rgb,int slider=defaultContrast,bool fresh=true,int top=0,int bottom=64){
        const float gain=0.46f+.0135f*std::clamp(slider,0,100);
        std::array<unsigned,257> histogram{};
        std::array<std::uint8_t,4096> peak{};
        for(int x=0;x<64;x++)for(int y=top;y<bottom;y++){
            const int i=x*64+y;
            auto* c=&rgb[3*i];
            // RGB565 gives green an extra bit. Near-neutral stone otherwise
            // develops green/magenta speckles as it crosses a PWM threshold.
            const int high=std::max({c[0],c[1],c[2]}),low=std::min({c[0],c[1],c[2]});
            if(low && high-low<=5)c[0]=c[1]=c[2]=std::uint8_t((c[0]+2*c[1]+c[2]+2)/4);
            peak[i]=std::max({c[0],c[1],c[2]});
            if(peak[i])++histogram[peak[i]+1];
        }
        for(int i=1;i<=256;i++)histogram[i]+=histogram[i-1];
        std::array<int,256> level{};
        for(int p=1;p<256;p++){
            if(!initialized || fresh){
                const int radius=6+p/8;
                const int lo=std::max(0,p-radius),hi=std::min(256,p+radius+1);
                const float rank=(histogram[lo]+histogram[hi])/(2.f*std::max(1u,histogram[256]));
                const float target=.09f+.54f*reference[p]+.37f*rank;
                adapted[p]=initialized?.87f*adapted[p]+.13f*target:target;
            }
            const float distance=adapted[p]-.5f;
            float light=.5f+distance*gain/(1+2*std::abs(distance)*(gain-1));
            // Taper into real black and retain isolated white flashes.
            light=std::min(light,p/29.f);
            light=std::max(light,(p-150)/105.f);
            level[p]=int(std::lround(255*light));
        }
        initialized=true;
        for(int x=0;x<64;x++)for(int y=top;y<bottom;y++){
            const int i=x*64+y,p=peak[i];
            if(p==0)continue;
            const int center=level[p];
            const int left=level[peak[x?i-64:i]],right=level[peak[x<63?i+64:i]];
            const int up=level[peak[y>top?i-1:i]],down=level[peak[y+1<bottom?i+1:i]];
            // Smooth small differences only. Nearby walls must not bleed
            // through a doorway or turn a thin sprite into the background.
            const int dx=x?64:0,rx=x<63?64:0,dy=y>top?1:0,by=y+1<bottom?1:0;
            const int corners=level[peak[i-dx-dy]]+level[peak[i+rx-dy]]
                +level[peak[i-dx+by]]+level[peak[i+rx+by]];
            const auto match=[&](int other){
                const int d=other-center;
                return d*std::max(0,32-std::abs(d))/32;
            };
            const int l=p==255?255:center+(match(left)+match(right)+match(up)+match(down))/4;
            // The four diagonals carry half weight. Give silhouettes a
            // stronger dark edge than the highlight on the other side.
            const int local=4*l-left-right-up-down;
            const int delta=local+(4*l-corners)/2;
            const int boost=delta<0?std::min(0,delta+46)*2/3:std::max(0,delta-46)/3;
            const int edge=std::clamp(boost,-std::min(50,l*2/5),std::min(26,(255-l)/2));
            const auto& row=response[l+edge];
            for(int c=3*i;c<3*i+3;c++)rgb[c]=row[(int(rgb[c])*255+p/2)/p];
        }
    }
};
} // namespace cp::game
