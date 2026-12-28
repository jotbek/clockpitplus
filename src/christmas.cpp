#include "graphics.hpp"

namespace cp {
namespace {
constexpr float tau=6.28318530718f;
constexpr int ss=2,side=64*ss;
float unit(float a){return std::clamp(a,0.f,1.f);}
float cycle(float a){return a-std::floor(a);}
float rnd(unsigned i){
    i=(i^123457u)*0x9e3779b9u;
    i^=i>>15;i*=0x85ebca6bu;
    return (i>>16)/65536.f;
}
struct Point {float x,y,z;};
struct Sample {float z=-1000;unsigned char rgb[3]{};};
struct Light {Point p;Color c;float power;};

// Positive Z faces the viewer. Depth testing hides the back of each garland
// as it passes behind the foliage. Downsample once to keep motion continuous.
struct Tree {
    Sample pixels[side][side];
    Light lamps[160];
    int lights=0;
    int shadow;
    float t,angle,tilt,zoom,show;
    explicit Tree(const Input& in) {
        // Stop lifting once shadows reach the midtones. Very low brightness
        // must still be able to dim all the way to black.
        shadow=std::clamp(in.stable_channel,137,200);
        t=(in.ms%120000)*.001f;
        angle=t*tau/15+.12f*std::sin(t*tau/5);
        tilt=.102f+.034f*std::sin(t*tau/10);
        zoom=.985f+.025f*std::cos(t*tau/12);
        show=in.boost_ms<0?-1.f:in.boost_ms*.001f;
    }
    Point project(float x,float y,float z)const{
        const float k=zoom*140/(140-z);
        return {32+x*k,32+(y-32+z*tilt)*k,z};
    }
    Point ring(float r,float y,float a)const{
        return project(r*std::sin(a),y,r*std::cos(a));
    }
    static void put(Sample &p,float z,Color c) {
        if(z<p.z)return;
        p.z=z;
        p.rgb[0]=c.r;p.rgb[1]=c.g;p.rgb[2]=c.b;
    }
    static int start(float u){return std::max(0,int(u*ss));}
    static int end(float u){return std::min(side-1,int(u*ss));}
    void triangle(Point a,Point b,Point c,Color color){
        const int x0=start(std::min({a.x,b.x,c.x})),x1=end(std::max({a.x,b.x,c.x}));
        const int y0=start(std::min({a.y,b.y,c.y})),y1=end(std::max({a.y,b.y,c.y}));
        float bx=b.x-a.x,by=b.y-a.y,cx=c.x-a.x,cy=c.y-a.y;
        const float det=bx*cy-cx*by;
        if(std::abs(det)<.0001f)return;
        const float inv=1/det,dz=b.z-a.z,ez=c.z-a.z;
        const float du=cy*inv/ss,dv=-by*inv/ss;
        const float x=(x0+.5f)/ss-a.x;
        for(int iy=y0;iy<=y1;++iy){
            float y=(iy+.5f)/ss-a.y;
            float u=(x*cy-y*cx)*inv,v=(y*bx-x*by)*inv;
            for(int ix=x0;ix<=x1;++ix,u+=du,v+=dv){
                if(u>=-.0001f&&v>=-.0001f&&u+v<=1.0001f)
                    put(pixels[iy][ix],a.z+u*dz+v*ez,color);
            }
        }
    }
    void quad(Point a,Point b,Point c,Point d,Color color){
        triangle(a,b,c,color);triangle(a,c,d,color);
    }
    void globe(Point p,float r,Color color,bool glass=false){
        r*=140/(140-p.z);
        int x0=start(p.x-r),x1=end(p.x+r),y0=start(p.y-r),y1=end(p.y+r);
        const float inverse=1/r;
        for(int iy=y0;iy<=y1;iy++)for(int ix=x0;ix<=x1;ix++){
            const float dx=((ix+.5f)/ss-p.x)*inverse,dy=((iy+.5f)/ss-p.y)*inverse;
            const float q=1-dx*dx-dy*dy;
            if(q<0)continue;
            const float n=std::sqrt(q),z=p.z+r*n;
            if(z<pixels[iy][ix].z)continue;
            Color c=color;
            if(glass){
                const float light=unit(n*.73f-dx*.34f-dy*.54f);
                const float shine=unit((light-.83f)*6.f);
                c=mix(scale(c,.53f+.64f*light),{255,249,218},shine*.86f);
            }
            put(pixels[iy][ix],z,c);
        }
    }
    void lamp(Point p,Color c,float power){
        if(lights<int(std::size(lamps)))lamps[lights++]={p,c,power};
    }
    float ripple(float y)const{
        if(show<0)return 0;
        const float a=unit(show*4)*unit((5-show)*2);
        return a*unit(1-std::abs(y-(show*19-10))*.16f);
    }

    // Seven scalloped skirts, each formed from individual ridged boughs.
    // The branch tips curl up and are brighter on the side facing the key light.
    void pine(){
        quad(project(-1.9f,45,2),project(1.9f,45,2),project(1.9f,57,2),
             project(-1.9f,57,2),{128,59,23});
        for(int layer=0;layer<7;++layer){
            const int count=9+2*layer;
            const float radius=5.1f+layer*2.85f;
            const float bottom=17.4f+5.25f*layer,top=bottom-9-layer*.87f;
            const float phase=angle+layer*2.4f;
            for(int j=0;j<count;++j){
                const float a=phase+tau*j/count;
                const float step=tau*.50f/count;
                const float wave=std::sin(a*3+t*tau/4)*.3f;
                const float length=radius*(.97f+.06f*rnd(layer*50+j));
                const float endY=bottom+wave+1.5f*rnd(j+93*layer);
                const float front=std::cos(a),left=-std::sin(a);
                const float shine=unit(.5f+.34f*front+.24f*left);
                float hue=rnd(81+layer*47+j);
                const Color tint=mix({0,214,119},{7,152,146},hue);
                const float light=.54f+.5f*shine;
                const float sweep=ripple(endY);
                const Color edge=mix(scale(tint,light),{250,248,172},sweep*.9f);
                const Color deep=scale(tint,.14f+.13f*shine);
                // Adjacent ribs meet along their valleys. A darker underside
                // closes each section so the next tier can pass underneath.
                const float spine=layer?.26f:0;
                Point root=ring(radius*spine,top,a);
                Point ridge=ring(length*.57f,top+(bottom-top)*.47f,a+.025f);
                Point tip=ring(length,endY,a);
                Point curl=ring(length*1.03f,endY-.8f,a);
                Point foot=ring(radius*.39f,bottom+1.4f,a);
                for(int sign:{-1,1}){
                    const float b=a+step*sign;
                    const float intensity=sign<0?.91f:.67f;
                    const Point upper=ring(radius*.28f,top+2.7f,b);
                    const Point mid=ring(radius*.57f,bottom-3.4f,b);
                    const Point outer=ring(radius*.83f,bottom-.5f,b);
                    triangle(root,ridge,upper,deep);
                    triangle(upper,ridge,mid,scale(edge,.40f*intensity));
                    triangle(mid,ridge,tip,scale(edge,.78f*intensity));
                    triangle(mid,tip,outer,scale(edge,intensity));
                    triangle(tip,outer,curl,mix(edge,{150,255,255},.35f));
                    triangle(tip,outer,foot,deep);
                }
            }
        }
    }

    void lightsAndOrnaments(){
        constexpr int dots=360;
        // A golden spiral with bulbs chasing each other around the tree.
        for(int i=0;i<dots;i++){
            const float u=float(i)/dots,a=angle+tau*(u*4.25f+.04f);
            const float y=11.6f+37.3f*u+.56f*std::sin(5*a-5*angle);
            Point p=ring(2.6f+20.9f*u,y,a);
            const float v=.55f+.4f*std::cos(a);
            globe(p,.46f,scale({237,124,11},v));
            if(i%6==0){
                const float hot=unit(.58f+.48f*std::sin(i*.18f-t*tau/2.5f)+ripple(y));
                const Color c=mix({255,118,9},{255,253,162},hot);
                globe(p,.65f+hot*.20f,c);
                lamp(p,{255,137,24},.45f+.87f*hot);
            }
        }
        const Color colors[]={{255,12,39},{47,122,255},{255,25,120},{23,237,251},{255,58,21}};
        for(int layer=0;layer<7;layer++){
            const int n=3+layer;
            for(int j=0;j<n;j++){
                const float a=angle+tau*j/n+layer*1.69f;
                const float y=16.5f+layer*5.25f+1.22f*std::sin(j*3.4f+layer);
                const float r=5.25f+layer*2.88f,sz=1.12f+.45f*rnd(18*layer+j);
                Point p=ring(r,y,a);
                Color c=colors[(j*3+layer*2)%5];
                globe(ring(r,y-sz,a),.46f,{255,190,42});
                globe(p,sz,c,true);
                float twinkle=unit((std::sin(t*tau/3+layer*3+j*1.7f)-.86f)*7);
                lamp(p,c,.4f+twinkle*.94f+ripple(y));
            }
        }
    }

    void presents(){
        const Color wrap[]={{255,24,51},{77,65,255},{231,33,133},{0,156,244},
                            {247,70,19},{160,41,244},{255,27,64}};
        for(int i=0;i<7;i++){
            const float a=angle+i*tau/7+.35f;
            const float x=17*std::sin(a),z=12*std::cos(a);
            const float ca=std::cos(a),sa=std::sin(a);
            auto at=[&](float u,float v,float w){return project(x+u*ca+w*sa,v,z+w*ca-u*sa);};
            const float half=2.7f+.8f*rnd(i+90),top=52.4f+1.6f*std::cos(2.f*i);
            const Color ribbon=i%2?Color(102,248,255):Color(255,209,46);
            for(int j=0;j<4;j++){
                const float f=std::cos(a+.25f*tau*j);
                if(f<-.05f)continue;
                auto face=[&](float u,float v){
                    if(!j)return at(u,v,half);
                    if(j==1)return at(half,v,-u);
                    if(j==2)return at(-u,v,-half);
                    return at(-half,v,u);
                };
                const Color c=scale(wrap[i],.46f+.47f*f);
                quad(face(-half,top),face(half,top),face(half,57.5f),face(-half,57.5f),c);
                auto bow=[&](float u,float v){auto p=face(u,v);p.z+=.25f;return p;};
                quad(bow(-.58f,top),bow(.58f,top),bow(.58f,57.5f),bow(-.58f,57.5f),ribbon);
                quad(bow(-half,top),bow(half,top),bow(half,top+.75f),bow(-half,top+.75f),
                     mix(c,{255,246,209},.52f));
            }
            quad(at(-half,top,-half),at(half,top,-half),at(half,top,half),at(-half,top,half),
                 mix(wrap[i],ribbon,.46f));
            globe(at(-.83f,top-.4f,.12f),.86f,ribbon);
            globe(at(.83f,top-.4f,.12f),.86f,ribbon);
        }
    }

    void star(){
        const float pulse=std::sin(t*tau/2);
        const float size=5.1f+.23f*pulse+ .4f*ripple(7);
        const float y=6.1f+.28f*std::cos(t*tau/3);
        const float wave=std::sin(t*tau/5)*.51f;
        const Point center={32,y,4};
        Point edge[10];
        for(int i=0;i<10;i++){
            const float a=i*tau/10+.105f*std::sin(t*tau/6),r=i%2?size*.45f:size;
            edge[i]={32+r*std::sin(a)*std::cos(wave),y-r*std::cos(a),r*std::sin(a)*std::sin(wave)};
        }
        for(int i=0;i<10;i++){
            const float shade=.56f+.38f*std::cos(i*3.07f+t*tau/4);
            triangle(center,edge[i],edge[(i+1)%10],mix({255,111,6},{255,255,194},shade));
        }
        lamp(center,{255,168,34},1.7f+.52f*pulse);
    }
    // At normal exposure a channel below 131 can quantize to zero on the
    // two-plane panel. Give solid surfaces a continuous shadow tone, keeping
    // the cooler highlights on the lit faces and the dark silhouette intact.
    void shadeSolid(unsigned char* rgb)const{
        const int peak=std::max({rgb[0],rgb[1],rgb[2]});
        constexpr int floor=137, knee=200;
        if(!peak||peak>=knee)return;
        const int target=std::max(shadow,floor+(knee-floor)*peak*peak*peak/(knee*knee*knee));
        for(int i=0;i<3;i++){
            const int v=rgb[i];
            rgb[i]=v+(target-peak)*v*v/(peak*peak);
        }
    }
    void resolve(Frame &f)const{
        for(int y=0;y<64;y++)for(int x=0;x<64;x++){
            unsigned sum[3]={},empty=0;
            for(int j=0;j<ss;j++)for(int i=0;i<ss;i++){
                const Sample& p=pixels[y*ss+j][x*ss+i];
                if(p.z<-900){++empty;continue;}
                for(int k=0;k<3;k++)sum[k]+=p.rgb[k];
            }
            if(empty==ss*ss)continue;
            auto b=f.data.data()+Frame::offset(x,y);
            for(int k=0;k<3;k++)b[k]=(sum[k]+empty*b[k]+2)/(ss*ss);
            if(!empty)shadeSolid(b);
        }
        for(int i=0;i<lights;i++){
            auto [p,c,power]=lamps[i];
            const int u=std::clamp(int(p.x*ss),0,side-1),v=std::clamp(int(p.y*ss),0,side-1);
            if(pixels[v][u].z>p.z+2.6f)continue;
            const int r=power>1.6f?4:2;
            for(int y=int(p.y)-r;y<=int(p.y)+r;y++)for(int x=int(p.x)-r;x<=int(p.x)+r;x++){
                const float dx=x+.5f-p.x,dy=y+.5f-p.y;
                float gain=power/(1.f+2.8f*(dx*dx+dy*dy));
                f.add(x,y,scale(c,gain));
            }
        }
    }
    void background(Frame &f)const{
        // A pool of reflected light on blue ice below the gifts.
        f.clear();
        for(int y=50;y<64;y++)for(int x=0;x<64;x++){
            const float dx=x-31.5f,dy=y-56.5f;
            const float ice=unit(1-.00114f*dx*dx-.023f*dy*dy);
            f.set(x,y,{56*ice,98*ice,151*ice});
        }
        const float y=6.1f+.28f*std::cos(t*tau/3);
        for(int j=0;j<19;j++)for(int x=21;x<43;x++){
            float u=x-31.5f,v=j+.5f-y;
            f.add(x,j,scale({175,82,9},unit(1-(u*u+v*v)*.0085f)*.49f));
        }
    }
    static void speck(Frame &f,float x,float y,Color color,float strength){
        if(x<0||x>=64||y<0||y>=64)return;
        const int u=int(x),v=int(y);
        const float a=x-u,b=y-v;
        f.add(u,v,scale(color,(1-a)*(1-b)*strength));
        f.add(u+1,v,scale(color,a*(1-b)*strength));
        f.add(u,v+1,scale(color,(1-a)*b*strength));
        f.add(u+1,v+1,scale(color,a*b*strength));
    }
    void snow(Frame &f,bool near)const{
        for(int i=near?74:0;i<(near?87:74);++i){
            const float d=rnd(i+7),s=near?2.f:1.f;
            const float y=64*cycle(rnd(i+539)+t*(near?23+i%9:6+i%10)/120);
            const float x=64*cycle(rnd(i+997)+.055f*s*std::sin(i+t*tau/(d>.5f?6:8))+.009f*y);
            const float shine=.65f+.35f*std::sin(i*1.7f+t*tau/4);
            const float intensity=shine*(.4f+d*.82f)*(near?.86f:1.f);
            speck(f,x,y,{156,211,255},intensity);
            if(d>.85f&&!near){
                speck(f,x-1,y,{164,200,255},intensity*.36f);
                speck(f,x+1,y,{164,200,255},intensity*.36f);
                speck(f,x,y-1,{164,200,255},intensity*.36f);
                speck(f,x,y+1,{164,200,255},intensity*.36f);
            }
        }
    }
    void glitter(Frame &f)const{
        if(show<0)return;
        for(int i=0;i<98;++i){
            const float delay=rnd(60+i)*2.6f,age=show-delay;
            if(age<0||age>2.4f)continue;
            const float x=32+(rnd(i+172)-.5f)*32*age;
            const float y=6+age*(rnd(i+201)*14-9)+11*age*age;
            const float value=unit(6*age)*unit((2.4f-age)*1.6f);
            speck(f,x,y,i%3?Color(255,177,25):Color(137,231,255),1.6f*value);
        }
    }
};
}
void christmas(Frame& frame,const Input& input){
    Tree scene(input);
    scene.background(frame);
    scene.snow(frame,false);
    scene.pine();
    scene.lightsAndOrnaments();
    scene.presents();
    scene.star();
    scene.resolve(frame);
    scene.snow(frame,true);
    scene.glitter(frame);
}
} // namespace cp
