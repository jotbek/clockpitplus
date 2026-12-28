#include "light.hpp"

namespace cp {
namespace {
using namespace fx;

struct Gear {
    int teeth;
    float x,y,angle,height;
    Color metal;
    float depth=0,px=0,py=0;
};

// Two meshing tooth patterns must be half a pitch apart at the contact
// point. The driven wheel turns at the inverse ratio in the opposite sense.
Gear mesh(const Gear& drive,int teeth,float bearing,float lift,Color metal){
    const float r=drive.teeth+teeth;
    float a=bearing+tau*.5f-tau/(2*teeth)+(bearing-drive.angle)*drive.teeth/teeth;
    return {teeth,drive.x+r*std::cos(bearing),drive.y+r*std::sin(bearing),a,lift,metal};
}

void drawWheel(Frame& f,const Gear& gear,float twist,float tilt,float zoom,float light){
    const float cx=gear.px,cy=gear.py,flat=std::cos(tilt),thick=2.7f*std::sin(tilt);
    float pitch=gear.teeth,radius=(pitch+2)*zoom;
    float angle=gear.angle+twist;
    float rim=pitch-1.9f;
    const int spokes=gear.teeth>14?6:5;
    for(int layer=int(std::ceil(thick));layer>=0;--layer){
        float top=cy+layer;
        for(int x=std::max(0,int(cx-radius));x<=std::min(63,int(cx+radius));++x){
            for(int y=std::max(0,int(top-radius*flat));y<=std::min(63,int(top+radius*flat));++y){
                const float u=(x-cx)/zoom,v=(y-top)/(zoom*flat),r=std::sqrt(u*u+v*v);
                if(r>pitch+1.85f)continue;
                float phi=std::atan2(v,u),theta=phi-angle;
                float tooth=std::clamp(std::cos(theta*pitch)*1.78f,-1.f,1.f);
                float edge=pitch-.19f+tooth*1.56f-r;
                if(edge<0)continue;
                float inner=rim-2.16f;
                float spoke=r*std::abs(std::sin(.5f*spokes*theta))*2/spokes;
                if(r<inner && r>3.32f && spoke>1.08f)continue;
                float key=(-.62f*u-.74f*v)/std::max(1.f,r);
                if(layer){
                    f.set(x,y,scale(gear.metal,.21f+.13f*key));
                    continue;
                }
                float reflection=std::cos(phi*2+light);
                float metal=.71f+.33f*reflection+.18f*key;
                if(edge<.91f)metal=1.02f+.62f*key;
                else if(std::abs(r-rim)<.52f)metal=.38f;
                else if(std::abs(r-inner)<.69f)metal=.88f-.48f*key;
                else if(r<inner && r>3.3f && spoke>.52f)metal=.54f+.3f*key;
                if(r<2.8f)metal=1.13f-.34f*key;
                Color c=scale(gear.metal,metal);
                if(edge<.88f || std::abs(r-inner)<.68f || r<2.87f)
                    c=mix(c,{255,246,211},unit((metal-.78f)*1.3f));
                if(r<2.09f)c=(u+v>-.7f)?Color(220,20,43):Color(98,9,47);
                if(r<1.17f)c=Color(253,68,76);
                f.set(x,y,c);
            }
        }
    }
    dot(f,cx-.65f,cy-.83f*flat,{255,222,215},1.53f);
    // Tiny rivets in the solid rim help the eye follow each wheel.
    if(gear.teeth>=10){
        for(int i=0;i<spokes;i++){
            float a=angle+i*tau/spokes;
            float x=cx+std::cos(a)*(rim-1)*zoom,y=cy+std::sin(a)*(rim-1)*zoom*flat;
            dot(f,x,y,{255,240,172},.98f);
        }
    }
}

void bezel(Frame& f,float t){
    // Recessed watch case with engraved minute ticks and four turn screws.
    f.clear();
    ring(f,31.5f,31.5f,30.7f,30.7f,{115,109,91},.77f);
    ring(f,31.5f,31.5f,32.4f,32.4f,{79,104,144},.76f);
    for(int j=0;j<60;j++){
        float a=tau*j/60,dx=std::sin(a),dy=std::cos(a);
        float k=j%5?.7f:1.55f;
        dot(f,31.5f+29.7f*dx,31.5f+29.7f*dy,{189,140,51},k);
    }
    for(int x:{4,59})for(int y:{4,59}){
        f.disc(x,y,2,{57,81,118});
        f.line(x-1,y+1,x+1,y-1,{8,14,28});
        f.add(x-1,y-1,{110,144,157});
    }
    // A spring oscillates under the openwork spokes.
    float p=std::cos(4.5f*t);
    for(int i=0;i<264;i++){
        float a=i*.094f+p*.55f,r=2+i*.043f;
        dot(f,31.5f+r*std::cos(a),31.5f+r*std::sin(a),{48,125,179},.81f);
    }
}
} // namespace

void clockwork(Frame& f,const Input& input){
    const float t=float(input.ms*.001),age=input.boost_ms*.001f;
    const float lift=fx::smooth(age/1.49f)*fx::smooth((5-age)/1.49f);
    const float turn=lift*(.36f+1.08f*std::sin((age-1.8f)*1.6f));
    const float tilt=lift*.98f,zoom=1-.21f*lift;
    const float ca=std::cos(turn),sa=std::sin(turn),flat=std::cos(tilt),rise=std::sin(tilt);
    const Color brass(247,157,49),steel(134,187,224),rose(244,109,56);
    Gear center{16,0,0,t*.43f,2.4f,brass};
    Gear wheels[]={center,mesh(center,11,-2.36f,13,steel),mesh(center,9,-1.37f,-9,rose),
                   mesh(center,10,-.36f,10,steel),mesh(center,12,.83f,-13,rose),
                   mesh(center,11,2.44f,-4,steel)};
    bezel(f,t);
    for(auto& wheel:wheels){
        float u=wheel.x*ca-wheel.y*sa,v=wheel.y*ca+wheel.x*sa;
        float z=wheel.height*lift;
        wheel.px=31.5f+u*zoom;
        wheel.py=31.5f+zoom*(v*flat-z*rise);
        wheel.depth=v*rise+z*flat;
        if(lift>.2f){
            fx::stroke(f,wheel.px,31.5f+zoom*v*flat,wheel.px,wheel.py,{238,224,171},lift*.75f);
            fx::glow(f,wheel.px,wheel.py,7,{15,102,255},lift);
        }
    }
    std::sort(std::begin(wheels),std::end(wheels),[](const Gear& a,const Gear& b){return a.depth<b.depth;});
    for(const auto& wheel:wheels)drawWheel(f,wheel,turn,tilt,zoom,t*.33f+.28f*wheel.x);
}
} // namespace cp
