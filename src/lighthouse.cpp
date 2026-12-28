#include "light.hpp"

namespace cp {
namespace {
using namespace fx;
constexpr float seaLevel=39, lightX=17, lightY=16;

struct Strike {
    float x,y,age;
    unsigned seed;
    float energy() const {
        return smooth(age*12)*smooth((1.06f-age)*1.25f);
    }
    void bolt(Frame& f,float u,float v,float end,float wind,unsigned salt,float power,bool main) const {
        for(int i=0;i<11 && v<end;++i){
            float next=u+wind+5*(fx::random(salt+i)-.5f);
            float h=std::min(end,v+2+fx::random(salt+i*9)*3);
            stroke(f,u,v,next,h,{113,187,255},power*1.14f);
            if(main){
                stroke(f,u,v,next,h,{215,224,255},power*.97f);
                glow(f,next,h,4.1f,{70,114,249},power*.47f);
                if(i==2 || i==5)
                    bolt(f,next,h,std::min(h+10,end),i==2?-2.f:2.f,salt+8+i,power*.59f,false);
            }
            u=next;v=h;
        }
    }
    void draw(Frame& f) const {
        float e=energy();
        if(e<=0)return;
        glow(f,x,y,14,{48,117,229},e*.79f);
        bolt(f,x,y,y+(seaLevel-y)*smooth(age*7),-.43f,seed,e,true);
    }
};

void sky(Frame& f,float t,float storm){
    for(int y=0;y<40;++y){
        float p=y/seaLevel;
        Color twilight=mix({14,9,58},{91,62,167},p);
        twilight=mix(twilight,{255,113,61},smooth((p-.61f)*2.6f));
        Color squall=mix({5,8,35},{52,108,159},p*p);
        f.rect(0,y,64,1,mix(twilight,squall,storm));
    }
    for(int i=0;i<45;i++){
        float x=fx::random(i+43)*63,y=fx::random(i+132)*26;
        dot(f,x,y,{255,243,235},(.82f+.46f*std::cos(2*t+i))*(1-storm));
    }
    glow(f,47,13,12,{255,141,44},.39f*(1-storm));
    for(int x=40;x<=54;x++)for(int y=6;y<=20;y++){
        float u=x-47,v=y-13;
        float coverage=unit(6.6f-std::sqrt(u*u+v*v));
        if(coverage<=0)continue;
        Color disc=mix({255,242,171},{255,132,73},unit((v+2)/9));
        f.set(x,y,mix(f.get(x,y),mix(disc,{139,195,222},storm),coverage));
    }
    // Shelves of low cloud move at different speeds, crossing the moon.
    for(int j=0;j<20;j++){
        float u=phase(.014f*t*(1+j%3)+fx::random(j+37)+storm*.12f);
        int x=int(u*101)-21,y=int(fx::random(j+90)*22);
        int w=7+int(14*fx::random(j+46));
        float k=unit((storm+.19f)*1.16f);
        for(int dx=0;dx<w;dx++){
            int height=int((1+storm*3)*std::sin((dx+.5f)*tau/(2*w)));
            if(dx>w/3&&dx<w/2)++height;
            for(int dy=0;dy<=height;dy++){
                Color c=dy==0?mix({228,119,164},{65,97,163},storm):Color(21,27,73);
                f.set(x+dx,y-dy,mix(f.get(x+dx,y-dy),c,k));
            }
        }
    }
    for(int x=0;x<64;x++){
        int h=int(2+1.9f*std::cos(.29f*x)+1.4f*std::cos(.61f*x)+2*fx::random(x));
        if(x>37&&x<57)h/=3;
        f.rect(x,40-h,1,h,{38,35,83});
    }
    for(int i=0;i<3;i++){
        int x=int(77*phase(t*.055f+i*.091f))-7;
        int y=int(24+2.7f*std::sin(t+i));
        int tip=int(std::round(1.42f*std::sin(t*5+i)));
        for(int side:{-1,1})f.line(x,y,x+2*side,y-1+tip,{13,10,48});
    }
}

void beam(Frame& f,float a,float storm){
    const float d=std::cos(a),brightness=std::abs(d);
    if(brightness<.045f)return;
    for(int x=0;x<64;x++){
        float distance=(x-lightX)/d;
        if(distance<0 || distance>76)continue;
        float width=1.05f+.128f*distance,cy=lightY+distance*.097f;
        for(int y=int(cy-width-1);y<=cy+width+1;++y){
            float q=std::abs(y-cy)/width;
            float k=unit(1.25f-q)*unit(1.32f-distance/75)*smooth(brightness*3.1f);
            Color ray=mix({255,222,117},{246,235,174},storm);
            f.add(x,y,scale(ray,k*(.72f+.25f*storm)));
        }
    }
}

void tower(Frame& f,float a,float wind){
    // Cylindrical masonry with bands of paint and narrow illuminated windows.
    for(int y=20;y<=41;y++){
        float r=3.15f+(y-20)*.141f;
        for(int x=11;x<=23;x++){
            float u=(x-lightX)/r;
            if(std::abs(u)>1)continue;
            float key=.35f+.48f*std::sqrt(1-u*u)+.33f*u;
            Color base=(y>=23&&y<28)||(y>=33&&y<38)?Color(252,54,30):Color(240,232,193);
            f.set(x,y,scale(base,key));
        }
    }
    for(int y:{22,29,35})f.rect(16,y,2,2,{41,31,53});
    f.rect(17,29,1,2,{255,201,60});
    f.rect(15,38,3,4,{55,27,42});
    f.rect(11,19,13,2,{17,20,45});
    f.rect(12,19,11,1,{201,81,39});
    f.rect(13,13,9,6,{12,21,46});
    f.rect(14,14,7,4,{255,181,54});
    f.rect(14,14,7,2,{255,250,184});
    for(int x:{14,20})f.rect(x,14,1,5,{118,68,31});
    for(int y=0;y<4;y++)f.rect(16-y,9+y,3+2*y,1,{236,54.+23*y,25});
    f.rect(12,13,11,1,{12,21,46});
    f.rect(17,6,1,3,{17,20,45});
    dot(f,17,5,{255,87,37},1.53f);
    float aim=unit(std::sin(a));
    glow(f,lightX,lightY,5+3*aim,{248,171,56},.53f+.86f*aim);
    glint(f,lightX,lightY,{255,252,205},1+aim);
    // Keeper's cottage on the right of the tower.
    f.rect(23,36,9,6,{198,115,74});
    for(int y=0;y<4;y++)f.rect(26-y,32+y,3+2*y,1,{121,33,50});
    f.rect(25,37,2,2,{255,224,89}); f.rect(29,37,2,2,{255,224,89});
    f.rect(29,31,1,3,{41,27,52});
    for(int j=1;j<=6;j++)
        dot(f,29+j*(.61f+.58f*wind),31-j*.73f,{161,146,181},.71f-j*.07f);
}

void sea(Frame& f,float t,float storm,float aim,float flash){
    for(int y=39;y<64;y++){
        float p=(y-39)/25.f;
        float offset=std::cos(.72f*y+t*3);
        float amplitude=.63f+.24f*std::sin(12*p+3*t);
        for(int x=0;x<64;x++){
            float u=x+(1.35f+4.85f*p)*offset;
            float wave=.55f*std::sin(.34f*x+1.9f*y-t*2.7f)+
                       .45f*std::cos(.59f*x-.85f*y+t*3.1f);
            float light=smooth(.41f+wave*.72f);
            Color c=mix({1,13,51},{16,133,183},light*amplitude+.19f*(1-p));
            f.set(x,y,c);
            float glow=unit(1-std::abs(u-47)/(.8f+7*p+1.6f*light));
            float band=unit(1-std::abs(u-17-aim*5)/(2+8*p));
            f.add(x,y,scale(mix({255,146,59},{178,208,253},storm),glow*light*(1.3f+flash)));
            f.add(x,y,scale({247,171,55},band*light*(.67f+.48f*aim)));
        }
    }
}

void headland(Frame& f){
    for(int x=0;x<37;x++){
        float k=fx::random(x+400);
        int start=40+int(std::abs(x-16)*.16f+2*k);
        int end=50+int(std::cos(.52f*x)*1.12f+4*k)-int(.17f*x);
        for(int y=start;y<=end;y++){
            Color c=y==start?Color(102,68,77):Color(13,15,37);
            if(y==start+1 && k>.42f)c={50,36,65};
            if(y>start+1&&y<end && fx::random(x*64+y)>.88f)c={25,35,68};
            if(y==end)c={43,124,186};
            f.set(x,y,c);
        }
    }
}

void waves(Frame& f,float t,float storm){
    for(int layer=0;layer<3;++layer) {
        float speed=t*(2.27f+.32f*layer)+1.2f*layer;
        for(int x=0;x<64;x++){
            float a=.245f*x+speed;
            float front=std::sin(a)+.46f*std::cos(2*a+.72f);
            float crest=unit(-front*.74f);
            int y=int(51+5.4f*layer+(1.47f+3.45f*storm+.42f*layer)*front+std::sin(x*.48f-t*2));
            for(int j=0;j<=4;j++){
                Color c=mix({9,37,96},{16,180,200},crest*(1-j*.21f));
                if(!j)c=mix({31,127,201},{188,247,252},crest);
                f.set(x,y+j,c);
            }
            if(crest>.72f){
                dot(f,x-1,y-1,{187,248,255},crest);
                float p=phase(t*1.52f+fx::random(x+50));
                dot(f,x-3*p,y-1-11*p*(1-p)*(1+storm),{174,220,251},(1-p)*(.62f+storm));
            }
        }
    }
    // Spray fans out above the rocks when a breaker reaches the cliff.
    for(int i=0;i<42;i++){
        float p=phase(t*.87f+.22f*fx::random(i+37));
        float dx=fx::random(i+55)*19-13;
        float height=(6+14*storm)*(.31f+.69f*fx::random(i+100));
        dot(f,34+dx*p,49-4*p*(1-p)*height,{186,242,255},1.26f*(1-p));
    }
}
} // namespace

void lighthouse(Frame& f,const Input& input){
    const float t=float(input.ms*.001),age=input.boost_ms*.001f;
    const float storm=fx::smooth(age*1.2f)*fx::smooth((5-age)*1.1f);
    const float angle=t*1.46f+.47f;
    Strike first{48,6,age-.84f,843},second{35,3,age-3.05f,1214};
    sky(f,t,storm);
    first.draw(f);second.draw(f);
    beam(f,angle,storm);
    sea(f,t,storm,std::cos(angle),first.energy()+second.energy());
    tower(f,angle,storm);
    headland(f);
    waves(f,t,storm);
    if(storm>0)for(int i=0;i<99;i++){
        float p=fx::phase(1.37f*age+fx::random(i+241));
        float x=82*fx::random(i+511)-19*p,y=69*p-3;
        fx::stroke(f,x,y,x-.86f,y+2.6f,{112,173,248},storm*.71f);
    }
}
} // namespace cp
