#pragma once
#include "game_wire.hpp"
#include <algorithm>
#include <array>
#include <cstdint>

namespace cp::game {
using Picture=std::array<std::uint8_t,64*64*3>;
constexpr int sceneRows=53;
enum class Framing { Square, Classic, Focus };

struct Region {
    int width, height, top, rows;
    int end()const{return top+rows;}
};

inline Region region(Framing view,int lines,bool hud){
    // 320x200 pixels are intended for a 4:3 display. The source pixels
    // are 1.2 times as tall as they are wide. Leave 11 rows for counters.
    if(!hud)return view==Framing::Square?Region{320,200,0,64}:Region{320,200,8,48};
    const int h=lines==168?168:200;
    if(view==Framing::Square)return {320,h,0,sceneRows};
    if(view==Framing::Classic){
        const int rows=h==168?40:48;
        return {320,h,(sceneRows-rows)/2,rows};
    }
    // Fit the height. Remove the same number of pixels at either side.
    return {h==168?244:290,h,0,sceneRows};
}

// Each destination pixel covers at most six source pixels on either axis.
// Integer overlap weights keep the total coverage exact, including at the
// fractional boundaries of a 168-to-40 or 244-to-64 reduction.
struct Span {
    int start=0,count=0;
    int weights[6]{};
    void set(int i,int src,int dst){
        const int lo=i*src,hi=lo+src;
        start=lo/dst;
        count=(hi+dst-1)/dst-start;
        for(int p=0;p<count;p++){
            const int a=(start+p)*dst;
            weights[p]=std::min(hi,a+dst)-std::max(lo,a);
        }
    }
};

inline Region resample(const Packet& frame,Framing view,Picture& dest){
    const Region area=region(view,frame.viewHeight,frame.status.visible());
    std::array<Span,64> columns;
    const int left=(width-area.width)/2;
    for(int x=0;x<64;x++)columns[x].set(x,area.width,64);
    dest.fill(0);
    for(int y=0;y<area.rows;y++){
        Span rows;
        rows.set(y,area.height,area.rows);
        for(int x=0;x<64;x++){
            const auto& col=columns[x];
            unsigned r=0,g=0,b=0;
            for(int j=0;j<rows.count;j++){
                const auto* src=frame.pixels.data()+(rows.start+j)*width+left+col.start;
                for(int k=0;k<col.count;k++){
                    const unsigned v=frame.palette[src[k]];
                    const unsigned weight=rows.weights[j]*col.weights[k];
                    r+=weight*(v>>11);
                    g+=weight*((v>>5)&63);
                    b+=weight*(v&31);
                }
            }
            const auto normalize=[&](unsigned sum,unsigned scale){
                const unsigned total=area.width*area.height*scale;
                return std::uint8_t((sum*255+total/2)/total);
            };
            const int i=3*(64*x+y+area.top);
            dest[i]=normalize(r,31);
            dest[i+1]=normalize(g,63);
            dest[i+2]=normalize(b,31);
        }
    }
    return area;
}
} // namespace cp::game
