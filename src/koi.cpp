#include "light.hpp"

namespace cp {
namespace {
using namespace fx;

struct Point {
    float x,y;
};
struct Joint {
    Point p;
    float dx,dy;
    Point offset(float length,float width) const {
        return {p.x+dx*length-dy*width,p.y+dy*length+dx*width};
    }
};

void pad(Frame& f,float cx,float cy,float radius,float heading){
    float co=std::cos(heading),si=std::sin(heading);
    for(int x=std::max(0,int(cx-radius));x<=std::min(63,int(cx+radius));++x){
        for(int y=std::max(0,int(cy-radius));y<=std::min(63,int(cy+radius));++y){
            const float dx=x-cx,dy=y-cy,dist=std::sqrt(dx*dx+dy*dy);
            const float u=dx*co+dy*si,v=dy*co-dx*si;
            if(dist>radius||u*.32f>std::abs(v))continue;
            const float vein=std::abs(std::sin(4*std::atan2(v,u)));
            Color c=mix({0,92,55},{60,211,89},.42f+.04f*(u-v));
            if(vein<.24f)c=mix(c,{116,235,91},.42f);
            if(dist>radius-.8f)c=dy<0?Color(174,240,96):Color(13,100,66);
            f.set(x,y,c);
        }
    }
}

void lotus(Frame& f,float x,float y,float a){
    for(int i=0;i<8;i++){
        const float u=a+i*tau/8;
        float dx=std::cos(u),dy=std::sin(u);
        stroke(f,x+dx,y+dy,x+4.4f*dx,y+4.4f*dy,{252,53,138},1.53f);
        dot(f,x+3.86f*dx,y+3.86f*dy,{255,191,174},1.33f);
    }
    glow(f,x,y,2.4f,{255,163,13},1.7f);
}

// The animated spine is integrated from the snout backwards. Each fin
// inherits its joint's position and tangent, even on a feeding turn.
struct Carp {
    Joint body[26];
    int kind;
    float beat;
    static constexpr float width[]={
        1,2.65f,3.54f,4.14f,4.58f,4.87f,5.08f,5.2f,5.2f,5.16f,
        5.08f,4.91f,4.69f,4.47f,4.17f,3.84f,3.54f,3.19f,2.84f,2.51f,
        2.19f,1.98f,1.75f,1.58f,1.44f,1.2f
    };

    Carp(int i,float t,float feed,float age):kind(i),beat(t*6.4f+i*2.35f+feed*age*2){
        float approach=smooth(age/1.26f)*smooth((5-age)/1.44f);
        float a=t*.65f+i*tau*.5f+.14f*std::sin(.81f*t+i);
        float r=16.2f+1.5f*std::cos(t*1.72f+i);
        r+=(3.25f+1.26f*std::cos(11*age+i)-r)*approach;
        Point p{31.5f+r*std::cos(a),31.5f+r*std::sin(a)};
        for(int j=0;j<=25;j++){
            const float q=j/25.f;
            const float wave=(.068f+.54f*q*q)*std::sin(beat-q*5);
            float dir=a-tau*.25f-1.42f*q+wave;
            dir+=approach*(1.52f+.9f*q);
            body[j]={p,std::cos(dir),std::sin(dir)};
            p=body[j].offset(1,0);
        }
    }

    void fins(Frame& f,int side) const {
        const Color silk=kind?Color(255,154,26):Color(249,194,163);
        const float sweep=.34f*std::sin(beat-.4f);
        for(int i=0;i<=11;i++){
            const float p=i/11.f;
            const auto root=body[8].offset(-.3f,3.f*side);
            float w=8.5f+2*sweep-3*p+2*std::sin(tau*.5f*p);
            const auto tip=body[8].offset(1+7*p+3*sweep,w*side);
            stroke(f,root.x,root.y,tip.x,tip.y,silk,i%3?.29f:.56f);
            dot(f,tip.x,tip.y,silk,.68f);
        }
        // Split caudal fin. A delayed lateral wave moves both lobes together.
        const auto& tail=body[24];
        const float swing=2.6f*std::sin(beat-5.64f);
        for(int i=0;i<=14;i++){
            const float p=i/14.f;
            auto tip=tail.offset(5.1f+5.25f*p,side*5.6f*p+swing*(.35f+.65f*p));
            auto root=tail.offset(0,side*.73f);
            auto knee=tail.offset(3.2f,side*(.4f+1.8f*p));
            stroke(f,root.x,root.y,knee.x,knee.y,silk,.27f);
            stroke(f,knee.x,knee.y,tip.x,tip.y,silk,i%4?.21f:.49f);
            dot(f,tip.x,tip.y,{255,228,175},.61f);
        }
    }

    Color scales(int j,float w,float r2) const {
        // Pigment patches and scale glints travel with the fish.
        float band=std::sin(j*.8f+w*.45f)+.67f*std::cos(w*1.23f-j*.41f);
        Color base;
        if(!kind){
            base=Color(255,244,227);
            if((j>2&&j<7&&std::abs(w)<3.05f)||(j>=8&&band>.12f)||j==19)base={255,66,8};
            if(j>11&&band<-1.02f)base={26,27,51};
        }else{
            base=Color(255,151,15);
            if(j<3||(j>5&&band>.67f))base={255,233,146};
            if(j>6&&band<-.61f)base={31,32,55};
        }
        float light=1-.46f*r2;
        if(j>=7&&(j+int(w+6)*3)%4==0)light+=.14f;
        Color shade=scale(base,light);
        if(std::abs(w+.85f)<.6f&&j>4&&j<20)shade=mix(shade,{255,242,196},.46f);
        return shade;
    }

    void draw(Frame& f) const {
        for(int side:{-1,1})fins(f,side);
        // Keep the closest spine sample at each pixel. This avoids holes
        // between successive ribs and gives the inside of a bend one seam.
        struct Sample {float d2=64;int joint=0;};
        Sample hits[64][64];
        for(int j=0;j<=25;j++){
            const auto& p=body[j].p;
            float radius=width[j]+.9f;
            for(int x=std::max(0,int(p.x-radius));x<=std::min(63,int(p.x+radius));++x){
                for(int y=std::max(0,int(p.y-radius));y<=std::min(63,int(p.y+radius));++y){
                    float dx=x-p.x,dy=y-p.y,d2=dx*dx+dy*dy;
                    if(hits[x][y].d2>d2)hits[x][y]={d2,j};
                }
            }
        }
        for(int x=0;x<64;x++)for(int y=0;y<64;y++){
            auto [d2,j]=hits[x][y];
            if(d2>=64)continue;
            const auto& bone=body[j];
            float w=(y-bone.p.y)*bone.dx-(x-bone.p.x)*bone.dy;
            const float edge=width[j]+.42f-std::sqrt(d2);
            if(edge<=0)continue;
            auto c=scales(j,w,d2/(width[j]*width[j]));
            f.set(x,y,mix(f.get(x,y),c,edge));
        }
        for(int side:{-1,1}){
            auto e=body[4].offset(-.3f,3.54f*side);
            f.disc(int(e.x+.5f),int(e.y+.5f),1,{15,20,34});
            dot(f,e.x-.42f,e.y-.42f,{255,246,217},1.26f);
            auto root=body[1].offset(0,side*1.65f);
            auto tip=body[0].offset(-1.08f,side*3.1f);
            stroke(f,root.x,root.y,tip.x,tip.y,{250,169,96},.69f);
        }
    }
};

void ripples(Frame& f,float t){
    for(int i=0;i<5;i++){
        float p=phase(t*.42f+.2f*i);
        float x=6+52*random(i+109),y=4+55*random(i+69);
        ring(f,x,y,1+p*17,1+p*15,{30,164,217},.85f*(1-p));
        if(p<.19f)glint(f,x,y,{104,226,255},1-p*5);
    }
}

void pellets(Frame& f,float age,float fade){
    for(int i=0;i<24;i++){
        float p=(age-i*.145f)/1.24f;
        if(p<0||p>1)continue;
        float a=i*2.39f,dist=(5+14*random(i+7))*(1-p);
        float x=31.5f+dist*std::cos(a),y=31.5f+dist*std::sin(a);
        float k=fade*smooth((1-p)*3);
        if(i%3==0)ring(f,x,y,p*12,p*11,{108,235,255},k*(1-p));
        dot(f,x,y,{255,157,24},2.9f*k);dot(f,x,y-1,{255,235,88},k);
    }
}
} // namespace

void koi(Frame& f,const Input& input){
    const float t=float(input.ms*.001);
    float age=input.boost_ms*.001f,feed=fx::envelope(age);
    f.clear();
    // Two reflected ribbons on a black pond. Fixed dark areas stay off
    // between highlights, even on the two-bit panel.
    for(int y=0;y<64;y++){
        float u=4*std::sin(t+y*.41f)+2*std::sin(1.7f*t-.33f*y);
        for(int offset:{6,50}){
            int x=int(offset+u+4*std::cos(.11f*y-t));
            int span=1+int(7*fx::random(y+offset));
            f.rect(x,y,span,1,{0,39,76});
            if(y%5==1)f.rect(x+1,y,span/2+1,1,{0,101,154});
        }
    }
    ripples(f,t);
    Carp(0,t,feed,age).draw(f);
    Carp(1,t,feed,age).draw(f);
    if(feed>0)pellets(f,age,feed);
    const float drift=.7f*std::sin(t*1.42f);
    pad(f,1,16+drift,5.6f,1.3f);
    pad(f,8+drift,6,8.5f,.64f);
    lotus(f,11+drift,8,t*.18f);
    pad(f,58-drift,58,8,3.5f);
    pad(f,48,62-drift,5.8f,3);
    lotus(f,58-drift,53,-t*.16f);
}
} // namespace cp
