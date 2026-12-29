#include "light.hpp"

namespace cp {
namespace {
using namespace fx;

struct V {
    float x,y,z;
    V operator+(V v)const{return {x+v.x,y+v.y,z+v.z};}
    V operator-(V v)const{return {x-v.x,y-v.y,z-v.z};}
    V operator*(float s)const{return {x*s,y*s,z*s};}
    float product(V v)const{return x*v.x+y*v.y+z*v.z;}
    float axis(int i)const{return i==0?x:i==1?y:z;}
};
struct Rotation {
    int axis;
    float c,s;
    Rotation(int i,float angle):axis(i),c(std::cos(angle)),s(std::sin(angle)){}
    V operator()(V v)const{
        if(axis==0)return {v.x,c*v.y-s*v.z,s*v.y+c*v.z};
        if(axis==1)return {c*v.x+s*v.z,v.y,c*v.z-s*v.x};
        return {c*v.x-s*v.y,s*v.x+c*v.y,v.z};
    }
};
struct Block {
    V p,axes[3]={{1,0,0},{0,1,0},{0,0,1}};
    void turn(const Rotation& r){
        p=r(p);
        for(auto& d:axes)d=r(d);
    }
};

// The last four turns undo the first four, so every piece keeps its
// material and orientation even when playback skips a frame or changes speed.
struct Turn {int axis,layer,sign;};
constexpr Turn moves[]={{1,-1,1},{0,1,-1},{2,1,1},{1,1,1},
                        {1,1,-1},{2,1,-1},{0,1,1},{1,-1,-1}};

struct Pixel {float depth;std::uint8_t r,g,b;};
struct Surface {
    // Two samples on each axis keep rotating bevels from breaking into dots.
    Pixel pixels[128][128]{};
    static constexpr float focal=142,eye=7.4f;
    float mid;
    explicit Surface(float center):mid(center*2+1){}

    void face(V pos,V n,V u,V v,float size,Color pigment,float shine){
        V p=pos+n*size;
        float plane=n.product(p);
        if(plane>=-.01f)return;
        float left=128,right=0,top=128,bottom=0;
        for(int i:{-1,1})for(int j:{-1,1}){
            V q=p+u*(size*i)+v*(size*j);
            float x=64+q.x*focal/q.z,y=mid+q.y*focal/q.z;
            left=std::min(left,x);right=std::max(right,x);
            top=std::min(top,y);bottom=std::max(bottom,y);
        }
        const float du=u.product(p),dv=v.product(p);
        const float lit=.67f-.18f*n.y-.19f*n.z+.09f*n.x;
        const float spec=unit((n.product({-.38f,-.57f,-.73f})-.87f)*8);
        const Color base=scale(pigment,lit),edge=mix(pigment,{232,252,255},.46f);
        const int x0=std::max(0,int(left)),x1=std::min(127,int(right));
        const int y0=std::max(0,int(top)),y1=std::min(127,int(bottom));
        for(int j=y0;j<=y1;++j)for(int i=x0;i<=x1;++i){
            V ray{(i+.5f-64)/focal,(j+.5f-mid)/focal,1};
            const float dot=n.product(ray);
            if(dot>=-.001f)continue;
            float depth=plane/dot;
            auto& out=pixels[j][i];
            if(out.depth && out.depth<depth)continue;
            float a=(ray.product(u)*depth-du)/size,b=(ray.product(v)*depth-dv)/size;
            float x=std::abs(a),y=std::abs(b),r=std::max(x,y);
            if(r>1 || x+y>1.82f)continue;
            float flash=unit(1-std::abs(.5f*(i+j)-shine)*.12f);
            Color c=mix(base,edge,spec*.32f+.4f*flash+.08f*(1-b));
            if(r>.82f)c=(b<-.82f||a<-.82f)?edge:scale(base,.52f);
            out={depth,std::uint8_t(c.r),std::uint8_t(c.g),std::uint8_t(c.b)};
        }
    }

    void resolve(Frame& f)const{
        for(int x=0;x<64;x++)for(int y=0;y<64;y++){
            int r=0,g=0,b=0,samples=0;
            for(int j=0;j<2;j++)for(int i=0;i<2;i++){
                auto& p=pixels[y*2+j][x*2+i];
                if(p.depth){r+=p.r;g+=p.g;b+=p.b;samples++;}
            }
            if(!samples)continue;
            Color bg=f.get(x,y);
            f.set(x,y,{(r+bg.r*(4-samples))*.25f,(g+bg.g*(4-samples))*.25f,
                       (b+bg.b*(4-samples))*.25f});
        }
    }
};

void pedestal(Frame& f,float t,float burst,float center){
    for(int k=0;k<34;k++){
        float x=random(k+148)*64,y=56*phase(random(k+91)-.05f*t);
        dot(f,x,y,{104,102,255},.65f*std::sin(y*tau/112));
    }
    const Color cyan(12,191,255),violet(171,43,251);
    glow(f,32,55,18,cyan,.43f);
    ring(f,31.5f,57,20,3.8f,violet,.69f);
    ring(f,31.5f,57,14,2.4f,cyan,.84f);
    for(int i=0;i<5;i++){
        float a=t*1.6f+i*tau/5;
        dot(f,31.5f+20*std::cos(a),57+3.8f*std::sin(a),{122,241,255},1.95f);
    }
    glow(f,31.5f,center,31,violet,.29f+.19f*burst);
    if(burst<=0)return;
    const Color core(255,132,22);
    glow(f,31.5f,center,18,core,1.3f*burst);
    glow(f,31.5f,center,7,{255,246,191},2.4f*burst);
    for(int i=0;i<14;i++){
        float a=i*tau/14+t*1.4f,l=4.5f+3*std::sin(i+t*8);
        stroke(f,31.5f,center,31.5f+l*std::cos(a),center+l*std::sin(a),core,burst);
    }
}
} // namespace

void reactor(Frame& f,const Input& in){
    const float t=(in.ms%3600000)*.001f,action=in.boost_ms*.001f;
    float burst=smooth(action*1.25f)*smooth((5-action)*1.25f);
    float center=30.25f+1.1f*std::sin(t*1.65f);
    pedestal(f,t,burst,center);
    Surface image(center);
    float sequence=std::fmod(t*.64f,8.f);
    float phaseAngle=smooth((phase(sequence)-.17f)*1.7f);
    float separate=.08f*(1-std::cos(phaseAngle*tau))+.17f*(1+std::sin(1.7f*t-.9f));
    float size=.442f-.124f*burst;
    float shine=phase(.38f*t)*182-26;
    const Rotation yaw(1,.68f+.54f*t+tau*smooth(action*.2f));
    const Rotation pitch(0,-.52f+.28f*std::sin(.67f*t));
    const Rotation bank(2,.14f*std::sin(.84f*t));
    const Color palette[]={{6,218,250},{243,18,111},{255,132,5},{34,239,124},{138,34,255},{29,76,254}};
    for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++)for(int z=-1;z<=1;z++){
        if(!(x||y||z))continue;
        Block b{{float(x),float(y),float(z)}};
        for(int k=0;k<=int(sequence);k++){
            auto turn=moves[k];
            if(b.p.axis(turn.axis)*turn.layer>.5f)
                b.turn({turn.axis,turn.sign*tau*.25f*(k<int(sequence)?1:phaseAngle)});
        }
        b.turn(yaw);b.turn(pitch);b.turn(bank);
        b.p=b.p*(1+.45f*separate);
        if(burst>0){
            // Peel the pieces away from the core in camera space. Ease the
            // pole crossing so a tile passing behind the core never jumps.
            float r=std::sqrt(b.p.x*b.p.x+b.p.y*b.p.y+.097f);
            b.p.x+=burst*b.p.x*(.97f/r-.31f);
            b.p.y+=burst*b.p.y*(.97f/r-.31f);
            auto pos=b.p;
            b.turn({(x+2*y+z+4)%3,tau*smooth(action*.2f)});
            b.p=pos;
        }
        // Pull the camera back as the layers separate. Even the nearest
        // corner needs a little headroom when a layer turns edge-on.
        b.p.z+=Surface::eye+.68f*separate+.42f*burst;
        for(int axis=0;axis<3;axis++)for(int sign:{-1,1}){
            auto pigment=palette[2*axis+(sign>0)];
            image.face(b.p,b.axes[axis]*sign,b.axes[(axis+1)%3],b.axes[(axis+2)%3],
                       size,pigment,shine);
        }
    }
    image.resolve(f);
    if(burst>0)for(int i=0;i<24;i++){
        float a=t*1.7f+i*2.4f,r=30*phase(action*.82f+random(i));
        dot(f,31.5f+r*std::cos(a),center+r*std::sin(a),{255,192,50},burst*1.8f);
    }
    neon(f);
}
} // namespace cp
