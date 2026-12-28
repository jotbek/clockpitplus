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
              float yaw,float lift,int side,float shift,float light) const {
        const float ca=std::cos(roll),sa=std::sin(roll);
        // Hinge each wing on its longitudinal joint. When the butterfly
        // perches we can see the underside of the nearer folded wing.
        const float ax=side*std::cos(lift+side*yaw);
        const float z=std::sin(lift+side*yaw);
        const float ay=-z*std::sin(pitch),az=z*std::cos(pitch);
        const float by=std::cos(pitch),bz=std::sin(pitch);
        if(std::abs(ax)<.006f)return;

        // Only sample LEDs inside the projected bounds of this wing.
        float x0=cx,x1=cx,y0=cy,y1=cy;
        for(float u:{0.f,32.f})for(float v:{lower?-6.f:-28.f,lower?28.f:8.f}){
            float k=zoom/(1-zoom*(az*u+bz*v)/116);
            float x=cx+k*(ca*ax*u-sa*(ay*u+by*v));
            float y=cy+k*(sa*ax*u+ca*(ay*u+by*v));
            x0=std::min(x0,x);x1=std::max(x1,x);
            y0=std::min(y0,y);y1=std::max(y1,y);
        }
        const float gloss=std::cos(lift*2.7f+side*.4f);
        Color tint[128];
        for(int i=0;i<128;i++)tint[i]=hsv(125+i+shift+24*gloss,.92f,1);
        // Widen a rotated four-tap filter as the wings recede so that
        // veins and eyespots smaller than an LED do not wink in and out.
        const float far=smooth((.94f-zoom)*2);
        const float radius=.14f+.22f*far;
        const float du=radius*(ca+sa/3),dv=radius*(ca/3-sa);
        const float ox[]={du,-du,-dv,dv},oy[]={dv,-dv,du,-du};
        const float gain=light*(1+.14f*far)/255;
        const int right=std::min(63,int(x1+1)),bottom=std::min(63,int(y1+1));
        for(int x=std::max(0,int(x0));x<=right;x++)for(int y=std::max(0,int(y0));y<=bottom;y++){
            float dx=ca*(x-cx)+sa*(y-cy),dy=ca*(y-cy)-sa*(x-cx);
            if((ax>0?dx:-dx)<-.5f)continue;
            int samples=0,r=0,g=0,b=0;
            for(int j=0;j<4;j++){
                // Invert the pinhole projection. The determinant reduces
                // to a linear function of the screen coordinates.
                float X=dx+ox[j],Y=dy+oy[j];
                if(ax*X<0)continue;
                float det=zoom*(ax*by+(z*X+ax*bz*Y)/116);
                if(std::abs(det)<.0001f)continue;
                float u=by*X/det,v=(ax*Y-ay*X)/det;
                if(u<0 || u>=32 || v< -28 || v>=28)continue;
                const auto& cell=skin[std::min(H-1,int((v+28)*S))][int(u*S)];
                if(!cell.kind)continue;
                Color color=cell.kind==2?Color(238,252,255):
                            cell.kind==3?Color(255,154,26):tint[cell.hue];
                if(cell.kind==1 && cell.shade>145){
                    float stripe=unit(1-std::abs(u-9-6*gloss)*.22f);
                    color=mix(color,{173,252,255},.51f*stripe);
                }
                r+=color.r*cell.shade;g+=color.g*cell.shade;b+=color.b*cell.shade;
                ++samples;
            }
            if(!samples)continue;
            Color under=samples<4?f.get(x,y):Color();
            f.set(x,y,{(gain*r+under.r*(4-samples))*.25f,
                       (gain*g+under.g*(4-samples))*.25f,
                       (gain*b+under.b*(4-samples))*.25f});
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

// The heading is unwrapped in degrees. The two loops turn through north
// without ever reversing direction at the angle wrap.
struct Pose {float x,y,size,heading;};
struct Key {float at;Pose pose;};
constexpr int lap=24600;
constexpr float landing=16.1f,departure=20.f;
Pose route(float s){
    static constexpr Key keys[]={
        { 0,    {31.5f,33.7f,.94f,   0}},
        { 1.85f,{31.5f,33.7f,.94f,   0}},
        { 2.64f,{30,   34,   .85f,  -5}},
        { 3.60f,{38,   26,   .56f,  48}},
        { 4.51f,{48,   22,   .36f,  44}},
        { 5.26f,{48,   20,   .30f, -67}},
        { 6.43f,{30,   24,   .34f,-111}},
        { 7.61f,{13,   35,   .30f,-145}},
        { 8.53f,{16,   47,   .35f,-238}},
        { 9.56f,{31,   42,   .43f,-321}},
        {10.50f,{33,   27,   .38f,-388}},
        {11.43f,{21,   22,   .33f,-463}},
        {12.14f,{16,   31,   .34f,-559}},
        {12.92f,{24,   34,   .40f,-655}},
        {13.89f,{29,   27,   .51f,-659}},
        {14.86f,{26,   29,   .65f,-620}},
        {landing,  {28.5f,36, .86f,-625}},
        {departure,{28.5f,36, .86f,-625}},
        {20.86f,{30,   26,   .59f,-706}},
        {21.83f,{42,   27,   .48f,-654}},
        {22.71f,{41,   33,   .57f,-723}},
        {23.81f,{31.5f,33.7f,.94f,-720}},
        {lap*.001f,{31.5f,33.7f,.94f,-720}}
    };
    int i=0;
    while(keys[i+1].at<s)++i;
    const auto &a=keys[std::max(0,i-1)],&b=keys[i],&c=keys[i+1],
               &d=keys[std::min(i+2,int(std::size(keys))-1)];
    float span=c.at-b.at,t=(s-b.at)/span;
    auto coord=[&](float Pose::*field){
        const float u=a.pose.*field,v=b.pose.*field,w=c.pose.*field,z=d.pose.*field;
        // Stop at a hold, otherwise share velocity across adjacent curves.
        float m=u==v||v==w?0:(w-u)*span/(c.at-a.at);
        float n=v==w||w==z?0:(z-v)*span/(d.at-b.at);
        return v+(w-v)*smooth(t)+t*(1-t)*((1-t)*m-t*n);
    };
    return {coord(&Pose::x),coord(&Pose::y),coord(&Pose::size),coord(&Pose::heading)};
}

struct Camera {
    // At the approach the camera trails the butterfly by a fraction of a
    // second. The flower is fixed in the meadow and enters from off screen.
    float pan,lens,rise,lead;
    explicit Camera(float s){
        auto travel=[](float t){return 134*smooth((t-11.62f)/4.04f);};
        pan=travel(s-.39f);
        lens=.52f+.48f*smooth((s-12.14f)/3.96f)*smooth((22.2f-s)/2.2f);
        rise=126*smooth((s-departure)/2.45f);
        lead=(travel(s)-pan)*lens;
    }
};

void meadow(Frame& f,float s,float t,const Camera& cam,int dir,float fade){
    const float drift=dir>0?cam.pan:134-cam.pan;
    const float show=smooth((s-2.6f)*.60f)*smooth((22.4f-s)*.76f);
    // Distant pinpricks of light, then a darker row of flowers. Both
    // travel more slowly than the landing site in the foreground.
    for(int i=0;i<43;i++){
        float p=phase(random(i+76)+t*std::round(16+26*random(i+182))/(tau*100));
        float x=63*random(i+287)+2.32f*std::cos(t*.87f+i);
        float y=63-63*p;
        float depth=.08f+.26f*random(i+40);
        x=68*phase((x+2-depth*drift)/68)-2;
        y-=show*depth*17;
        dot(f,x,y,{244,147,55},1.37f*std::sin(tau*.5f*p));
    }
    const float garden=show*fade;
    if(garden<=0)return;
    for(int i=0;i<11;i++){
        const float k=.32f+.35f*random(i+3);
        float x=dir*(13*i-32-k*cam.pan)+31.5f+1.6f*std::sin(t*1.35f+i);
        float y=68-(10+13*random(i+172))*show+cam.rise*k;
        if(x< -6||x>69||y>68)continue;
        float a=k*garden*.81f;
        stroke(f,x,y,x+3*std::sin(i+1.f),64,{32,147,75},a);
        for(int j=0;j<5;j++){
            float r=tau*(j*.2f+i*.17f);
            dot(f,x+5*k*std::cos(r),y+3*k*std::sin(r),
                i%2?Color(255,73,125):Color(232,121,255),a*1.55f);
        }
        dot(f,x,y,{255,191,40},a*2.7f);
    }
}

void blossom(Frame& f,float cx,float cy,float zoom,int dir,float light){
    if(light<=0||cy>64+14*zoom||cx< -23*zoom||cx>64+23*zoom)return;
    // Curved stem and two leaves, behind the corolla.
    for(int j=0;j<36;j++){
        float x=cx+dir*zoom*(.11f*j+1.85f*std::sin(.18f*j)),y=cy+j*zoom;
        for(int i=-1;i<=1;i++)
            dot(f,x+i*zoom,y,i?Color(14,101,61):Color(119,205,70),light);
    }
    for(int side:{-1,1}){
        float base=side<0?16.f:21.f;
        for(int i=0;i<=30;i++){
            float p=i/30.f,w=4*std::sin(p*tau*.5f);
            float x=cx+dir*zoom*(1.9f+side*p*(side<0?22:16));
            float y=cy+zoom*(base-7*p+3*std::sin(p*tau*.7f));
            for(int j=-3;j<=3;j++)
                dot(f,x,y+w*j*.25f*zoom,j?Color(7,81-13*j,41):Color(73,154,45),light*.74f);
        }
    }
    // Two staggered rings seen obliquely. Each lobe has a central vein,
    // a shaded fold and a bright outer lip.
    const Color base=dir>0?Color(136,7,67):Color(148,19,57);
    const Color tip=dir>0?Color(255,94,179):Color(255,137,54);
    for(int x=std::max(0,int(cx-23*zoom));x<=std::min(63,int(cx+23*zoom));x++)
        for(int y=std::max(0,int(cy-13*zoom));y<=std::min(63,int(cy+13*zoom));y++){
            float u=(x-cx)/zoom,v=(y-cy)/(.56f*zoom);
            float r=std::sqrt(u*u+v*v);
            if(r>22)continue;
            float a=std::atan2(v,u);
            Color c;
            float cover=0;
            for(int layer:{0,1}){
                float k=.5f+.5f*std::cos((layer?8:10)*a+layer*2.5f+.7f);
                float edge=(layer?8:12)+(layer?6:8)*std::sqrt(k)+1.2f*std::cos(a*3+layer);
                float alpha=unit((edge-r)*zoom+.45f);
                if(alpha<=0)continue;
                Color petal=mix(base,tip,.06f+.54f*k+.35f*r/edge);
                petal=mix(petal,{255,197,143},.45f*unit(1.6f-edge+r)*k);
                petal=scale(petal,(layer?1.f:.8f)*(.62f+.38f*k));
                c=mix(c,petal,alpha);cover=std::max(cover,alpha);
            }
            if(r<6.7f){
                c=mix({219,68,6},{255,208,26},unit(1.7f-r*.19f-.08f*v));
                if(r<4.8f&&int(u+v+19)%3==0)c={255,243,120};
                cover=1;
            }
            if(cover>0)f.set(x,y,mix(f.get(x,y),c,light*cover));
        }
}

void thorax(Frame& f,float x,float y,float a,float zoom,float profile,int dir,float sip){
    float ca=std::cos(a),sa=std::sin(a);
    for(int side:{-1,1}){
        for(int i=0;i<23;i++){
            float q=i/22.f;
            float u=side*(1+7*std::sin(q*1.43f));
            float v=-6-11*q;
            u+=profile*(-dir*(1+(7+side*2)*std::sin(q*1.75f))-u);
            v+=profile*q*(side*2+.9f*sip);
            float dx=x+zoom*(ca*u-sa*v),dy=y+zoom*(sa*u+ca*v);
            dot(f,dx,dy,{250,182,89},i==22?1.2f+1.25f*zoom:zoom);
        }
    }
    for(int i=-7;i<13;i++){
        float u=x-sa*i*zoom,v=y+ca*i*zoom;
        float w=zoom*(i<-5?1.54f:i<2?1.96f:1.16f-.05f*(i-2));
        for(int j=-2;j<=2;j++){
            float k=.5f*j*w;
            f.set(int(std::round(u+k*ca)),int(std::round(v+k*sa)),{22,17,40});
        }
    }
    for(int i=-7;i<13;i++)
        dot(f,x-sa*i*zoom,y+ca*i*zoom,i%3?Color(156,106,66):Color(255,221,122),zoom*1.05f);
    dot(f,x+sa*7*zoom,y-ca*7*zoom,{255,239,173},1.6f);
}

void feet(Frame& f,float x,float y,int dir,float scale,float reach,float sip){
    if(reach<=0)return;
    for(int i:{-1,0,1}){
        const float u=x+dir*scale*(2+i*2),v=y+reach*scale*(3-.7f*i);
        const float k=x+dir*scale*(2+5*i);
        stroke(f,u,y,k,v,{255,173,92},reach*.87f);
        stroke(f,k,v,k+dir*scale*(i-1),y+reach*scale*6.6f,{255,196,105},reach*.83f);
    }
    // Uncurl the proboscis toward the nectar.
    for(int i=0;i<17;i++){
        float q=i/16.f;
        float u=x+dir*scale*(7+3.1f*q+(2.6f-sip)*std::sin(q*3.14f));
        float v=y+scale*(.52f+q*reach*(6.6f+.6f*sip));
        dot(f,u,v,{255,198,83},reach*.64f);
    }
}
} // namespace

void butterfly(Frame& f,const Input& input){
    // Keep phase precision even when the clock runs for weeks.
    const float t=float(std::fmod(input.ms*.001,628.3185307179586));
    const float age=input.boost_ms*.001f;
    const float magic=smooth(age*1.29f)*smooth((5-age)*1.25f);
    const int dir=(input.ms/lap)%2==0?1:-1;
    const float s=(input.ms%lap)*.001f;
    const Camera cam(s);
    const Pose p=route(s);
    const float flight=smooth((s-2.1f)*.8f)*smooth((23.8f-s)*.8f);
    const float profile=smooth((s-14.64f)/1.4f)*smooth((21.f-s)*1.1f);
    const float perch=smooth((s-15.5f)*1.8f)*smooth((20.5f-s)*2.1f);
    const float reach=smooth((s-15.65f)*2.6f)*smooth((20.3f-s)*3.2f)*(1-magic);
    const float sip=.5f+.5f*std::sin(t*4.4f);
    const float bend=1.5f*smooth((s-landing+.13f)*4)*smooth((20.48f-s)*2.3f)
                    +.8f*perch*std::sin((s-landing)*11)*smooth((17.4f-s)*.8f);
    const float breeze=1.35f*std::sin(t*1.42f)+.51f*std::cos(t*3.1f);
    const float hover=1-.70f*flight;
    float cx=31.5f+dir*(p.x-31.5f+cam.lead+breeze*profile);
    float cy=p.y+bend;
    // On the way back, curve inside the bottom-right minute display.
    if(dir<0){
        float turn=smooth((s-7.15f)*.85f)*smooth((10.28f-s)*.95f);
        cx-=4*turn;cy-=5*turn;
    }
    cx+=2.4f*std::sin(t*1.25f)*hover*(1-perch);
    cy+=2.7f*std::sin(t*1.7f)*hover*(1-perch);
    cx+=(31.5f-cx)*magic;cy+=(32.4f-cy)*magic;
    // During a swarm, keep the same reference turn for each transition.
    // Wrapping the angle every frame could flip a wing midway through it.
    float heading=p.heading;
    if(magic>0&&magic<1){
        float edge=std::clamp(s+(age<1?-age:5-age),0.f,lap*.001f);
        heading-=360*std::round(route(edge).heading/360);
    }
    float roll=dir*heading*(tau/360)+.14f*std::sin(1.16f*t)*(1-perch);
    roll=roll*(1-magic)+.18f*magic*std::cos(t*3);
    const float zoom=p.size+(.67f-p.size)*magic;
    float bank=profile*(1-magic);
    float pitch=.12f+.21f*std::cos(2.23f*t)*(1-bank);
    float yaw=(.105f*std::sin(t*.93f)+dir*flight*.22f*std::cos(2.1f*t))*(1-bank)
             +dir*bank*1.24f;
    // Add complete wingbeats during the dives and lift-off. This keeps
    // both the speed and the phase continuous across the lap boundary.
    float beats=6*smooth((s-2.35f)/6.7f)+4*smooth((s-9.82f)/5.5f)+2*smooth((s-19.85f)/2.9f);
    float beat=6.9f*t+1.6f*std::sin(2.5f*t)+tau*beats;
    float shift=magic*(153+48*std::sin(age*2.83f));
    f.clear();
    meadow(f,s,t,cam,dir,1-magic);
    float flowerX=31.5f+dir*(139.5f-cam.pan+breeze)*cam.lens;
    float flowerY=31.5f+(11+cam.rise+bend)*cam.lens;
    blossom(f,flowerX,flowerY,cam.lens,dir,1-magic);
    swarm(f,age,cx,cy,false);
    float lift=.09f+(.94f-.19f*flight)*(.5f+.5f*std::sin(beat));
    float lag=.07f+(.78f-.10f*flight)*(.5f+.5f*std::sin(beat-.61f));
    lift+=bank*(1.02f+.29f*std::cos(t*2.85f)-lift);
    lag+=bank*(.96f+.24f*std::cos(t*2.85f-.3f)-lag);
    static const Wing fore(false),hind(true);
    for(int side:{-dir,dir}){
        float light=side==dir?1:1-.49f*bank;
        hind.draw(f,cx,cy,zoom,roll,pitch,yaw,lag,side,shift+24,light);
        fore.draw(f,cx,cy,zoom,roll,pitch,yaw,lift,side,shift,light);
    }
    feet(f,cx,cy,dir,zoom,reach,sip);
    thorax(f,cx,cy,roll,zoom,bank,dir,sip);
    swarm(f,age,cx,cy,true);
}
} // namespace cp
