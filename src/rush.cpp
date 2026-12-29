#include "light.hpp"

namespace cp {
namespace {
using namespace fx;

struct Road {
    float bend, drift;
    int horizon;
    // At depth zero the road meets the horizon. Keep the tangent under the
    // player's rear axle steady while the vanishing point swings into a bend.
    float center(float depth)const{
        float d=depth-.68f;
        return 31.5f+34*bend*d*d+drift*d;
    }
    float width(float depth)const{return 1+40*depth;}
    float row(float depth)const{return horizon+(64-horizon)*depth;}
};

void sunset(Frame& f,const Road& road,float time,float nitro){
    const int h=road.horizon;
    const float cx=32+std::sin(.35f*time)*6,cy=h-10;
    const Color rose=mix({255,39,111},{150,19,255},nitro);
    for(int y=0;y<h;y++){
        float height=float(y)/h;
        f.rect(0,y,64,1,mix({17,3,50},rose,height*height));
    }
    for(int i=1;i<=38;i++){
        dot(f,phase(random(i)+.004f*time)*64,random(i+98)*15,
            {136,176,255},.68f+.38f*std::sin(2*time+i*5));
    }
    glow(f,cx,cy,20,{255,38,53},.47f);
    for(int y=0;y<h;y++){
        float dy=y-cy;
        if(std::abs(dy)>12 || dy==0 || dy==3 || dy==6 || dy==8)continue;
        float half=std::sqrt(144-dy*dy);
        auto c=mix({255,245,104},{255,38,42},(dy+11)/20);
        for(int x=int(std::ceil(cx-half));x<=cx+half;x++)f.set(x,y,c);
    }

    // Two ridgelines scroll at different rates. The near city is visible
    // through gaps in the foothills.
    for(int x=0;x<64;x++){
        float d=x-3*road.bend+.65f*time;
        float edge=std::abs(x-cx)*.21f;
        int peak=h-int(4+edge+2*std::sin(d*.3f)+1.4f*std::sin(d*.63f));
        f.rect(x,peak,1,h-peak,{90,22,131});
        f.set(x,peak,{211,59,147});
        int hill=h-int(1+edge+2*std::sin((d+time)*.39f));
        f.rect(x,hill,1,h-hill,{40,9,83});
    }
    for(int i=-1;i<23;i++){
        int x=3*i-int(std::round(3*phase(time*.31f)));
        int seed=i+1+int(time*.31f);
        int height=2+int(random(seed+13)*7*(.55f+std::abs(x-32)/50.f));
        f.rect(x,h-height,3,height,{13,4,36});
        if(height>5)f.set(x+1,h-height-1,{255,24,106});
        for(int j=2;j<height;j+=2)if(random(seed*71+j)>.35f)
            f.set(x+int(random(seed+j)*2),h-j,{60,151,255});
    }
}

void palm(Frame& f,int x,int y,int height,int side){
    const Color ink(11,2,27),rim(189,25,137);
    const int u=x-side*(height/9),v=y-height;
    f.line(x+side,y,u+side,v,rim);
    if(height>=14)f.line(x-side,y,u-side,v,ink);
    f.line(x,y,u,v,ink);
    for(int i=-3;i<=3;i++){
        float a=i*.69f+.24f*side;
        float length=height*(.35f+.05f*(i&1));
        for(int j=0;j<=int(length);j++){
            float s=j/length;
            int k=u+int(std::round(std::sin(a)*j));
            int h=v+int(std::round((.77f*s-std::cos(a))*j));
            f.rect(k,h,1,1+(s<.8f&&height>13),ink);
        }
    }
}

void shoulder(Frame& f,const Road& road,float distance,float nitro){
    // Project individual roadside objects with the same reciprocal-depth
    // transform as the kerbs. Cull near objects before rasterizing.
    for(int i=8;i>=0;i--){
        float depth=1/(1+.85f*(i+1-phase(distance*.5f)));
        int y=int(road.row(depth)),center=int(road.center(depth));
        int index=int(distance*.5f)-i;
        for(int side:{-1,1}){
            int x=center+side*int(48*depth+2);
            if(x< -16 || x>79)continue;
            if((index+side+1)%3==0)
                palm(f,x,y,std::max(3,int(depth*54)),side);
            else{
                int top=y-int(depth*34),tip=x-side*int(6*depth);
                Color c=side<0?Color(255,24,143):Color(30,209,255);
                f.line(x,y,x,top,{11,4,24});
                f.line(x,top,tip,top-2,c);
                glow(f,tip,top-2,2+depth*4,c,.76f+nitro*.5f);
                f.set(tip,top-2,{255,237,226});
            }
        }
    }
}

void rival(Frame& f,int x,int y,int w,Color paint){
    int h=std::max(1,w/2);
    f.rect(x-w,y-h,w*2+1,h+1,{6,2,19});
    f.rect(x-w/2,y-w,w+1,h+1,paint);
    f.rect(x-w/2+1,y-w+1,w-1,h-1,{28,9,70});
    f.rect(x-w,y-h,2*w+1,std::max(1,h/2),paint);
    if(w>=5){
        f.rect(x-w+1,y-1,2*w-1,1,scale(paint,.49f));
        f.rect(x-1,y-2,3,1,{254,176,112});
        f.rect(x-w/2+1,y-w+1,w-1,1,scale(paint,.54f));
    }
    for(int side:{-1,1}){
        int u=x+side*(w-1);
        f.rect(u-1,y-h+1,2+int(w>=6),1,{255,44,25});
        f.set(u,y-h+1,{255,205,72});
        f.rect(u-1,y,2,1,{4,0,8});
    }
}

void coupe(Frame& f,int x,int y,int steer,float fire,float time){
    // An asymmetric shift of the greenhouse shows the direction of steering.
    const Color dark(10,4,27),violet(75,29,152),aqua(19,226,255);
    glow(f,x,y-1,14,{0,148,243},.68f);
    f.rect(x-9,y-6,19,7,dark);
    f.rect(x-10,y-5,21,5,dark);
    f.rect(x-7,y-9,15,4,dark);
    f.rect(x-6+steer,y-10,13,1,aqua);
    for(int i=0;i<4;i++){
        int width=6+i/2;
        int mid=x+steer*(i<2);
        f.rect(mid-width,y-9+i,width*2+1,1,mix({40,5,75},{129,23,136},.26f*i));
        for(int side:{-1,1})f.set(mid+side*width,y-9+i,aqua);
    }
    f.rect(x-4+steer,y-9,6,1,{255,115,130});
    f.rect(x-10,y-7,21,1,{13,7,48});
    f.rect(x-9,y-6,19,1,{54,158,236});
    f.rect(x-9,y-1,19,1,violet);
    f.rect(x-1,y-2,3,1,{255,184,99});
    for(int side:{-1,1}){
        int u=x+8*side;
        f.rect(u-1,y,3,2,{5,3,21});
        f.rect(u-1,y-3,3,1,violet);
        f.rect(x+(side>0?3:-8),y-5,6,2,{255,10,53});
        f.rect(x+(side>0?4:-8),y-5,5,1,{255,150,93});
        f.rect(x+side*10,y-6,1,4,aqua);
        f.rect(x+side*9,y-3,1,2,aqua);
        f.rect(x+side*9,y-8,2,1,{19,197,253});
        f.rect(x+side*5-1,y-1,3,1,{25,6,40});
        f.set(x+side*5,y-1,{214,193,245});
        glow(f,u,y-4,5,{255,4,38},.62f);
        for(int i=2;i<10;i++)
            dot(f,u+side*(i*.38f),y+i,{255,11,107},.68f-.064f*i);
        if(fire>0){
            float len=(7+2*std::sin(time*28+side))*fire;
            float jet=x+side*5;
            glow(f,jet,y+1,7,{0,164,255},fire);
            for(int j=-1;j<=1;j++)
                stroke(f,jet+j,y,jet+side*1.6f,y+len*(1-.38f*std::abs(j)),{23,183,255},fire);
            stroke(f,jet,y,jet+side,y+.65f*len,{255,248,255},fire);
        }
    }
}
} // namespace

void rush(Frame& f,const Input& in){
    const float t=(in.ms%3600000)*.001f,action=in.boost_ms*.001f;
    const float nitro=envelope(action);
    // Finish exactly two extra overtakes and six extra pairs of lamp posts.
    const float fast=smooth(action*.2f);
    const float race=t*.27f+fast*2+.76f;
    const int car=int(race),side=(car&1)?-1:1;
    const float steer=side*(2*smooth(phase(race)*1.48f)-1);
    const float distance=t*2.35f+fast*12;
    const Road road{.72f*std::sin(.91f*t)+.22f*std::sin(1.7f*t),3*steer,
                    27+int(std::round(1.35f*std::sin(.75f*t)))};
    sunset(f,road,t,nitro);
    for(int y=road.horizon;y<64;y++){
        float q=float(y-road.horizon)/(64-road.horizon);
        float z=1/std::max(q,.015f);
        float w=road.width(q),mid=road.center(q);
        float stripe=phase(z*.58f+distance);
        float grid=phase(z*.58f+distance*.5f);
        const auto lane=mix({70,17,93},{20,7,50},std::min(q*2,1.f));
        for(int x=0;x<64;x++){
            float d=std::abs(x-mid);
            Color c=lane;
            if(d>w+3*q){
                c=grid<.065f||phase((d-w)/(q*14+1))<.08f?Color(154,22,228):Color(24,7,64);
            }else if(d>w){
                c=stripe>.5f?Color(242,48,143):Color(94,8,105);
            }else if(d>w-.7f-q)c={43,201,255};
            else if(d<.45f+.88f*q && stripe>.47f)c={255,192,115};
            else if(d>w-4*q-1)c=mix(lane,{18,91,170},.72f);
            f.set(x,y,c);
        }
    }
    shoulder(f,road,distance,nitro);
    if(nitro>0){
        for(int k=0;k<32;k++){
            float p=phase(action*2.2f+random(k+12));
            float u=(k&1?1:-1)*(14+17*random(k+123));
            float v=45*random(k+632)-16;
            stroke(f,32+u*p,25+v*p,32+u*(p+.24f),25+v*(p+.24f),
                   k&2?Color(44,211,255):Color(255,82,199),nitro*p);
        }
    }
    constexpr float hero=.68f;
    const int x=int(std::round(31.5f+steer*12)),y=int(road.row(hero));
    for(int i=2;i>=-1;i--){
        // Continue a passing car off the bottom edge before retiring it.
        if(i<0 && phase(race)>.12f)break;
        float q=1/(1+3.45f*(1-phase(race)+i));
        int lane=i&1?side:-side;
        int u=int(std::round(road.center(q)+lane*road.width(q)*.52f));
        rival(f,u,int(road.row(q)),std::max(1,int(q*13)),
              (car+i)&1?Color(255,94,15):Color(205,80,252));
    }
    coupe(f,x,y,int(std::round(road.bend*1.7f-steer)),nitro,t);
    neon(f);
}
} // namespace cp
