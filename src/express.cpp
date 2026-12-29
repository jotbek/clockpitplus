#include "light.hpp"

namespace cp {
namespace {
using namespace fx;

void sky(Frame& f,float t,float flight){
    for(int y=0;y<45;y++)
        f.rect(0,y,64,1,mix({3,6,27},mix({35,96,177},{79,17,141},flight),y/45.f));
    for(int k=1;k<=62;k++){
        float x=64*phase(random(k)-t*.002f),y=random(k+206)*30;
        float lum=.67f+.44f*std::sin(t*3+k);
        dot(f,x,y,{156,198,255},lum);
        if(flight>0)stroke(f,x,y,x+7*flight,y-1,{121,147,255},flight*lum*.62f);
    }
    const int mx=49+int(3*std::sin(.21f*t)),my=12;
    glow(f,mx,my,17,{255,140,51},.57f);
    f.disc(mx,my,9,{255,179,73});
    f.disc(mx-1,my-1,8,{255,224,145});
    f.disc(mx+4,my+3,2,{255,202,113});
    f.disc(mx+2,my+6,1,{255,202,113});
    f.disc(mx-5,my,1,{255,240,175});
    float age=phase(t/11.f);
    if(age<.16f){
        float x=68-age*490,y=age*123;
        stroke(f,x,y,x+12,y-3,{119,191,255},.71f);
        dot(f,x,y,{245,238,255},1.7f);
    }
}

void scenery(Frame& f,float t,int drop){
    // Snow, forest, the lit windows of a valley settlement, then the bridge.
    for(int x=0;x<64;x++){
        float w=x+3*t;
        float near=.5f+.5f*std::sin(.135f*w);
        int y=drop+int(17+15*std::abs(phase(w/33)-.5f)*2+3*near+1.6f*std::sin(w*.7f));
        int snow=std::max(0,drop+26-y+int(std::sin(w*1.94f)*2));
        f.rect(x,y,1,64,{35,41,108});
        f.rect(x,y,1,snow,{90,145,214});
        if(snow>0)f.set(x,y,{171,210,252});
        int hill=drop+int(33+4*std::cos(.2f*(w+t*4)));
        f.rect(x,hill,1,64,{11,20,56});
        f.rect(x,drop+52,1,15,{17,46,87});
    }
    for(int i=0;i<14;i++){
        float dist=t*8;
        int n=i+int(dist/6),x=i*6-int(std::fmod(dist,6.f));
        int y=drop+29+int(8*random(n+156));
        for(int j=0;j<=13;j++){
            int r=j/4+(j%4==3);
            f.rect(x-r,y+j,2*r+1,1,{3,13,35});
            if(r && j%4==3)f.set(x+r,y+j,{14,64,100});
        }
        int base=drop+49+int(random(n+71)*6);
        f.rect(x-3,base-4,6,5,{6,10,26});
        f.line(x-3,base-4,x,base-6,{43,74,130});
        f.line(x,base-6,x+2,base-4,{43,74,130});
        for(int j:{-2,0,2}){
            if(random(n*9+j+6)<.43f)continue;
            f.set(x+j,base-2,{255,161,53});
            dot(f,x+j,drop+56+2*std::sin(n+t*2+j),{249,109,32},.82f);
        }
    }
    for(int k=1;k<24;k++){
        float x=64*phase(random(k+91)-.13f*t);
        dot(f,x,drop+54+random(k)*10,{21,151,234},.73f+.44f*std::sin(t*4+k));
    }
}

void bridge(Frame& f,float distance,int rail,float flight){
    for(int x=0;x<64;x++){
        int phase=(x+int(distance))%24;
        int edge=std::abs(12-phase);
        int y=rail+3+int(.077f*edge*edge);
        if(flight<1){
            auto pillar=Color(7,5,20);
            for(int j=rail;j<64;j++)
                if(j<y || edge>9)f.set(x,j,mix(pillar,f.get(x,j),flight));
            f.set(x,y-1,mix({89,49,76},f.get(x,y-1),flight));
        }
        f.set(x,rail+1,mix(phase%4==0?Color(199,99,36):Color(61,32,55),{9,14,64},flight));
        f.set(x,rail,mix({144,144,191},{255,236,255},flight));
        if(flight>0){
            for(int j=1;j<=4;j++)
                f.add(x,rail+j,hsv(5*(x+distance)+27*j,.94f,flight*(1.15f-.17f*j)));
        }
    }
    if(flight>0)for(int k=0;k<14;k++){
        float a=fx::phase(random(k+83)+distance*.013f);
        float x=66*(1-a),y=rail+2+random(k+51)*19*a;
        glint(f,x,y,{161,79,255},flight*std::sin(a*tau*.5f));
    }
}

void steam(Frame& f,int chimney,int top,float t,float flight){
    for(int i=10;i>=0;i--){
        float age=(i+phase(t*4.6f))/11;
        int x=int(chimney-49*age+1.3f*std::sin(12*age+t*3));
        int y=int(top-1-12*std::sqrt(age)+2*std::sin(14*age-1.6f*t));
        int r=1+int(4.5f*std::sqrt(age));
        float w=smooth((1-age)*3.2f);
        Color base=mix({104,135,180},{151,87,248},flight);
        for(int u=-r;u<=r;u++)for(int v=-r;v<=r;v++){
            float d=std::sqrt(float(u*u+v*v))/r;
            if(d>1)continue;
            Color c=mix(base,{241,234,255},unit(.36f-.49f*v/r-.29f*age));
            f.set(x+u,y+v,mix(f.get(x+u,y+v),c,(.89f-.24f*d)*w));
        }
    }
}

void engine(Frame& f,int x,int rail,float distance,float t,float flight){
    const Color black(6,5,17),coal(25,27,51),steel(127,153,191);
    const Color paint(223,29,30),gold(255,163,34),ivory(255,240,155);
    int floor=rail-8;
    int y=floor+int(std::sin(12*t)>.76f);
    steam(f,x+30,y-18,t,flight);

    // Coach, cab, firebox and brass boiler bands.
    f.rect(0,y-10,x-2,13,paint);
    f.rect(0,y-12,x-2,3,black);
    f.rect(0,y-2,x-2,1,gold);
    for(int j=x-5;j>=-2;j-=5){
        f.rect(j-2,y-8,4,5,black);
        f.rect(j-2,y-8,3,4,ivory);
    }
    f.rect(x-3,y+1,5,1,steel);
    f.rect(x,y-14,13,16,black);
    f.rect(x+1,y-14,11,14,paint);
    f.rect(x-1,y-16,15,2,black);
    f.rect(x,y-17,13,1,{179,62,43});
    for(int j:{2,7}){
        f.rect(x+j,y-12,4,7,black);
        f.rect(x+j,y-12,3,5,gold);
        f.rect(x+j,y-12,3,3,ivory);
    }
    f.rect(x+3,y-3,7,1,gold);
    f.rect(x+12,y-10,23,11,black);
    f.rect(x+13,y-9,20,7,coal);
    f.rect(x+14,y-9,18,1,steel);
    f.rect(x+12,y-2,23,2,paint);
    for(int j:{14,22,32})f.rect(x+j,y-10,1,8,gold);
    f.disc(x+19,y-12,2,gold);
    f.rect(x+17,y-12,5,2,{169,62,16});
    f.rect(x+28,y-16,5,6,black);
    f.rect(x+27,y-18,7,4,black);
    f.rect(x+27,y-18,7,1,paint);
    f.rect(x+28,y-14,5,1,gold);
    f.rect(x+29,y-13,1,3,steel);
    f.rect(x+34,y-9,2,10,coal);
    f.rect(x+35,y-8,2,3,gold);
    f.rect(x-1,floor,40,2,paint);
    f.rect(x,floor,38,1,gold);
    f.line(x+36,floor+1,x+41,floor+6,paint);
    f.line(x+38,floor+1,x+43,floor+6,paint);
    f.rect(x+36,floor+6,8,1,paint);

    // All three drivers share the same crank angle. The coupling rod
    // stays horizontal while the main rod slides into the cylinder.
    const float angle=distance/4,co=std::cos(angle),si=std::sin(angle);
    const int v=rail-5;
    for(int j:{5,15,25}){
        int u=x+j;
        f.disc(u,v,4,steel);
        f.disc(u,v,3,black);
        for(int k:{-1,1}){
            stroke(f,u,v,u+3*k*co,v+3*k*si,paint);
            stroke(f,u,v,u-3*k*si,v+3*k*co,paint);
        }
        f.set(u,v,ivory);
    }
    for(int u:{x-6,x+33}){
        f.disc(u,rail-3,2,steel);
        f.disc(u,rail-3,1,coal);
    }
    int pin=x+5+int(std::round(2*co)),level=v+int(std::round(2*si));
    f.line(pin,level,pin+20,level,gold);
    f.line(pin+10,level,x+32,v,ivory);
    f.rect(x+30,v-2,6,2,paint);
    for(int j:{0,10,20})f.set(pin+j,level,{255,250,231});
    const int lamp=x+37,beam=y-7;
    for(int u=0;u<64-lamp;u++)
        for(int j=-1-u/3;j<=1+u/3;j++)
            f.add(lamp+u,beam+j,scale(ivory,.84f/(1+.08f*u)));
    glow(f,lamp,beam,5,gold,.82f);
    f.rect(lamp-1,beam-1,2,3,{255,255,247});
    for(int i=0;i<16;i++){
        float a=phase(t*(1.1f+.24f*random(i))+random(i+76));
        dot(f,x+30-35*a,y-19-9*a+random(i+25)*6,flight>.4f?Color(77,244,255):gold,(1-a)*1.8f);
    }
}
} // namespace

void express(Frame& f,const Input& in){
    float t=(in.ms%3600000)*.001f,action=in.boost_ms*.001f;
    float flight=smooth(action*.83f)*smooth((5-action)*.83f);
    int rail=51-int(std::round(10*flight));
    float distance=29*t;
    sky(f,t,flight);
    scenery(f,t,int(std::round(21*flight)));
    bridge(f,distance,rail,flight);
    engine(f,10+int(std::round(5*std::sin(t*.72f))),rail,distance,t,flight);
    neon(f);
}
} // namespace cp
