#include "clock_face.hpp"
#include "caption.hpp"
#include "light.hpp"

namespace cp {
namespace {
using namespace fx;
const Color paper{249,251,255},ice{57,231,255},amber{255,175,53},ruby{255,69,38};
constexpr const char* days[]={"SUN","MON","TUE","WED","THU","FRI","SAT"};
constexpr const char* months[]={"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
const char* day(const std::tm& time){return days[std::clamp(time.tm_wday,0,6)];}
const char* month(const std::tm& time){return months[std::clamp(time.tm_mon,0,11)];}

// Draw an original set of rounded, fixed-width numerals. Rasterize the
// centerlines once, on a 4x grid. All frames share the coverage masks.
template<int W,int H> struct Numerals {
    static constexpr int S=4,B=W*S;
    unsigned char alpha[10][H][W]{};
    struct Point {float x,y;};
    Numerals(){
        for(int n=0;n<10;n++){
            bool ink[H*S][B]{};
            Point pen{};
            auto move=[&](float x,float y){pen={x,y};};
            auto line=[&](float x,float y){
                const float dx=x-pen.x,dy=y-pen.y;
                float norm=1/std::max(.000001f,dx*dx+dy*dy);
                constexpr float radius=1.53f;
                const int start=std::max(0,int((std::min(pen.x,x)-radius)*B/12));
                const int end=std::min(B,int((std::max(pen.x,x)+radius)*B/12)+1);
                const int top=std::max(0,int((std::min(pen.y,y)-radius)*H*S/20));
                const int bottom=std::min(H*S,int((std::max(pen.y,y)+radius)*H*S/20)+1);
                for(int v=top;v<bottom;v++)for(int u=start;u<end;u++){
                    const float px=(u+.5f)*12/B-pen.x,py=(v+.5f)*20/(H*S)-pen.y;
                    float t=unit((px*dx+py*dy)*norm);
                    const float a=px-t*dx,b=py-t*dy;
                    if(a*a+b*b<=radius*radius)ink[v][u]=true;
                }
                move(x,y);
            };
            auto curve=[&](float a,float b,float c,float d,float x,float y){
                Point origin=pen;
                for(int i=1;i<=16;i++){
                    float t=i/16.f,u=1-t;
                    line(u*u*u*origin.x+3*u*u*t*a+3*u*t*t*c+t*t*t*x,
                         u*u*u*origin.y+3*u*u*t*b+3*u*t*t*d+t*t*t*y);
                }
            };
            const auto loop=[&](float a,float b,float width){
                float m=(a+b)*.5f,h=(b-a)*.278f,r=width*.554f;
                move(6,a);
                curve(6+r,a,6+width,m-h,6+width,m);
                curve(6+width,m+h,6+r,b,6,b);
                curve(6-r,b,6-width,m+h,6-width,m);
                curve(6-width,m-h,6-r,a,6,a);
            };
            switch(n){
                case 0:
                    move(1.6f,6.6f);curve(1.6f,-.1f,10.4f,-.1f,10.4f,6.6f);
                    line(10.4f,13.4f);curve(10.4f,20.1f,1.6f,20.1f,1.6f,13.4f);
                    line(1.6f,6.6f);break;
                case 1:
                    move(2.5f,5.2f);line(7.1f,1.6f);line(7.1f,18.4f);break;
                case 2:
                    move(1.8f,5.8f);curve(2.4f,-1,12.7f,.5f,9.9f,8);
                    curve(9.3f,9.8f,3.8f,15.3f,1.6f,18.4f);line(10.4f,18.4f);break;
                case 3:
                    move(1.9f,1.6f);line(10,1.6f);line(5,9.2f);
                    curve(12.1f,7.3f,12.3f,18.4f,6,18.4f);
                    curve(3.9f,18.4f,2.1f,17.4f,1.6f,15.2f);break;
                case 4:
                    move(8.7f,18.4f);line(8.7f,1.6f);line(1.5f,12.7f);
                    line(10.5f,12.7f);break;
                case 5:
                    move(10,1.6f);line(2.5f,1.6f);line(1.9f,9.6f);
                    curve(6.7f,6.4f,10.5f,9.3f,10.4f,13.3f);
                    curve(10.4f,19.5f,3,20,1.6f,15.5f);break;
                case 6:
                    loop(8.5f,18.4f,4.4f);
                    move(1.6f,13.4f);curve(1.5f,9,4.4f,4.8f,7.1f,1.5f);break;
                case 7:
                    move(1.6f,1.6f);line(10.4f,1.6f);line(3.6f,18.4f);break;
                case 8:
                    loop(1.6f,9.6f,3.95f);loop(9.6f,18.4f,4.4f);break;
                case 9:
                    loop(1.6f,11.5f,4.4f);
                    move(10.4f,6.5f);curve(10.7f,10.5f,7,15.7f,4.8f,18.4f);break;
            }
            for(int y=0;y<S*H;y++)for(int x=0;x<B;x++)alpha[n][y/S][x/S]+=ink[y][x];
        }
    }
    void draw(Frame& f,int value,int x,int y,Color a,Color b)const{
        for(int j=0;j<H;j++){
            const Color tint=mix(a,b,float(j)/(H-1));
            for(int i=0;i<W;i++){
                int k=alpha[std::clamp(value,0,9)][j][i];
                if(k)f.set(x+i,y+j,mix(f.get(x+i,y+j),tint,k/float(S*S)));
            }
        }
    }
};

float seconds(const std::tm& time,int millis){
    return std::min(time.tm_sec,59)+.001f*millis;
}

void addEffect(Frame& f,const Frame& effect){
    for(size_t i=0;i<f.data.size();i++)f.data[i]=std::min(255,int(f.data[i])+effect.data[i]);
}

// The landscape uses local civil time for its palette and the position of
// the sun or moon. It is an illustration, independent of GPS and weather.
void aurora(Frame& f,float t,float fade){
    for(int x=0;x<64;x++){
        float wave=std::sin(.18f*x+2.7f*t)+.64f*std::sin(.36f*x-3.1f*t);
        float base=42+wave*2.35f;
        const Color glowColor=hsv(162+58*std::sin(x*.07f+t*1.6f),.88f,1);
        const float stripe=.74f+.22f*std::cos(x*1.8f+t*4);
        for(int y=32;y<52;y++){
            float dy=base-y;
            float power=unit(1.3f-std::abs(dy)*(dy>0?.16f:.5f))*stripe;
            Color veil=mix(glowColor,{154,51,255},unit(dy*.22f));
            f.set(x,y,mix(f.get(x,y),scale(veil,power),.91f*fade));
        }
    }
    for(int i=0;i<5;i++){
        float u=(t-.78f*i)*1.5f;
        if(u<=0||u>=1)continue;
        float x=17+(i*19)%47-19*u,y=32+11*u,p=std::sin(tau*.5f*u);
        for(int j=0;j<13;j++)
            if(y-.48f*j>31)dot(f,x+.86f*j,y-.48f*j,{255,182,94},(1-j/13.f)*p*fade);
        glint(f,x,y,paper,p*fade);
    }
}

void mountains(Frame& f,const std::tm& time,int millis,float action,float fade){
    const float s=seconds(time,millis);
    const float hours=time.tm_hour+(time.tm_min+s/60)/60;
    const float t=60*time.tm_min+s;
    const bool daytime=hours>=6 && hours<18;
    const float cycle=phase((hours-6)/12.f);
    const float elevation=std::sin(cycle*tau*.5f);
    const float noon=smooth(elevation*1.6f);
    const float sunX=12+40*cycle,sunY=49-7*elevation;
    Color sky=mix({151,37,120},daytime?Color(6,89,204):Color(61,23,148),noon);
    Color horizon=mix({255,98,36},daytime?Color(63,215,254):Color(27,136,250),noon);
    const Color light=daytime?Color(255,230,124):Color(186,239,255);
    const Color distant=mix({148,41,98},daytime?Color(14,86,184):Color(78,36,190),noon);
    for(int y=31;y<52;y++){
        float k=unit((y-31)*.05f);
        Color band=scale(mix(sky,horizon,k*k),smooth(k*1.65f));
        f.rect(0,y,64,1,band);
    }
    if(!daytime)for(int i=0;i<19;++i){
        int x=(i*41+5)%64,y=34+int(9*fx::random(i*37));
        f.add(x,y,scale(paper,(.57f+.31f*std::sin(t*1.9f+i*9))*noon));
    }
    glow(f,sunX,sunY,12,light,.65f);
    for(int y=35;y<52;y++)for(int x=0;x<64;x++){
        float dx=x-sunX,dy=y-sunY;
        float k=unit(4.65f-std::sqrt(dx*dx+dy*dy));
        if(!daytime)k*=unit(std::sqrt((dx-2.5f)*(dx-2.5f)+(dy+1.6f)*(dy+1.6f))-3.2f);
        if(k>0)f.set(x,y,mix(f.get(x,y),light,k));
    }
    if(fade>0)aurora(f,action,fade);
    // Silhouettes with a few bright snow facets on the light-facing slopes.
    static constexpr int farY[]={43,46,41,45,47,45,48,46,49,46,47,42,45,40,44,47,42};
    for(int x=0;x<64;x++){
        int i=x/4;
        float ridge=farY[i]+(farY[i+1]-farY[i])*(x%4)*.25f;
        int top=int(std::round(ridge));
        int near=std::min(51,int(48+3.1f*std::sin(.092f*x-1.6f)+1.2f*std::sin(x*.35f+2)));
        for(int y=top;y<52;y++){
            Color c=distant;
            if(y==top && top<=44 && (farY[i+1]-farY[i])*(sunX-x)>0)c=mix(c,light,.64f);
            f.set(x,y,c);
        }
        f.rect(x,near,1,52-near,{9,14,53});
        f.set(x,51,mix({17,29,92},horizon,.32f));
        for(int y=52;y<=58;y++){
            float v=(y-52)/7.f;
            const float dx=x-sunX+2.6f*std::sin(y*11+t*2.7f);
            const float ripple=unit(.5f+.45f*std::sin(t*2.65f+y*5+x*.34f)+.24f*std::sin(x*1.4f-y));
            Color water=mix({7,14,65},horizon,(.12f+.55f*ripple)*(1-v));
            Color reflected=mix(water,light,unit(1.3f-std::abs(dx)/(5+v*7))*(.36f+ripple*.64f));
            if(fade>0)reflected=mix(reflected,f.get(x,39+(58-y)/2),fade*ripple*.88f);
            f.set(x,y,reflected);
        }
    }
}

void horizon(Frame& f,const std::tm& time,int millis,float action,float fade){
    mountains(f,time,millis,action,fade);
    static const Numerals<12,20> type;
    const auto date=caption::pair(time.tm_mday);
    caption::center(f,11,3,day(time),ice);
    caption::center(f,31,3,date,paper);
    caption::center(f,52,3,month(time),amber);
    f.set(22,5,{78,128,171});f.set(41,5,{78,128,171});
    type.draw(f,time.tm_hour/10,4,12,paper,{199,236,255});
    type.draw(f,time.tm_hour%10,18,12,paper,{199,236,255});
    type.draw(f,time.tm_min/10,34,12,{96,255,247},{18,165,255});
    type.draw(f,time.tm_min%10,48,12,{96,255,247},{18,165,255});
    const float s=seconds(time,millis);
    Color colon=mix({97,151,192},paper,.5f+.5f*std::cos(s*tau));
    f.rect(31,17,2,3,colon);f.rect(31,24,2,3,colon);
    for(int x=0;x<60;x++){
        Color c=x<s?mix({84,99,255},ice,x/59.f):Color{21,34,62};
        f.rect(2+x,62-(x%5==0),1,x%5==0?2:1,c);
    }
    glow(f,2+s,61.7f,2.7f,amber,.85f);
    dot(f,2+s,62,paper,1.7f);
}

void hand(Frame& f,float angle,float radius,float tail,float width,Color tint){
    const float dx=std::sin(angle),dy=-std::cos(angle);
    const int extent=int(std::ceil(std::max(tail,radius)+width+1));
    for(int j=32-extent;j<32+extent;j++)for(int i=32-extent;i<32+extent;i++){
        float x=i-31.5f,y=j-31.5f;
        float k=std::clamp(x*dx+y*dy,-tail,radius);
        float a=x-k*dx,b=y-k*dy;
        float alpha=unit(width+.5f-std::sqrt(a*a+b*b));
        if(alpha>0)f.set(i,j,mix(f.get(i,j),tint,alpha));
    }
}

void orbit(Frame& f,const Frame& effect,const std::tm& time,int millis,float action,float fade){
    const float s=seconds(time,millis);
    const float minutes=time.tm_min+s/60;
    const float hours=time.tm_hour%12+minutes/60;
    for(int i=0;i<60;i++){
        float a=tau*i/60,dx=std::sin(a),dy=-std::cos(a);
        float since=phase((s-i)/60);
        Color tint=mix({61,112,166},ice,unit(1-5*since));
        if(i%5==0){
            float len=i%15?2:4;
            const Color accent=i%15?paper:amber;
            stroke(f,31.5f+(29-len)*dx,31.5f+(29-len)*dy,31.5f+29.5f*dx,31.5f+29.5f*dy,accent,2);
            if(i%15==0)stroke(f,31.5f+dx*25+dy,31.5f+dy*25-dx,
                                31.5f+dx*29+dy,31.5f+dy*29-dx,accent,1.3f);
        }else dot(f,31.5f+29*dx,31.5f+29*dy,tint,1.55f);
    }
    for(int i=0;i<42;i++){
        float a=tau*s/60-i*.03f;
        dot(f,31.5f+31*std::sin(a),31.5f-31*std::cos(a),mix(ruby,amber,i/42.f),1.9f*(1-i/42.f));
    }
    addEffect(f,effect);
    if(fade>0)for(int k=0;k<3;k++){
        const float direction=k*tau/3+action*.74f;
        const float a=std::sin(direction),b=std::cos(direction);
        for(int j=0;j<53;j++){
            const float p=action*4.4f+k*tau/3-j*.065f;
            float u=24*std::cos(p),v=9*std::sin(p);
            float x=31.5f+u*b-v*a,y=31.5f+u*a+v*b;
            Color c=hsv(175+k*120+j,.84f,1);
            dot(f,x,y,c,(1-j/53.f)*fade*1.35f);
            if(j==0)glint(f,x,y,c,fade);
        }
    }
    hand(f,hours*tau/12,13,2,2.9f,{3,13,29});
    hand(f,hours*tau/12,13,2,1.86f,ice);
    hand(f,minutes*tau/60,22,3,1.95f,{3,13,29});
    hand(f,minutes*tau/60,22,3,1.15f,paper);
    hand(f,s*tau/60,26.4f,6,.69f,ruby);
    glow(f,31.5f+30*std::sin(s*tau/60),31.5f-30*std::cos(s*tau/60),3.1f,ruby,1.5f);
    ring(f,31.5f,31.5f,2.1f,2.1f,amber,1.7f);
    f.rect(31,31,2,2,paper);
    // Keep the digital readouts legible when the hands cross them.
    const auto window=[&](int y,const std::string& value,Color color){
        const int half=caption::size(value)/2;
        for(int x=31-half;x<=33+half;x++)for(int j=y-1;j<=y+5;j++)
            f.set(x,j,scale(f.get(x,j),.22f));
        caption::center(f,32,y,value,color);
    };
    window(14,std::string(day(time))+" "+caption::pair(time.tm_mday),ice);
    window(43,caption::pair(time.tm_hour)+":"+caption::pair(time.tm_min),paper);
}

void metro(Frame& f,const std::tm& time,int millis){
    static const Numerals<17,26> type;
    for(int i=0;i<2;++i){
        int x=3+20*i;
        type.draw(f,(i?time.tm_hour:time.tm_hour/10)%10,x,4,paper,{221,233,255});
        type.draw(f,(i?time.tm_min:time.tm_min/10)%10,x,34,{209,255,61},{51,254,144});
    }
    caption::center(f,52,5,day(time),ice);
    static const Numerals<7,11> date;
    date.draw(f,time.tm_mday/10,45,14,paper,paper);
    date.draw(f,time.tm_mday%10,53,14,paper,paper);
    caption::center(f,52,29,month(time),ice);
    const float s=seconds(time,millis);
    for(int i=0;i<72;i++){
        float angle=i*tau/72;
        Color c=i/72.f<s/60?mix({241,32,82},amber,i/72.f):Color(62,66,103);
        dot(f,52+9.2f*std::sin(angle),50-9.2f*std::cos(angle),c,1.42f);
    }
    caption::center(f,52,48,caption::pair(time.tm_sec),paper);
    dot(f,52+9.2f*std::sin(s*tau/60),50-9.2f*std::cos(s*tau/60),paper,2.5f);
}
} // namespace

void standalone(Frame& f,const std::tm& time,int millis,const std::string& face,int action){
    const Frame effect=f;
    f.clear();
    const float t=action*.001f,fade=envelope(t);
    if(face=="orbit")orbit(f,effect,time,millis,t,fade);
    else {
        const bool stack=face=="metro";
        if(stack)metro(f,time,millis);
        else horizon(f,time,millis,t,fade);
        if(fade<=0)return;
        // Recolour the coverage mask itself. No extra light spills into
        // counters or the small spaces between the digits.
        for(int x=0;x<(stack?41:64);++x)for(int y=stack?3:12;y<(stack?61:32);++y){
            Color p=f.get(x,y);
            const int lum=std::max({p.r,p.g,p.b});
            if(!lum)continue;
            float wave=x*.018f+y*.012f-t*.73f;
            float crest=unit(1-std::abs(phase(wave)-.5f)*9);
            Color color=hsv(360*phase(wave*.53f+.13f*t),.78f-.73f*crest,1);
            f.set(x,y,mix(p,scale(color,lum/255.f),(stack?.97f:.72f)*fade));
        }
        if(stack)for(int k=0;k<44;k++){
            float u=phase(t*.57f+fx::random(k+337));
            float x=(k%3==0?1:k%3==1?41:62)+std::sin(k+t*4)*1.3f;
            float y=k%2?u*64:(1-u)*64;
            dot(f,x,y,hsv(k*74+t*124,.92f,1),2.1f*fade*u*(1-u)*4);
        }
    }
}
} // namespace cp
