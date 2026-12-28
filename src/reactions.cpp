#include "light.hpp"

namespace cp {
namespace {
using namespace fx;

void dial(Frame& f,const Input& input,float t,float fade){
    const float second=input.local.tm_sec*tau/60.f;
    for(int i=0;i<42;i++){
        const float p=phase(t*.61f+fx::random(i+71));
        const float a=i*tau/42+.41f*t,r=8+25*p;
        dot(f,31.5f+r*std::sin(a),31.5f-r*std::cos(a),hsv(i*42+t*70,.75f,1),
            1.65f*fade*std::sin(p*tau*.5f));
    }
    for(int i=0;i<60;i++){
        const float a=i*tau/60,dx=std::sin(a),dy=-std::cos(a);
        float mark=30.f-7*std::sin(3*a-t*4)*(1-fade);
        Color c=hsv(174+i*2+32*t,.65f,1);
        if(i%5==0)stroke(f,31.5f+(mark-3)*dx,31.5f+(mark-3)*dy,
                         31.5f+mark*dx,31.5f+mark*dy,c,fade);
        else dot(f,31.5f+mark*dx,31.5f+mark*dy,c,fade*1.25f);
    }
    for(int k=0;k<3;k++){
        const float head=second+k*tau/3+tau*smooth(t/5)*3;
        for(int i=0;i<49;i++){
            const float a=head-.034f*i,r=26.5f-3*k+2*std::sin(3*a+2*t);
            float x=31.5f+r*std::sin(a),y=31.5f-r*std::cos(a);
            Color c=hsv(43+110*k+i,.9f,1);
            dot(f,x,y,c,(1-i/49.f)*fade*1.7f);
            if(!i)glint(f,x,y,c,fade);
        }
    }
}

// Taper the feathers along their own swept arcs. The shoulder starts the
// stroke before the tips, and three longer plumes lag behind the body.
void phoenix(Frame& f,float t,float fade){
    dim(f,1-.75f*fade);
    const float cx=31.5f+3*std::sin(2*t),cy=58-34*smooth(t*.94f)-35*smooth((t-3.85f)*.9f)+2*std::sin(t*5);
    for(int i=-1;i<=1;i++)for(int j=0;j<68;j++){
        float u=j/67.f;
        float x=cx+i*(2+10*u)+5*u*std::sin(7*u-t*4+i);
        dot(f,x,cy+u*(31-6*std::abs(i)),mix({255,225,62},{239,15,2},u),1.25f*fade*(1-.5f*u));
    }
    for(int sign:{-1,1}){
        for(int i=12;i>=0;i--){
            const float p=i/12.f;
            const float span=26-12*p*p;
            for(int j=0;j<=42;j++){
                const float u=j/42.f,beat=std::sin(t*5.2f-u*1.6f);
                const float x=cx+sign*(1+span*u);
                const float y=cy+2*p-8*u+u*u*(24*p-7)-7*std::sin(3.14f*u)+beat*u*10;
                Color c=mix({255,222,51},{238,19,6},.64f*u+.28f*p);
                if(i%3==0)c=mix(c,{255,246,151},.48f*u);
                dot(f,x,y,c,fade*(1.55f-u*.37f));
                if(j==42)dot(f,x,y-1,c,fade*.9f);
            }
        }
        for(int j=0;j<14;j++){
            float u=j/14.f;
            stroke(f,cx,cy-5+j,cx+sign*(1+2.6f*std::sin(u*3.14f)),cy-5+j,{255,117,6},fade);
        }
    }
    glow(f,cx,cy-3,6,{255,197,45},fade*1.1f);
    stroke(f,cx,cy-3,cx-1,cy-9,{255,236,136},fade*2);
    glow(f,cx-1,cy-9,3.8f,{255,182,32},fade*1.6f);
    stroke(f,cx,cy-9,cx+3,cy-8,{255,212,48},fade*1.8f);
    dot(f,cx-1,cy-10,{255,255,255},fade*2);
    for(int i=0;i<46;i++){
        const float age=phase(random(i)+t*(.33f+.23f*random(i+150)));
        dot(f,1+61*random(i+36)+2*std::sin(age*6+i),61-56*age,{255,117,25},2*fade*(1-age));
    }
}

void gliders(Frame& f,float t,float fade){
    // Four consecutive Life generations. After four ticks, a glider has
    // moved one cell along each axis. The underlying colony keeps evolving.
    static constexpr int cells[4][5][2]={
        {{1,0},{2,1},{0,2},{1,2},{2,2}},
        {{0,1},{2,1},{1,2},{2,2},{1,3}},
        {{2,1},{0,2},{2,2},{1,3},{2,3}},
        {{1,1},{2,2},{3,2},{1,3},{2,3}}
    };
    for(int x=0;x<64;x++)for(int y=0;y<64;y++){
        auto c=f.get(x,y);
        if(!c.r&&!c.g&&!c.b)continue;
        float r=std::sqrt((x-31.5f)*(x-31.5f)+(y-31.5f)*(y-31.5f));
        float a=unit(1-std::abs(phase((r-12*t)/23)-.5f)*3.3f);
        f.set(x,y,mix(c,hsv(150+3*r+50*t,.87f,.21f+.76f*a),fade));
    }
    for(int group=0;group<3;group++){
        int tick=int((t-group*1.44f)*18);
        if(tick<0)continue;
        for(int dx:{-1,1})for(int dy:{-1,1}){
            Color c=hsv(48*group+90*dx+46*dy+135,.85f,1);
            for(int n=12;n>=0;n--){
                int k=tick-n;
                if(k<0)continue;
                for(auto& p:cells[k%4]){
                    int x=32+dx*(2*(k/4+p[0])+2)-(dx>0?0:2);
                    int y=32+dy*(2*(k/4+p[1])+2)-(dy>0?0:2);
                    if(n)f.add(x,y,scale(c,fade*(.26f-.02f*n)));
                    else for(int i=0;i<2;i++)for(int j=0;j<2;j++)
                        f.add(x+i,y+j,scale(c,fade));
                }
            }
        }
    }
}

// A blinking eye is decoded by a descending scan, then dissolves back into rain.
void decode(Frame& f,float t,float fade){
    const float blink=1-.97f*std::pow(unit(1-std::abs(t-2.95f)/.22f),2.f);
    const float scan=76*smooth(t*.86f)-4,release=76*smooth((t-3.9f)*.95f)-6;
    const float aim=7*(smooth((t-1.65f)*3)-smooth((t-2.7f)*3))-
                    6*(smooth((t-3.1f)*4)-smooth((t-3.85f)*3));
    for(int x=3;x<61;x++){
        float u=x-31.5f,aperture=blink*14*(1-u*u/841);
        for(int y=14;y<50;y++){
            float v=y-31.5f,h=aperture-std::abs(v);
            float k=unit((scan-y)*.5f)*unit((y-release)*.5f)*fade;
            if(h>=-1.2f){
                float xx=u-aim,r=std::sqrt(xx*xx+v*v);
                Color c(1,43,32);
                if(r<12){
                    float a=std::atan2(v,xx);
                    float ray=.75f+.16f*std::sin(25*a+2*t)+.09f*std::sin(12*a-r);
                    c=scale(mix({56,255,168},{0,126,230},r/12),ray);
                    if(r<5)c={};
                    if(r>10.9f||std::abs(r-5)<.65f)c={83,255,178};
                    if((xx+4)*(xx+4)+(v+5)*(v+5)<4)c={242,255,239};
                }else if(int(u)%3==0)c={0,118,55};
                if(h<.9f)c={38,255,113};
                f.set(x,y,mix(f.get(x,y),c,k));
            }
        }
        for(float line:{scan,release})dot(f,x,line,{145,255,189},fade*1.5f);
    }
}

void blueFire(Frame& f,float t,float fade){
    for(int x=0;x<64;x++){
        const float wave=64-82*smooth(t/1.3f)+5*std::sin(.25f*x-5*t);
        for(int y=0;y<64;y++){
            const auto c=f.get(x,y);
            if(!c.r)continue;
            const float k=fade*smooth((y-wave)*.15f);
            const Color cold(.53f*c.g+.5f*c.b,.19f*c.r+.97f*c.g,1.3f*c.r);
            f.set(x,y,mix(c,cold,k));
        }
    }
    for(int i=0;i<49;i++){
        const float v=phase(random(i+9)+t*(.48f+random(i)*.56f));
        const float x=31.5f+(random(i+67)-.5f)*(31+25*v)+v*5*std::sin(7*v+i);
        const float y=58-89*v+29*v*v;
        const Color c=i%4?Color(73,228,255):Color(255,157,24);
        for(int j=0;j<4;j++)dot(f,x-.22f*j,y+j,c,fade*(1.93f-.5f*j)*(1-v*.6f));
    }
}

// The two circular centrelines form a Hopf link. Sample the swept spheres
// into the same depth buffer so each ring passes through the other.
void linkRings(Frame& f,float t,float fade){
    Frame metal;
    float depth[64][64]{};
    const float a=.64f+.37f*std::sin(1.7f*t),b=.95f*std::sin(1.45f*t),c=.91f*t;
    const float ca=std::cos(a),sa=std::sin(a),cb=std::cos(b),sb=std::sin(b);
    const float cc=std::cos(c),sc=std::sin(c);
    for(int k=0;k<2;k++){
        const Color base=k?Color(255,131,12):Color(21,167,245);
        for(int i=0;i<144;i++){
            const float p=i*tau/144,x=(k?7.1f:-7.1f)+14.4f*std::cos(p),y=14.4f*std::sin(p);
            const float v=y*(k?-sa:ca),w=y*(k?ca:sa);
            const float u=cb*x+sb*w,z=cb*w-sb*x;
            const float size=98/(98-z),r=4.7f*size;
            const float cx=31.5f+size*(cc*u-sc*v),cy=31.5f+size*(sc*u+cc*v);
            for(int j=std::max(0,int(cx-r));j<=std::min(63,int(cx+r));j++){
                float nx=(j-cx)/r;
                for(int l=std::max(0,int(cy-r));l<=std::min(63,int(cy+r));l++){
                    float ny=(l-cy)/r,zz=1-nx*nx-ny*ny;
                    if(zz<=0)continue;
                    float nz=std::sqrt(zz),d=40+z+4.7f*nz;
                    if(d<=depth[j][l])continue;
                    depth[j][l]=d;
                    const float key=unit(-.45f*nx-.7f*ny+.55f*nz);
                    const float shine=unit(-.25f*nx-.425f*ny+.87f*nz);
                    float spec=shine*shine;spec*=spec;spec*=spec;spec*=spec;
                    const float rim=unit(1-nz*2);
                    const float back=unit(.64f*nx+.61f*ny-.35f*nz);
                    Color shade=scale(base,.25f+.85f*key+.65f*back+rim);
                    metal.set(j,l,mix(shade,{255,250,226},spec*.95f));
                }
            }
        }
    }
    dissolve(f,metal,fade);
}

struct Polar {
    struct Point {float r,a;};
    Point p[64][64];
    Polar(){
        for(int x=0;x<64;x++)for(int y=0;y<64;y++){
            float u=x-31.5f,v=y-31.5f;
            p[x][y]={std::sqrt(u*u+v*v),std::atan2(v,u)};
        }
    }
};

void facets(Frame& f,float t,float fade,bool flower){
    static const Polar polar;
    Frame art;
    Color palette[96];
    for(int i=0;i<96;i++)
        palette[i]=hsv((flower?291:174)+i*3.75f+32*t,.84f,1);
    const float scaleR=1+.09f*std::cos(3.2f*t);
    for(int x=0;x<64;x++)for(int y=0;y<64;y++){
        auto [radius,angle]=polar.p[x][y];
        float r=radius*scaleR;
        if(flower){
            const float u=angle+.41f*t-.027f*r;
            for(int layer=2;layer>=0;--layer){
                const float n=5+layer*2,theta=n*(u+layer*(t*.18f+.38f));
                const float petal=.5f+.5f*std::cos(theta);
                const float edge=(12+9*layer)*(.51f+.49f*petal)-r;
                if(edge<0)continue;
                const Color c=palette[(int(r*1.6f)+layer*19)%96];
                float vein=unit((petal-.93f)*15);
                float light=unit(1-edge*.6f)+vein*.42f+unit(r*.1f)*.42f;
                art.set(x,y,scale(c,.21f+light));
                if(edge<1.1f)art.add(x,y,{138,76,73});
            }
        }else{
            float k=phase((angle+.29f*t)*6/tau),phi=std::abs(k-.5f)*(tau/6);
            float a=r*std::cos(phi)+6*t,b=r*std::sin(phi);
            // Reflect an oblique lattice into twelve identical sectors.
            float h=std::abs(phase((a+1.6f*b)/15)-.5f);
            float v=std::abs(phase((a-1.6f*b)/15)-.5f);
            float cut=std::abs(h+v-.5f);
            float shine=.25f+.61f*unit(1-v-h)+.7f*unit(1-cut*17);
            Color c=palette[int(r*2+71*(h+v)+24)%96];
            if(cut>.395f)c={255,237,182};
            art.set(x,y,scale(c,shine));
        }
    }
    if(flower){
        glow(art,31.5f,31.5f,7,{255,111,12},1.6f);
        for(int i=0;i<9;i++){
            float a=i*tau/9-1.6f*t;
            dot(art,31.5f+4*std::cos(a),31.5f+4*std::sin(a),{255,240,73},1.9f);
        }
    }
    dissolve(f,art,fade);
}

void lamp(Frame& f,float t,float fade){
    struct Drop {float x,y,r2;};
    Drop drops[7];
    for(int i=0;i<7;i++){
        float r=5+4*random(i+38);
        drops[i]={31.5f+17*std::sin(2.4f*i+.82f*t),
                  31.5f+28*std::cos(i*3.25f+t*(.56f+random(i)*.45f)),r*r};
    }
    Frame target;
    for(int x=1;x<63;x++)for(int y=0;y<64;y++){
        float field=0,gx=0,gy=0;
        for(auto& d:drops){
            float u=x-d.x,v=y-d.y;
            float inv=1/(u*u+v*v+.21f*d.r2);
            float q=d.r2*inv;
            field+=q;gx+=u*q*inv;gy+=v*q*inv;
        }
        if(field<.63f)continue;
        float nx=6*gx/field,ny=6*gy/field;
        float light=unit(.59f-.42f*nx-.5f*ny);
        float edge=unit(1-std::abs(field-1)*2.8f);
        Color hot=mix({255,28,133},{255,132,5},unit(y/53.f+gx));
        Color c=scale(hot,smooth((field-.63f)*2)*(.55f+light*.61f));
        target.set(x,y,mix(c,{255,247,126},edge*light));
        float spec=unit(1-5*((nx+.37f)*(nx+.37f)+(ny+.58f)*(ny+.58f)));
        if(field>1.15f)target.add(x,y,scale({245,203,127},spec*spec));
    }
    dissolve(f,target,fade);
}

void prism(Frame& f,float t,float fade){
    Frame glass;
    const Color silver(136,198,255);
    float hit=31.5f+6*std::sin(2.2f*t);
    const float entry=31.5f-(hit-9)*.58f;
    const float exit=31.5f+(hit-9)*.58f;
    for(int y=9;y<53;y++){
        float l=31.5f-.58f*(y-9);
        for(int x=int(l);x<=63-l;x++){
            float shine=.25f+.49f*unit(1-std::abs(phase((x+.4f*y-17*t)/47.f)-.5f)*14);
            glass.set(x,y,scale({20,96,173},shine));
        }
    }
    stroke(glass,31.5f,9,6.6f,52,silver,1.3f);
    stroke(glass,6.6f,52,56.4f,52,silver);
    stroke(glass,56.4f,52,31.5f,9,silver,1.3f);
    float lit=unit(t*4);
    stroke(glass,0,hit+5,entry*lit,hit+5*(1-lit),{245,254,255},lit*1.6f);
    glow(glass,entry,hit,6,{125,212,255},lit);
    const float span=smooth((t-.18f)*1.5f);
    for(int i=0;i<7;i++){
        const Color color=hsv(277-i*46,.9f,1);
        float yy=hit+(i-3)*1.29f;
        const float u=exit+(i-3)*.74f;
        stroke(glass,entry,hit,u,yy,color,span*1.08f);
        const float edge=yy+(i-3)*5+3*std::sin(1.7f*t);
        for(int j=-1;j<=1;j++){
            stroke(glass,u,yy+j*.6f,u+(63-u)*span,yy+span*(edge-yy)+j*1.2f,color,span*1.25f);
        }
        float p=phase(t*1.45f-i*.14f);
        dot(glass,u+(63-u)*p,yy+p*(edge-yy),{255,240,217},span*1.7f);
    }
    glint(glass,31.5f,9,silver);
    glint(glass,entry,hit,silver,lit);
    dissolve(f,glass,fade);
}

void julia(Frame& f,float t,float fade){
    Frame set;
    Color ink[41];
    for(int k=0;k<40;k++)ink[k]=hsv(186+13*k+23*t,.92f-.013f*k,unit(k*.174f));
    float a=-.77f+.046f*std::sin(t*1.9f),b=.15f+.094f*std::cos(t*3);
    float radius=(1.74f-.89f*std::sin(t*tau/10))/32.f;
    float dx=std::cos(t*.45f)*radius,dy=std::sin(t*.45f)*radius;
    for(int x=0;x<64;x++)for(int y=0;y<32;y++){
        float u=dx*(x-31.5f)-dy*(y-31.5f),v=dy*(x-31.5f)+dx*(y-31.5f);
        int k=0;
        while(k<40&&u*u+v*v<=4){
            float next=u*u-v*v+a;
            v=2*u*v+b;u=next;++k;
        }
        // z and -z have the same orbit after the first iteration.
        set.set(x,y,ink[k]);
        set.set(63-x,63-y,ink[k]);
    }
    dissolve(f,set,fade);
}

void quasar(Frame& f,float t,float fade){
    const float co=std::cos(.315f),si=std::sin(.315f);
    float reach=smooth(t*1.2f);
    for(int side:{-1,1}){
        for(int i=0;i<71;i++){
            const float p=i/70.f,v=side*(8+29*p);
            const float power=fade*unit((reach-p)*12);
            const float angle=p*11-6*t+side;
            const float u=2.2f*p*std::sin(angle);
            const float x=31.5f+u*co+v*si,y=31.5f+v*co-u*si;
            const float width=1.5f+p*3.3f;
            glow(f,x,y,width*1.6f,{12,101,255},power*.27f);
            dot(f,x,y,{156,255,255},power*1.46f);
            for(int j:{-1,1}){
                const float d=width*j*std::cos(angle);
                dot(f,x+d*co,y-d*si,{108,72,255},power);
            }
            if(i==6)glint(f,x,y,{91,201,255},power);
        }
    }
    for(int i=0;i<3;i++){
        float age=phase(t*.57f+i/3.f),r=11.6f+27*age;
        ring(f,31.5f,31.5f,r,r,{111,166,255},fade*(1-age)*reach);
    }
}
} // namespace

void reaction(Frame& f,const Input& input){
    const float t=input.boost_ms*.001f,fade=fx::envelope(t);
    if(fade<=0)return;
    const auto& id=input.id;
    if(id=="clock")dial(f,input,t,fade);
    else if(id=="fireplasma")phoenix(f,t,fade);
    else if(id=="gameoflife")gliders(f,t,fade);
    else if(id=="donut")linkRings(f,t,fade);
    else if(id=="matrixrain")decode(f,t,fade);
    else if(id=="spiral"||id=="colorvortex")facets(f,t,fade,id=="spiral");
    else if(id=="lava")lamp(f,t,fade);
    else if(id=="fireplace")blueFire(f,t,fade);
    else if(id=="rainbow")prism(f,t,fade);
    else if(id=="mandelbrot")julia(f,t,fade);
    else if(id=="eclipse")quasar(f,t,fade);
}
} // namespace cp
