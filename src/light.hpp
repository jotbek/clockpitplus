#pragma once
#include "graphics.hpp"

// Subpixel accents for a 64 by 64 display. All coordinates refer to LED
// centers. Every primitive clips at the panel, including off-screen launches.
namespace cp::fx {
constexpr float tau=6.28318530718f;
inline float unit(float x){return std::clamp(x,0.f,1.f);}
inline float smooth(float x){x=unit(x);return x*x*(3-2*x);}
inline float phase(float x){return x-std::floor(x);}
inline float envelope(float seconds){
    return smooth(seconds*3)*smooth((5-seconds)*1.8f);
}
inline float random(unsigned n){
    n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;n^=n>>16;
    return (n>>8)*(1.f/16777216);
}
// Deep black between neon features prevents stray dots on the HUB75 panel.
// The two shoulders near 132 and 200 favour the first two PWM steps after
// the colour curve. Keep full intensity for moving lights and reflections.
inline void neon(Frame& f){
    static constexpr auto table=[]{
        constexpr int stops[][2]={{0,0},{64,0},{77,21},{108,126},{130,133},
                                  {155,140},{186,195},{218,205},{255,255}};
        std::array<std::uint8_t,256> result{};
        int i=0;
        for(int x=0;x<256;x++){
            if(x>stops[i+1][0])++i;
            int width=stops[i+1][0]-stops[i][0];
            int rise=stops[i+1][1]-stops[i][1];
            result[x]=stops[i][1]+((x-stops[i][0])*rise+width/2)/width;
        }
        return result;
    }();
    for(auto& channel:f.data)channel=table[channel];
}
inline void dim(Frame& f,float amount) {
    const int light=int(256*unit(amount)+.5f);
    for(auto& c:f.data)c=(c*light+128)>>8;
}
inline void dissolve(Frame& f,const Frame& target,float amount) {
    const int w=int(256*unit(amount)+.5f);
    if(w==256){f=target;return;}
    for(std::size_t i=0;i<f.data.size();++i)
        f.data[i]=(f.data[i]*(256-w)+target.data[i]*w+128)>>8;
}
inline void dot(Frame& f,float x,float y,Color c,float power=1) {
    if(x<=-1||x>=64||y<=-1||y>=64||power<=0)return;
    const int a=int(std::floor(x)),b=int(std::floor(y));
    const float u=x-a,v=y-b;
    f.add(a,b,scale(c,(1-u)*(1-v)*power));
    f.add(a+1,b,scale(c,u*(1-v)*power));
    f.add(a,b+1,scale(c,(1-u)*v*power));
    f.add(a+1,b+1,scale(c,u*v*power));
}
inline void stroke(Frame& f,float x,float y,float u,float v,Color c,float power=1){
    const int n=std::max(1,int(std::ceil(std::max(std::abs(x-u),std::abs(y-v)))));
    for(int i=0;i<=n;++i){
        float t=float(i)/n;
        dot(f,x+t*(u-x),y+t*(v-y),c,power*((!i||i==n)?.68f:1.f));
    }
}
inline void glow(Frame& f,float cx,float cy,float radius,Color color,float power=1){
    const float inv=1/(radius*radius);
    const int x0=std::max(0,int(cx-radius)),x1=std::min(63,int(cx+radius));
    const int y0=std::max(0,int(cy-radius)),y1=std::min(63,int(cy+radius));
    for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
        const float u=x-cx,v=y-cy,k=1-(u*u+v*v)*inv;
        if(k>0)f.add(x,y,scale(color,power*k*k));
    }
}
inline void ring(Frame& f,float cx,float cy,float rx,float ry,Color color,float power=1){
    const int n=std::max(12,int(7*std::max(rx,ry)));
    const float co=std::cos(tau/n),si=std::sin(tau/n);
    float x=1,y=0;
    for(int j=0;j<n;++j){
        dot(f,cx+x*rx,cy+y*ry,color,power);
        const float next=x*co-y*si;
        y=x*si+y*co;x=next;
    }
}
inline void glint(Frame& f,float x,float y,Color c,float power=1){
    glow(f,x,y,3.8f,c,power*.55f);
    dot(f,x,y,{255,250,222},2.1f*power);
    for(int j:{-1,1}){
        dot(f,x+j,y,c,.65f*power);dot(f,x,y+j,c,.85f*power);
        dot(f,x,y+j*2,c,.46f*power);
    }
}
} // namespace cp::fx
