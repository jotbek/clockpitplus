#include "light.hpp"

namespace cp {
namespace {
using namespace fx;

// Wing coordinates are measured from the thorax. The venation and the
// eyespots are painted once in these coordinates, then move with the wing.
struct Wing {
    static constexpr int S=3,W=32*S,H=56*S;
    struct Cell {std::uint8_t shade=0,hue=0,kind=0;};
    Cell skin[H][W]{};
    bool lower;
    explicit Wing(bool hind):lower(hind){
        const float origin=hind?1.8f:-4.f;
        for(int i=0;i<H;i++)for(int j=0;j<W;j++){
            float u=(j+.5f)/S,v=(i+.5f)/S-28;
            float dx=u-1.1f,dy=v-origin;
            float a=std::atan2(dy,dx);
            float k=hind?(a+.206f)/1.63f:(a+1.23f)/1.55f;
            if(k<0 || k>1 || u<1.f)continue;
            float r=std::sqrt(dx*dx+dy*dy);
            float span;
            if(hind){
                span=19.5f+3.1f*std::cos(k*3.1f)-2.5f*std::pow(2*k-1,4.f);
                span+=1.05f*std::sin(35*k)+3.6f*unit(1-std::abs(k-.735f)*39);
            }else{
                float s=(k-.386f)/(k<.386f?.386f:.614f);
                span=32.4f-7.5f*std::abs(s)-10*s*s;
                span-=5*smooth((k-.84f)/.16f);
                span+=.52f*std::sin(39*k);
            }
            if(r>span)continue;
            float q=r/span;
            const float veins=(hind?6:8)*k+.19f*std::sin(3.9f*q+2*k);
            float line=std::abs(phase(veins)-.5f);
            float seam=std::abs(q-.45f-.09f*std::cos(5*k));
            float glow=unit(.34f+.85f*std::sin(3.24f*q)-.6f*line);
            float shade=glow;
            float hue=52+61*(1-k)+54*(q-.5f)*(q-.5f);
            int kind=1;
            if((line>.39f && q>.28f) || seam<.021f || k<.036f || k>.964f){
                shade*=.13f;
            }
            if(q>.76f+.042f*std::cos(veins*tau)){
                hue=112;shade=.17f;
                if(q>.953f){hue=39;shade=.73f;}
                if(line<.24f&&std::abs(q-.872f)<.043f){shade=1;kind=2;}
            }
            if(hind){
                float xx=(u-12.4f)/3.65f,yy=(v-11.45f)/3.45f;
                float eye=xx*xx+yy*yy;
                if(eye<1.46f){kind=1;hue=106;shade=.12f;}
                if(eye<1.f){kind=3;shade=1;}
                if(eye<.49f){kind=1;hue=93;shade=.15f;}
                if((xx+.18f)*(xx+.18f)+(yy+.21f)*(yy+.21f)<.077f){kind=2;shade=1;}
            }
            if(r<3.6f)shade*=r/3.6f;
            skin[i][j]={std::uint8_t(unit(shade)*255),std::uint8_t(hue),std::uint8_t(kind)};
        }
    }

    void draw(Frame& f,float cx,float cy,float zoom,float roll,float pitch,
              float yaw,float lift,int side,float shift) const {
        float ca=std::cos(roll),sa=std::sin(roll);
        // Hinge each wing on its longitudinal joint. Invert the pinhole
        // projection for each LED, including the raised leading edge.
        const float ax=side*std::cos(lift+side*yaw);
        const float z=std::sin(lift+side*yaw);
        const float ay=-z*std::sin(pitch),az=z*std::cos(pitch);
        const float by=std::cos(pitch),bz=std::sin(pitch);
        const float gloss=std::cos(lift*2.7f+side*.4f);
        Color tint[128];
        for(int i=0;i<128;i++)tint[i]=hsv(125+i+shift+24*gloss,.92f,1);
        for(int x=0;x<64;x++)for(int y=0;y<64;y++){
            float dx=ca*(x-cx)+sa*(y-cy),dy=ca*(y-cy)-sa*(x-cx);
            if(side*dx<=0)continue;
            float a=zoom*(ax+dx*az/116),b=zoom*dx*bz/116;
            float c=zoom*(ay+dy*az/116),d=zoom*(by+dy*bz/116);
            float det=a*d-b*c;
            if(std::abs(det)<.01f)continue;
            float u=(d*dx-b*dy)/det,v=(a*dy-c*dx)/det;
            if(u<0 || u>=32 || v< -28 || v>=28)continue;
            const auto& cell=skin[std::min(H-1,int((v+28)*S))][int(u*S)];
            if(!cell.kind)continue;
            Color color=cell.kind==2?Color(238,252,255):
                        cell.kind==3?Color(255,154,26):tint[cell.hue];
            float light=cell.shade/255.f;
            if(cell.kind==1 && light>.57f){
                float stripe=unit(1-std::abs(u-9-6*gloss)*.22f);
                color=mix(color,{173,252,255},.51f*stripe);
            }
            f.set(x,y,scale(color,light));
        }
    }
};

void swarm(Frame& f,float age,float cx,float cy,bool front){
    if(age<=0||age>=5)return;
    for(int i=0;i<13;i++){
        float p=(age-i*.107f)/3.62f;
        if(p<=0 || p>=1)continue;
        float a=tau*(p*1.1f+i*.322f);
        if((std::sin(a)>0)!=front)continue;
        float r=23+67*(p-.5f)*(p-.5f)+4*std::cos(i*2.7f);
        float x=cx+std::cos(a)*r,y=cy+std::sin(a)*r;
        float span=1.6f+2.35f*std::abs(std::sin(12*age+i));
        float dx=std::cos(a+.12f),dy=std::sin(a+.12f);
        float k=smooth(p*8)*smooth((1-p)*8);
        Color c=hsv(i*73+28*age,.87f,1);
        for(int side:{-1,1}){
            for(int j=-1;j<3;j++){
                float u=span*side*(j<0?.65f:1);
                stroke(f,x,y,x+dx*u-dy*j,y+dy*u+dx*j,c,.83f*k);
            }
            dot(f,x+dx*span*side-2*dy,y+dy*span*side+2*dx,{255,226,164},k);
        }
        dot(f,x,y,{255,204,120},k);
    }
}

void thorax(Frame& f,float x,float y,float a,float zoom){
    float ca=std::cos(a)*zoom,sa=std::sin(a)*zoom;
    for(int side:{-1,1}){
        for(int i=0;i<23;i++){
            float q=i/22.f,u=side*(1+7*std::sin(q*1.43f)),v=-6-11*q;
            float dx=x+ca*u-sa*v,dy=y+sa*u+ca*v;
            dot(f,dx,dy,{250,182,89},i==22?2.45f:1.04f);
        }
    }
    for(int i=-7;i<13;i++){
        float u=x-sa*i,v=y+ca*i;
        float w=zoom*(i<-5?1.54f:i<2?1.96f:1.16f-.05f*(i-2));
        for(int j=-2;j<=2;j++){
            float k=.5f*j*w;
            int dx=int(std::round(u+k*ca)),dy=int(std::round(v+k*sa));
            f.set(dx,dy,{22,17,40});
        }
        dot(f,u,v,i%3?Color(156,106,66):Color(255,221,122),1.1f);
    }
    dot(f,x+sa*7,y-ca*7,{255,239,173},1.6f);
}
} // namespace

void butterfly(Frame& f,const Input& input){
    const float t=float(input.ms*.001),age=input.boost_ms*.001f;
    const float magic=fx::smooth(age*1.29f)*fx::smooth((5-age)*1.25f);
    float cx=31.5f+2.4f*std::sin(t*1.25f),cy=32.4f+2.7f*std::sin(1.7f*t);
    float roll=.14f*std::sin(1.16f*t)+.18f*magic*std::cos(t*3);
    float zoom=.94f-.27f*magic;
    float pitch=.12f+.21f*std::cos(2.23f*t),yaw=.105f*std::sin(t*.93f);
    float beat=6.9f*t+1.6f*std::sin(2.5f*t);
    float shift=magic*(153+48*std::sin(age*2.83f));
    f.clear();
    for(int i=0;i<43;i++){
        float phase=fx::phase(fx::random(i+76)+t*(.026f+.041f*fx::random(i+182)));
        float x=63*fx::random(i+287)+2.32f*std::cos(t*.87f+i);
        float y=63-63*phase;
        fx::dot(f,x,y,{244,147,55},1.37f*std::sin(fx::tau*.5f*phase));
    }
    swarm(f,age,cx,cy,false);
    static const Wing fore(false),hind(true);
    for(int side:{-1,1}){
        float lift=.09f+.94f*(.5f+.5f*std::sin(beat));
        float lag=.07f+.78f*(.5f+.5f*std::sin(beat-.61f));
        hind.draw(f,cx,cy,zoom,roll,pitch,yaw,lag,side,shift+24);
        fore.draw(f,cx,cy,zoom,roll,pitch,yaw,lift,side,shift);
    }
    thorax(f,cx,cy,roll,zoom);
    swarm(f,age,cx,cy,true);
}
} // namespace cp
