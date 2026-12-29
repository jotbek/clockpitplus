#include "light.hpp"

namespace cp {
namespace {
using namespace fx;

struct Look {float at,x,y;};

Look gaze(float t){
    // Fast saccades separated by long holds. A second glance near the end
    // overshoots, then settles before the eye turns back to the viewer.
    static constexpr Look path[]={{0,0,0},{1.6f,-8,-2},{2.9f,-5,2},{3.74f,7,2},
        {5.4f,10,-2},{5.97f,8,-2},{7.25f,0,0},{8.37f,0,-3},{9.9f,5,1},
        {11.85f,-9,1},{12.25f,-6,0},{14.5f,0,0}};
    Look p=path[0];
    for(auto next:path){
        if(t<next.at)break;
        float a=smooth((t-next.at)*3.9f);
        p.x+=a*(next.x-p.x);
        p.y+=a*(next.y-p.y);
    }
    return p;
}

float blink(float t){
    float closed=0;
    for(float start:{3.58f,8.19f,8.66f,14.34f}){
        float age=t-start;
        closed+=smooth(age*8.6f)*smooth((.39f-age)*4.1f);
    }
    return closed;
}

Color scaleMail(int x,int y,float fire,float wave){
    // Overlapping rows of pointed scales with a raised, one-LED lip.
    int row=y/7;
    int u=(x+5*(row%2))%10;
    float dx=std::abs(u-4.5f);
    float v=phase((y+.14f*dx*dx)/7.f);
    float ridge=unit(1-std::abs(v-.76f)*8);
    float luster=(1-.17f*dx)*v;
    Color low=mix({14,7,40},{51,3,14},fire);
    Color metal=mix({33,80,132},{188,35,7},fire);
    Color c=mix(low,metal,.1f+luster);
    return mix(c,mix({17,171,221},{255,130,17},fire),ridge*(.69f+.27f*wave));
}

struct Iris {
    float x,y,slit,time,fire;
    Color outer,inner,edge;
    Color pigment(float dx,float dy,float radius)const{
        if(radius>18.6f)return mix({7,8,31},{54,6,9},fire);
        if(radius>17.f)return scale(outer,(18.6f-radius)*.49f);
        const float ang=std::atan2(dy,dx);
        float pupil=slit*std::max(0.f,1-(dy*dy)/241);
        const float distance=std::abs(dx)-pupil+.075f*std::max(0.f,dy*dy-241);
        if(distance<-.22f)return {1,1,7};
        // Broad twisted fibres keep their colour even on the two bitplanes.
        float a=ang+.032f*std::sin(radius*.65f+ang*4+time);
        float strands=.67f+.17f*std::sin(a*25+radius*.12f)+.10f*std::sin(51*a)+
                      .07f*std::sin(81*a+.37f*radius);
        float band=smooth((radius-13)/4.f);
        Color c=mix(inner,outer,.28f+.47f*std::sin(radius*.34f-2)+.55f*band);
        c=scale(c,(.41f+strands)*(.97f-.21f*band));
        c=mix(c,edge,1-smooth(distance*.27f));
        if(radius>16.f)c=mix(c,edge,.57f*(radius-16));
        return c;
    }
};

void embers(Frame& f,float t,float fire){
    for(int k=1;k<=59;k++){
        float p=phase(t*(.37f+.6f*random(k))+random(213+k));
        float x=random(k+41)*69-2+std::sin(9*p+2*k)*2.8f;
        float y=67-75*p;
        float outside=smooth((std::hypot(x-32,y-32)-16)*.12f);
        float light=outside*fire*smooth(p*5)*smooth((1-p)*4);
        stroke(f,x,y,x-.8f,y+2.7f,{255,47,3},light*.84f);
        dot(f,x,y,{255,195,32},light*1.6f);
    }
}
} // namespace

void dragon(Frame& f,const Input& in){
    const float t=(in.ms%16400)*.001f,action=in.boost_ms*.001f;
    const float fire=envelope(action);
    const auto look=gaze(t);
    const float closed=blink(t)*(1-fire);
    const float cy=31.5f+look.y*(1-fire)+.16f*(in.focus.y-31.5f)*fire+.38f*std::sin(4*t);
    const float cx=31.5f+look.x*(1-fire)+.39f*(in.focus.x-31.5f)*fire+.6f*std::sin(2.3f*t);
    const float pupil=5.1f+1.6f*std::sin(1.14f*t)+.85f*std::cos(2.28f*t);
    Iris iris{cx,cy,pupil*(1-fire)+2.4f*fire,t,fire,
              mix({23,103,251},{249,31,3},fire),mix({17,246,157},{255,176,3},fire),
              mix({231,254,89},{255,244,126},fire)};
    Color lid=mix({25,170,196},{255,74,8},fire);
    for(int x=0;x<64;x++){
        const float u=std::abs(x-31.5f)/31.f,shape=unit(1-u*u);
        const float crease=32.4f-2.8f*u;
        const float top=crease-(1-closed)*shape*(19.8f+1.3f*std::sin(1.53f*t)-1.9f*fire);
        const float bottom=crease+(1-closed)*shape*(18.f+.85f*std::cos(1.53f*t));
        float wave=.5f+.5f*std::sin(.23f*x+3.45f*t);
        for(int y=0;y<64;y++){
            float d=std::min(y-top,bottom-y);
            if(d<=0){
                auto c=scaleMail(x,y,fire,wave);
                if(d>-7)c=mix(c,lid,.57f*unit(1-std::abs(d+5)*.8f));
                if(d>-4)c=scale(lid,.12f+unit(1-std::abs(d+2.9f)*.96f)*(.62f+.36f*wave));
                if(d>-1.6f)c={3,1,11};
                f.set(x,y,c);continue;
            }
            float dx=x-iris.x,dy=y-iris.y;
            float radius=std::sqrt(dx*dx+dy*dy);
            Color c=iris.pigment(dx,dy,radius);
            if(radius>18.6f){
                float rim=unit(1-(radius-18.6f)/13);
                c=mix(c,mix({35,91,120},{207,38,10},fire),rim*rim);
            }
            // Reflections move more slowly than the pupil, as if on glass.
            float a=x-(27+.64f*(cx-32)),b=y-(22+.46f*(cy-32));
            float highlight=unit(1.65f-.19f*(a*a+.7f*a*b+1.6f*b*b));
            float small=unit(1.7f-.61f*((a+5)*(a+5)+(b-3)*(b-3)));
            float caustic=unit(1-std::abs(radius-14.4f))*
                          smooth((dy-5)*.2f)*smooth(dx*.21f);
            c=mix(c,{142,230,255},.84f*caustic);
            c=mix(c,{236,255,255},std::max(highlight,small));
            c=scale(c,.29f+.71f*smooth(d*.3f));
            f.set(x,y,c);
        }
    }
    if(fire>0)embers(f,action,fire);
    neon(f);
}
} // namespace cp
