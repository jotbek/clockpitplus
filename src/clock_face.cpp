#include "badges.hpp"

namespace cp {
namespace {
constexpr int side=64;
struct Font {
    int w,h,gap,dot;
    int pair() const { return 2*w+gap; }
};

Font dimensions(const std::string& font,int size){
    if(font=="pixel")return {3*size,5*size,std::min(3,size),std::min(3,size)};
    constexpr int widths[]={5,7,10,12},heights[]={7,10,14,18};
    return {widths[size-1],heights[size-1]+(font=="segment"?2:0),size<3?1:2,size<3?1:2};
}

// Each shape uses a fixed advance so a new minute never moves the clock.
bool ink(const std::string& font,const Font& d,int n,int x,int y){
    if(font=="pixel"){
        static constexpr const char *bits[]={"75557","26227","71747","71717","55711",
                                              "74717","74757","71111","75757","75717"};
        return (bits[n][y*5/d.h]-'0') & (4>>(x*3/d.w));
    }
    if(font=="mono"){
        static constexpr unsigned char bits[][7]={
            {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
            {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
            {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
            {14,17,17,15,1,1,14}};
        return bits[n][(2*y+1)*7/(2*d.h)] & (16>>((2*x+1)*5/(2*d.w)));
    }
    static constexpr int masks[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    const int mask=masks[n],t=d.dot,mid=(d.h-t)/2;
    const bool across=x>=t && x<d.w-t;
    if(y<t)return across && (mask&1);
    if(y>=d.h-t)return across && (mask&8);
    if(y>=mid && y<mid+t)return across && (mask&64);
    if(x<t)return mask&(y<mid?32:16);
    return x>=d.w-t && (mask&(y<mid?2:4));
}

struct Face {
    Frame& f;
    const Frame& base;
    const ClockStyle& style;
    const Font d;
    void rect(int x,int y,int w,int h,Color c)const{
        for(int i=x;i<x+w;++i)for(int j=y;j<y+h;++j)
            f.set(i,j,style.opacity==100?c:mix(base.get(i,j),c,style.opacity*.01f));
    }
    void shade(int x,int y,int w,int h)const{
        const float k=1.f-style.opacity*style.backdrop*.0001f;
        for(int i=x;i<x+w;++i)for(int j=y;j<y+h;++j)
            f.set(i,j,scale(f.get(i,j),k));
    }
    void pair(int x,int y,int value,Color c)const{
        for(int i=0;i<2;++i){
            int digit=i?value%10:value/10;
            for(int u=0;u<d.w;++u)for(int v=0;v<d.h;++v)
                if(ink(style.font,d,digit,u,v))rect(x+i*(d.w+d.gap)+u,y+v,1,1,c);
        }
    }
};

bool cornerScene(const std::string& id){
    return id=="tunnel" || id=="pulsar" || id=="spiral" || id=="eclipse" ||
           id=="reef" || id=="skyline" || id=="koi" || id=="planet" ||
           id=="clockwork" || id=="butterfly" || id=="lighthouse" || id=="solar" || id=="aurora" ||
           id=="rush" || id=="dragon" || id=="express" || id=="reactor" || id=="pinball";
}

ClockBounds drawTime(Frame& f,const std::tm& time,const std::string& id,const ClockStyle& style,
                      bool keepBackground,const Details& details,badges::Obstacles& avoid){
    const bool alone=id=="clock",autoPlace=style.layout=="auto";
    const bool split=autoPlace && cornerScene(id);
    const int size=style.size?style.size:(alone && style.layout!="inline"?4:split?2:3);
    const Font d=dimensions(style.font,std::clamp(size,1,4));
    if(alone&&!keepBackground)f.clear();
    const Frame base=f;
    Face face{f,base,style,d};
    const Color hours=alone?Color(45,115,255):Color(105,220,255);
    const Color minutes=alone?Color(49,255,158):Color(255,172,46);
    if(alone){
        for(int j=0;j<60;++j){
            int k=((time.tm_sec+60-j)%60*252/60+31)%252;
            const int x=k<63?k:k<126?63:k<189?189-k:0;
            const int y=k<63?0:k<126?k-63:k<189?63:252-k;
            f.rect(std::min(x,62),std::min(y,62),2,2,
                   hsv(38+3*j,.83f,(1-j/61.f)*style.opacity*.01f));
        }
    }
    if(autoPlace && alone){
        // Keep the original stagger and seconds track in automatic mode.
        const int right=56-d.pair(),pad=(20-d.h)/2;
        int first=details.date.face?std::max(10,7+pad):7+pad;
        int second=details.weather.face?std::min(50-d.h,36+pad):36+pad;
        if(first+d.h>=second)first=second-d.h-1;
        avoid[0]={8,first,d.pair(),d.h};
        avoid[1]={right,second,d.pair(),d.h};
        face.pair(8,first,time.tm_hour,hours);
        face.pair(right,second,time.tm_min,minutes);
        return {8,7+pad,48,29+d.h};
    }
    if(split){
        // Keep captions, the aquarium floor, the road and the flippers visible.
        const bool top=id=="solar" || id=="clockwork" || id=="aurora" || id=="rush" || id=="pinball";
        const int x=62-d.pair(),y=top?2:62-d.h;
        avoid[0]={0,0,d.pair()+4,d.h+4};
        avoid[1]={x-2,y-2,d.pair()+4,d.h+4};
        face.shade(0,0,d.pair()+4,d.h+4);
        face.shade(x-2,y-2,d.pair()+4,d.h+4);
        face.pair(2,2,time.tm_hour,hours);
        face.pair(x,y,time.tm_min,minutes);
        return {0,0,side,y+d.h+2};
    }
    const bool stack=style.layout=="stacked";
    const int dots=std::min(2,d.dot),spacing=std::min(2,d.gap);
    const int separator=dots+2*spacing;
    const int w=stack?d.pair():d.pair()*2+separator,h=stack?d.h*2+3:d.h;
    const int margin=2;
    auto place=[&](int length,int percent){
        return margin+((side-length-2*margin)*std::clamp(percent,0,100)+49)/100;
    };
    const int x=place(w,autoPlace?50:style.x),y=place(h,autoPlace?50:style.y);
    if(!alone)face.shade(x-margin,y-margin,w+4,h+4+(autoPlace && d.h%2));
    face.pair(x,y,time.tm_hour,hours);
    if(stack)face.pair(x,y+d.h+3,time.tm_min,minutes);
    else {
        const int cx=x+d.pair()+spacing;
        face.rect(cx,y+((d.h-dots)*3+5)/10,dots,dots,{49,255,158});
        face.rect(cx,y+((d.h-dots)*7+5)/10,dots,dots,{49,255,158});
        face.pair(x+d.pair()+separator,y,time.tm_min,minutes);
    }
    avoid[0]={x-margin,y-margin,w+4,h+4};
    return avoid[0];
}
} // namespace

ClockBounds drawClock(Frame& f,const std::tm& time,const std::string& id,const ClockStyle& style,
                      bool keepBackground,int millis,int action,const Details& details,
                      const Weather& weather,bool showTime,Layer edit){
    const bool alone=id=="clock";
    if(alone && style.face!="classic"){
        if(!keepBackground)f.clear();
        standalone(f,time,millis,style.face,action,details,weather);
        if(style.opacity<100)
            for(auto& c:f.data)c=std::uint8_t((c*style.opacity+50)/100);
        return {0,0,side,side};
    }
    badges::Obstacles avoid{};
    ClockBounds clock{},detail{};
    if(showTime||alone)
        clock=drawTime(f,time,id,style,keepBackground,details,avoid);
    if(alone||details.date.enabled||details.weather.enabled||edit!=Layer::Time)
        detail=badges::paint(f,time,millis,details,weather,avoid,alone,style,edit);
    return edit==Layer::Time?clock:detail;
}
} // namespace cp
