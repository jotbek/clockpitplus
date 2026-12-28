#include "badges.hpp"
#include "caption.hpp"
#include "light.hpp"

namespace cp::badges {
const char* day(const std::tm& time){
    static constexpr const char* names[]={"SUN","MON","TUE","WED","THU","FRI","SAT"};
    return names[std::clamp(time.tm_wday,0,6)];
}
const char* month(const std::tm& time){
    static constexpr const char* names[]={"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
    return names[std::clamp(time.tm_mon,0,11)];
}
std::string date(const std::tm& t,const Details& d){
    const auto dd=caption::pair(t.tm_mday),mm=caption::pair(t.tm_mon+1);
    if(d.format=="mdy")return mm+"/"+dd;
    if(d.format=="dot")return dd+"."+mm;
    return dd+" "+month(t);
}

namespace {
std::string degrees(const Weather& w,const Details& d){
    if(!w.available())return "--";
    return std::to_string(int(std::round(d.units=="F"?w.celsius*1.8+32:w.celsius)));
}
}

int temperatureWidth(const Weather& w,const Details& d){
    return d.units=="icon"?0:caption::size(degrees(w,d))+4;
}
void temperature(Frame& f,int x,int y,const Weather& w,const Details& d,Color tint){
    if(d.units=="icon")return;
    const int end=caption::write(f,x,y,degrees(w,d),tint);
    f.rect(end,y,3,1,tint);f.rect(end,y+2,3,1,tint);
    f.set(end,y+1,tint);f.set(end+2,y+1,tint);
}

// Eleven pixels square. Use opaque edges for the silhouettes so that even
// the small icons survive the panel's spatial colour quantisation.
void icon(Frame& f,int x,int y,const Weather& w,int millis){
    const auto kind=sky(w.code);
    const Color light{229,249,255},shadow{94,177,247},sun{255,182,32};
    if(kind==Sky::Missing){
        for(int i=1;i<10;i++)f.set(x+i,y+9-i,{255,137,68});
        f.line(x+2,y+7,x+8,y+7,shadow);f.line(x+3,y+3,x+7,y+3,shadow);
        f.line(x+1,y+4,x+1,y+6,shadow);f.line(x+9,y+4,x+9,y+6,shadow);
        return;
    }
    const bool clear=kind==Sky::Clear;
    if(clear||kind==Sky::Partly){
        int u=x+(clear?5:3),v=y+(clear?5:3);
        if(w.day){
            int r=clear?3:2;
            for(int i=0;i<8;i++){
                float a=fx::tau*i/8;
                int dx=int(std::round((clear?4.6f:3.f)*std::sin(a)));
                int dy=int(std::round((clear?4.6f:3.f)*std::cos(a)));
                f.set(u+dx,v+dy,sun);
            }
            f.disc(u,v,r,sun);f.disc(u,v-1,r-1,{255,242,110});
        }else{
            int r=clear?4:3;
            for(int i=-r;i<=r;i++)for(int j=-r;j<=r;j++)
                if(i*i+j*j<=r*r+1 && (i-2)*(i-2)+(j+2)*(j+2)>r*r)
                    f.set(u+i,v+j,j<2?light:shadow);
            f.set(x+8,y+2,{255,221,89});
            f.set(x+6,y+4,light);
        }
    }
    if(!clear){
        const bool rain=kind==Sky::Rain||kind==Sky::Drizzle;
        const bool wet=rain||kind==Sky::Storm||kind==Sky::Snow||kind==Sky::Fog;
        const int base=y+(wet?5:kind==Sky::Partly?9:8);
        const Color cloud=kind==Sky::Storm?Color(164,165,245):light;
        f.disc(x+5,base-2,3,cloud);
        f.disc(x+2,base-1,2,cloud);f.disc(x+8,base-1,2,cloud);
        f.rect(x+1,base-1,9,2,cloud);f.rect(x+1,base+1,9,1,shadow);
        if(kind==Sky::Fog){
            f.line(x+1,y+8,x+8,y+8,light);f.line(x+3,y+10,x+10,y+10,shadow);
        }else if(kind==Sky::Storm){
            f.line(x+6,y+5,x+4,y+7,sun);f.rect(x+4,y+7,3,1,sun);
            f.line(x+6,y+8,x+4,y+10,{255,232,69});
        }else if(kind==Sky::Snow){
            for(int i:{1,5,9}){
                f.rect(x+i-1,y+9,3,1,light);
                f.rect(x+i,y+8,1,3,{118,236,255});
            }
        }else if(rain){
            for(int i:{2,5,8}){
                const int v=y+8+((millis/500+i)&1);
                f.set(x+i,v,{74,216,255});
                if(kind==Sky::Rain)f.set(x+i-1,v+1,{62,147,255});
            }
        }
    }
    if(w.stale)f.rect(x+9,y,2,2,{255,113,26});
}
int weatherWidth(const Weather& w,const Details& d){
    return d.units=="icon"?11:13+temperatureWidth(w,d);
}
void conditions(Frame& f,int x,int y,const Weather& w,const Details& d,int millis,Color tint){
    icon(f,x,y,w,millis);
    temperature(f,x+13,y+3,w,d,tint);
}

namespace {
int overlap(ClockBounds a,ClockBounds b){
    if(!b.w||!b.h)return 0;
    int w=std::min(a.x+a.w,b.x+b.w+2)-std::max(a.x,b.x-2);
    int h=std::min(a.y+a.h,b.y+b.h+2)-std::max(a.y,b.y-2);
    return std::max(0,w)*std::max(0,h);
}

ClockBounds place(int width,int height,const Badge& style,bool weather,bool alone,const Obstacles& avoid){
    const int w=std::min(64,width+4),h=height+4;
    auto at=[&](int x,int y){return ClockBounds{((64-w)*x+50)/100,((64-h)*y+50)/100,w,h};};
    if(!alone&&!style.automatic)return at(style.x,style.y);
    // Favour opposite corners on animations. Standalone Classic uses
    // centred date and weather strips just inside the seconds track.
    ClockBounds best{};
    int least=100000;
    const int top=alone?(weather?100:0):(weather?0:100);
    const int edge=weather?100:0;
    for(int y:{top,100-top,50})for(int x:{alone?50:edge,alone?edge:100-edge,alone?100-edge:50}){
        auto b=at(x,y);
        int cost=0;
        for(auto obstacle:avoid)cost+=overlap(b,obstacle);
        if(!cost)return b;
        if(cost<least){best=b;least=cost;}
    }
    return best;
}
}

ClockBounds paint(Frame& f,const std::tm& time,int millis,const Details& d,const Weather& w,
                  Obstacles avoid,bool alone,const ClockStyle& clock,Layer edit){
    Frame badge;
    ClockBounds result{};
    const auto text=date(time,d);
    auto badgeLayer=[&](bool weather){
        const auto& style=weather?d.weather:d.date;
        const auto layer=weather?Layer::Weather:Layer::Date;
        const Color ice{117,235,255},amber{255,185,69},paper{247,251,255};
        int zoom=alone?1:style.size;
        const int width=weather?weatherWidth(w,d):caption::size(text);
        const int height=weather?11:5;
        auto box=place(width*zoom,height*zoom,style,weather,alone,avoid);
        if(alone && clock.layout=="auto"){
            box.x=(64-box.w)/2;
            box.y=weather?49:1;
        }else if(!alone&&style.automatic&&zoom==2){
            // A large label can be wider than the gap between split
            // digits. Only Auto may step down to the compact size.
            for(auto obstacle:avoid)if(overlap(box,obstacle)){
                zoom=1;
                box=place(width,height,style,weather,alone,avoid);
                break;
            }
        }
        if(edit==layer)result=alone?ClockBounds{0,0,64,64}:box;
        if(!(alone?style.face:style.enabled&&style.opacity))return;
        avoid[2]=box;
        badge.clear();
        if(weather)conditions(badge,0,0,w,d,millis,alone?ice:paper);
        else caption::write(badge,0,0,text,alone?amber:paper);
        int left=box.x+(box.w-width*zoom)/2,top=box.y+2;
        float alpha=(alone?clock.opacity:style.opacity)*.01f;
        float shade=1-alpha*(alone?.82f:style.backdrop*.01f);
        for(int x=box.x;x<box.x+box.w;x++)for(int y=box.y;y<box.y+box.h;y++){
            if(alone&&(x<2||x>61||y<2||y>61||y<top-1||y>top+height))continue;
            auto base=f.get(x,y);
            auto ink=x<left||y<top?Color():badge.get((x-left)/zoom,(y-top)/zoom);
            f.set(x,y,(ink.r||ink.g||ink.b)?mix(base,ink,alpha):scale(base,shade));
        }
    };
    // Place a manually positioned readout first so Auto can avoid it.
    const bool first=alone||d.date.automatic||!d.weather.automatic;
    badgeLayer(first);
    badgeLayer(!first);
    return result;
}
} // namespace cp::badges
