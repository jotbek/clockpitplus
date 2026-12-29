#pragma once
#include "tank.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <string>

namespace cp {
struct Color {
    int r,g,b;
    static int channel(double x){return int(std::clamp(x,0.,255.)+.5);}
    Color(double red=0,double green=0,double blue=0):
        r(channel(red)),g(channel(green)),b(channel(blue)){}
};
inline Color scale(Color a,float s){return Color(a.r*s,a.g*s,a.b*s);}
inline Color mix(Color a,Color b,float t){
    t=std::clamp(t,0.f,1.f);
    return Color(a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t);
}
inline Color hsv(float h,float s,float v) {
    h=std::fmod(h,360.f); if(h<0) h+=360;
    v=255.f*std::clamp(v,0.f,1.f);
    s=std::clamp(s,0.f,1.f);
    auto ch=[&](float n) {
        float k=std::fmod(n+h/60.f,6.f);
        return v*(1-s*std::clamp(std::min(k,4-k),0.f,1.f));
    };
    return Color(ch(5),ch(3),ch(1));
}
struct Frame {
    // Clockpit stores RGB triples one column at a time.
    std::array<std::uint8_t,64*64*3> data{};
    static bool inside(int x,int y){return unsigned(x)<64 && unsigned(y)<64;}
    static int offset(int x,int y){return 3*(x*64+y);}
    void clear(){data.fill(0);}
    void clear(Color c){rect(0,0,64,64,c);}
    void set(int x,int y,Color c) {
        if(!inside(x,y)) return;
        int i=offset(x,y);data[i]=c.r;data[i+1]=c.g;data[i+2]=c.b;
    }
    Color get(int x,int y)const {
        if(!inside(x,y)) return {};
        int i=offset(x,y);return Color(data[i],data[i+1],data[i+2]);
    }
    void add(int x,int y,Color c){
        Color a=get(x,y);set(x,y,Color(a.r+c.r,a.g+c.g,a.b+c.b));
    }
    void rect(int x,int y,int w,int h,Color c){
        for(int i=std::max(x,0);i<std::min(x+w,64);++i)
            for(int j=std::max(y,0);j<std::min(y+h,64);++j) set(i,j,c);
    }
    void line(int x,int y,int u,int v,Color c) {
        int dx=std::abs(u-x),sx=x<u?1:-1,dy=-std::abs(v-y),sy=y<v?1:-1,err=dx+dy;
        for(;;){
            set(x,y,c); if(x==u && y==v) break;
            int twice=2*err;
            if(twice>=dy){err+=dy;x+=sx;} if(twice<=dx){err+=dx;y+=sy;}
        }
    }
    void disc(int x,int y,int r,Color c){
        for(int i=-r;i<=r;++i) for(int j=-r;j<=r;++j)
            if(i*i+j*j<=r*r)set(x+i,y+j,c);
    }
};
struct Input {
    std::string id;
    std::int64_t ms=0;
    std::tm local{};
    bool reset=false;
    int boost_ms=-1;
    int stable_channel=0;
    tank::Event encounter=tank::Event::Shark;
    tank::Meal meal{};
    ScreenPoint focus{};
};
void effects(Frame&,const Input&);
void motion(Frame&,const Input&);
void showcase(Frame&,const Input&);
const char* atlasTour(Frame&,const Input&);
void reef(Frame&,const Input&);
void eclipse(Frame&,const Input&);
void skyline(Frame&,const Input&);
void christmas(Frame&,const Input&);
void koi(Frame&,const Input&);
void planet(Frame&,const Input&);
Color earthTexture(float longitude,float latitude,float clouds);
void solar(Frame&,const Input&);
void rush(Frame&,const Input&);
void dragon(Frame&,const Input&);
void express(Frame&,const Input&);
void reactor(Frame&,const Input&);
void pinball(Frame&,const Input&);
void aquarium(Frame&,const Input&);
void butterfly(Frame&,const Input&);
void lighthouse(Frame&,const Input&);
void reaction(Frame&,const Input&);
}
