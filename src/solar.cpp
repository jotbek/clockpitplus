#include "solar.hpp"
#include "caption.hpp"
#include "light.hpp"

namespace cp {
namespace {
using namespace fx;
using namespace tour;
constexpr float wideLens=57.f,cx=31.5f,cy=29.5f;

struct Vec {
    float x,y,z;
    Vec operator+(Vec v)const{return {x+v.x,y+v.y,z+v.z};}
    Vec operator-(Vec v)const{return {x-v.x,y-v.y,z-v.z};}
    Vec operator*(float k)const{return {x*k,y*k,z*k};}
    float dot(Vec v)const{return x*v.x+y*v.y+z*v.z;}
    float length()const{return std::sqrt(dot(*this));}
    Vec cross(Vec v)const{return {y*v.z-z*v.y,z*v.x-x*v.z,x*v.y-y*v.x};}
    Vec normalized()const{return *this*(1.f/std::max(.00001f,length()));}
};
Vec radial(float yaw){return {std::sin(yaw),0,std::cos(yaw)};}

struct World {
    const char* name;
    Color tint;
    float orbit,radius,screen,yaw,tilt;
    int turns;
};
// Deliberately compressed distances and radii. All angular periods fit
// one tour, so returning to the orbital map needs no cut or frame reset.
const World bodies[]={
    {"MERCURY",{231,199,164},13,1.05f,17,-1.4f, .04f,4},
    {"VENUS",  {255,181, 57},24,1.50f,20, 1.4f,-.08f,3},
    {"EARTH",  { 37,184,255},35,1.65f,21, 2.8f, .41f,2},
    {"MARS",   {255, 78, 20},45,1.26f,18, .22f, .44f,2},
    {"JUPITER",{255,195,139},59,4.25f,22,-2.3f, .06f,1},
    {"SATURN", {255,217,110},73,3.54f,13, 2.6f,-.48f,1},
    {"URANUS", { 72,255,234},86,2.71f,16, .66f,1.34f,1},
    {"NEPTUNE",{ 55,121,255},99,2.51f,21,-.71f, .49f,1}
};
static_assert(std::size(bodies)==8);
float bearing(int i,float ms){return bodies[i].yaw+tau*bodies[i].turns*(ms/cycle);}
Vec planetAt(int i,float ms){return radial(bearing(i,ms))*bodies[i].orbit;}
struct Shot {Vec target;float yaw,pitch,distance,lens=wideLens;};
Shot visitShot(int i,float ms,float progress){
    if(i<0)return {{},0,tau*.25f,208};
    const auto& b=bodies[i];
    // A longer lens at Saturn keeps both edges of the rings in frame.
    float lens=i==5?145.f:wideLens;
    float scale=lens/b.screen;
    float turn=smooth(progress);
    float pitch=i==5?.29f+.19f*turn:-.42f+.18f*turn;
    return {planetAt(i,ms),bearing(i,ms)+tau*.5f+.55f+.54f*turn,
            pitch,b.radius*std::sqrt(1+scale*scale)*(1.10f-.1f*std::sin(progress*tau*.5f)),lens};
}
struct Camera {
    Vec position,right,up,forward;
    float warp=0,map=0,label=0,visitTime=0,lens=wideLens;
    int planet=-1;
    explicit Camera(float ms){
        Shot shot=visitShot(-1,ms,0);
        if(ms<overview){
            map=1;
        }else{
            int legIndex=ms>=home?8:int(ms-overview)/leg;
            const int duration=legIndex==8?cycle-home:flight;
            float age=ms-overview-legIndex*leg;
            planet=legIndex<8?legIndex:-1;
            visitTime=unit((age-flight)/visit);
            if(age<duration){
                int previous=legIndex-1;
                float u=smooth(age/duration);
                float rise=4*u*(1-u);
                Shot a=visitShot(previous,ms,1),b=visitShot(planet,ms,0);
                Vec gap=b.target-a.target;
                shot.target=a.target+gap*u;
                shot.lens=a.lens+(b.lens-a.lens)*u;
                // Unwrap around a fixed instant. The sign of a long camera
                // turn must not flip halfway through an orbital transfer.
                const float mid=ms-age+duration*.5f;
                const float middle=visitShot(planet,mid,0).yaw-visitShot(previous,mid,1).yaw;
                shot.yaw=a.yaw+(b.yaw-a.yaw-tau*std::round(middle/tau))*u;
                shot.pitch=a.pitch+(b.pitch-a.pitch)*u;
                if(previous>=0 && planet>=0)shot.pitch+=1.02f*rise;
                shot.distance=a.distance*std::pow(b.distance/a.distance,u)+gap.length()*.47f*rise;
                warp=rise;
                map=previous<0?1-smooth(u*2.7f):planet<0?smooth((u-.56f)*2.3f):0;
                label=smooth((u-.65f)*3.f);
            }else{
                shot=visitShot(planet,ms,visitTime);
                label=1-smooth((visitTime-.90f)*10);
            }
        }
        lens=shot.lens;
        Vec eye=radial(shot.yaw)*std::cos(shot.pitch);
        eye.y=std::sin(shot.pitch);
        position=shot.target+eye*shot.distance;
        forward=eye*-1.f;
        right={std::cos(shot.yaw),0,-std::sin(shot.yaw)};
        up=right.cross(forward);
        const float bank=.18f*warp;
        const Vec u=up;
        up=u*std::cos(bank)+right*std::sin(bank);
        right=right*std::cos(bank)-u*std::sin(bank);
    }
    Vec axes(Vec p)const{return {p.dot(right),p.dot(up),p.dot(forward)};}
    Vec local(Vec p)const{return axes(p-position);}
};

float noise(int x,int y,int seed){
    return fx::random((unsigned(x)&255u)+unsigned(y)*512u+unsigned(seed)*99217u);
}
// Seamless bands and craters, sampled once into an equirectangular map.
// Bilinear sampling during playback keeps details attached to each sphere.
struct Surface {
    static constexpr int W=128,H=64;
    std::uint8_t rgb[8][H][W][3]{};
    Surface(){
        for(int p=0;p<8;p++)if(p!=2)for(int y=0;y<H;y++)for(int x=0;x<W;x++){
            float u=(x+.5f)*tau/W,v=(y+.5f)*2.f/H-1;
            float cloud=std::sin(3*u+v*6)+.52f*std::sin(7*u-v*8)+.38f*std::cos(9*u+v*14);
            float stripe=std::sin(31*v+cloud*.8f);
            float detail=std::sin(68*v-2*u+.6f*cloud);
            float grit=noise(x,y,p)-.5f;
            Color c;
            switch(p){
              case 0:{
                float l=.71f+.15f*cloud+.19f*grit;
                for(int j=0;j<62;j++){
                    float a=std::abs(x-W*fx::random(j*41+5));a=std::min(a,W-a);
                    float b=y-H*fx::random(j*127+13);
                    float r=1.6f+5.8f*fx::random(j+81);
                    float dist=(a*a+b*b)/(r*r);
                    if(dist<1.23f)l+=dist>.68f?.32f:std::clamp(.24f*b/r-.21f,-.48f,.1f);
                }
                c=scale({235,209,179},l);break;
              }
              case 1:{
                float k=.50f+.27f*std::sin(19*v+3*cloud)+.12f*detail+.13f*stripe+.12f*grit;
                c=mix({210,65,11},{255,245,156},k);break;
              }
              case 3:{
                float channel=std::abs(v-.11f*std::sin(3*u)-.03f*std::sin(9*u));
                float k=.5f+.37f*cloud+.33f*grit;
                c=mix({135,29,12},{255,136,68},k);
                if(channel<.048f&&std::cos(u+2.55f)>.18f)c=scale(c,.45f);
                if(std::abs(v)>.72f+.08f*cloud)c=mix(c,{255,241,222},.95f);
                break;
              }
              case 4:{
                float band=std::sin(v*24+.45f*cloud)+.36f*stripe+.2f*detail;
                c=mix({169,68,31},{254,239,201},.53f+.42f*band+.08f*grit);
                if(std::abs(v)<.079f)c=mix(c,{255,235,207},.68f);
                break;
              }
              case 5:
                c=mix({195,126,56},{255,238,172},.54f+.28f*stripe+.12f*detail+grit*.08f);break;
              case 6:
                c=mix({22,151,185},{156,255,241},.75f-.48f*std::abs(v)+.10f*stripe);break;
              default:
                c=mix({13,34,181},{32,163,255},.56f+.21f*std::sin(16*v+cloud*.4f)+.12f*detail);
                if(std::sin(37*v+cloud)>.76f && std::cos(2*u-v*6)>.43f)c=mix(c,{204,238,255},.78f);
            }
            auto& target=rgb[p][y][x];
            target[0]=c.r;target[1]=c.g;target[2]=c.b;
        }
    }
    Color sample(int p,float u,float v)const{
        float x=phase(u)*W,y=unit(v)*(H-1);
        int i=int(x)%W,j=int(y),k=(i+1)%W,l=std::min(H-1,j+1);
        auto at=[&](int a,int b){
            const auto& c=rgb[p][b][a];
            return Color(c[0],c[1],c[2]);
        };
        return mix(mix(at(i,j),at(k,j),x-int(x)),mix(at(i,l),at(k,l),x-int(x)),y-j);
    }
};

struct Star {Vec direction;Color color;};
const auto stars=[](){
    std::array<Star,1220> result{};
    for(int i=0;i<int(result.size());i++){
        const float ph=fx::random(i+184)*tau,h=fx::random(i+571)*2-1;
        Vec ray=radial(ph)*std::sqrt(unit(1-h*h));ray.y=h;
        result[i]={ray,i%11?Color(149,198,255):Color(255,176,77)};
    }
    return result;
}();

struct Sky {
    Frame& f;
    const Camera cam;
    const float ms,focus;
    float depth[64][64]{};
    Sky(Frame& pixels,float time):f(pixels),cam(time),ms(time),focus(cam.lens){
        for(auto& row:depth)std::fill_n(row,64,10000.f);
    }
    void background(float punch){
        const float dash=unit(cam.warp+punch);
        int i=0;
        for(auto& star:stars){
            ++i;
            Vec p=cam.axes(star.direction);
            if(p.z<.7f)continue;
            float x=focus*p.x/p.z,y=-focus*p.y/p.z;
            if(std::abs(x)>34 || std::abs(y)>36)continue;
            const float size=.57f+.6f*fx::random(i*83);
            if(dash>.04f)
                stroke(f,cx+x*(1-dash*.14f),cy+y*(1-dash*.14f),cx+x,cy+y,star.color,size*.78f);
            else dot(f,cx+x,cy+y,star.color,size*(1.16f-.55f*cam.map));
            if(i%37==0)glint(f,cx+x,cy+y,star.color,.37f+.26f*dash);
        }
        // Radial parallax from dust near the camera on each transfer.
        if(dash>.05f)for(int j=0;j<56;j++){
            float a=fx::random(17+j)*tau;
            float z=phase(ms/690+j*.618f);
            const float radius=5/(1.03f-z);
            const float x=std::cos(a)*radius,y=std::sin(a)*radius;
            if(radius>48)continue;
            stroke(f,cx+x*.75f,cy+y*.75f,cx+x,cy+y,{82,186,255},z*dash*1.36f);
        }
        if(cam.map>0)for(int i=0;i<8;i++){
            int n=48+27*i;
            for(int j=0;j<n;j++){
                Vec p=cam.local(radial(tau*j/n)*bodies[i].orbit);
                if(p.z>0)dot(f,cx+focus*p.x/p.z,cy-focus*p.y/p.z,
                    {40,104,181},cam.map*(.6f+.25f*(i%2)));
            }
        }
        Vec p=cam.local({});
        if(p.z<=0)return;
        float x=cx+focus*p.x/p.z,y=cy-focus*p.y/p.z;
        if(std::abs(x-cx)>70 || std::abs(y-cy)>70)return;
        float r=std::min(17.f,std::max(3.2f*cam.map,focus*5.5f/p.z));
        glow(f,x,y,r*3.1f,{255,78,5},.64f);
        for(int i=0;i<10;i++){
            float a=tau*(i*.1f+21*ms/cycle);
            float k=r*(1.37f+.23f*std::sin(7*a+tau*83*ms/cycle));
            stroke(f,x,y,x+k*std::cos(a),y+k*std::sin(a),{255,109,8},.9f);
        }
        for(int u=std::max(0,int(x-r-1));u<=std::min(63,int(x+r+1));u++)
            for(int v=std::max(0,int(y-r-1));v<=std::min(63,int(y+r+1));v++){
                float h=((x-u)*(x-u)+(y-v)*(y-v))/(r*r);
                if(h<1){
                    f.set(u,v,mix({255,255,190},{255,132,9},h));
                    depth[v][u]=p.z;
                }
            }
    }
    // Intersect a tilted ring plane with camera rays. Front arcs cover
    // the globe while far arcs pass behind it. The globe casts a shadow.
    void rings(Vec center,Vec axis,Vec sun,float radius,int planet){
        float top=axis.dot(center);
        float extent=radius*(planet==5?2.16f:1.55f);
        if(center.z<extent+.01f || std::abs(top)<.05f*radius)return;
        float x0=cx+focus*center.x/center.z,y0=cy-focus*center.y/center.z;
        float r=(focus+std::max(std::abs(cx-x0),std::abs(cy-y0)))*extent/(center.z-extent)+1;
        for(int y=std::max(0,int(y0-r));y<=std::min(63,int(y0+r));y++)
            for(int x=std::max(0,int(x0-r));x<=std::min(63,int(x0+r));x++){
                Vec ray{(x-cx)/focus,(cy-y)/focus,1};
                float denominator=axis.dot(ray);
                if(std::abs(denominator)<.00001f)continue;
                float z=top/denominator;
                if(z<=0 || z>=depth[y][x])continue;
                Vec pos=(ray*z-center)*(1/radius);
                float d=pos.length();
                if(planet==5 ? (d>2.16f || d<1.24f || (d>1.79f&&d<1.87f)) :
                   (std::abs(d-1.49f)>.038f && std::abs(d-1.35f)>.018f))continue;
                float toward=sun.dot(pos);
                const bool dark=toward<0 && pos.dot(pos)-toward*toward<1;
                Color c=planet==5?mix({190,114,52},{255,244,181},.58f+.4f*std::sin(63*d)):
                                  Color(119,242,255);
                if(d>1.87f || d<1.36f)c=scale(c,.72f);
                if(dark)c=scale(c,.23f);
                f.set(x,y,c);depth[y][x]=z;
            }
    }
    void planet(int i){
        const auto& b=bodies[i];
        Vec where=planetAt(i,ms),center=cam.local(where);
        if(center.z<=b.radius)return;
        float x0=cx+focus*center.x/center.z,y0=cy-focus*center.y/center.z;
        float offset=std::max(std::abs(cx-x0),std::abs(cy-y0));
        float r=(focus+offset)*b.radius/(center.z-b.radius)+.75f;
        const bool ringed=i==5||i==6;
        if(offset>35+r*(ringed?2.5f:1))return;
        if(focus*b.radius/center.z<1.7f){
            if(offset>35)return;
            float scale=cam.map;
            if(i==5)stroke(f,x0-3,y0+1,x0+3,y0-1,b.tint,.92f);
            glow(f,x0,y0,2.4f,b.tint,scale*.86f);
            dot(f,x0,y0,b.tint,2.f+.74f*scale);
            return;
        }
        static const Surface maps;
        Vec sun=cam.axes(where.normalized()*-1);
        Vec horiz=radial(bearing(i,ms)+tau*.5f+(i==6?1.26f:.82f)+tau*.25f);
        Vec axis=cam.axes(horiz*std::sin(b.tilt)+Vec{0,std::cos(b.tilt),0});
        Vec right=center.cross(axis).normalized()*-1;
        Vec front=axis.cross(right);
        const float age=(ms-landing(i)-visit*.5f)*.001f;
        float spin=age*(i==1?-.039f:i==4?.059f:.041f);
        if(i==2)spin+=.055f;
        const Vec eye=(center*-1).normalized();
        const float cutoff=center.dot(center)-b.radius*b.radius;
        const float inv=1/b.radius;
        for(int y=std::max(0,int(y0-r));y<=std::min(63,int(y0+r));y++)
            for(int x=std::max(0,int(x0-r));x<=std::min(63,int(x0+r));x++){
                Vec ray{(x-cx)/focus,(cy-y)/focus,1};
                float a=ray.dot(ray),d=ray.dot(center),disc=d*d-a*cutoff;
                if(disc<=0 || d<=0)continue;
                float z=(d-std::sqrt(disc))/a;
                if(z>=depth[y][x])continue;
                Vec n=(ray*z-center)*inv;
                float lat=.5f-2*std::asin(std::clamp(axis.dot(n),-1.f,1.f))/tau;
                float lon=.5f+std::atan2(n.dot(right),n.dot(front))/tau+spin;
                Color base=i==2?earthTexture(lon,lat,lon+age*.013f):maps.sample(i,lon,lat);
                if(i==4||i==7){
                    const float u=(phase(lon-.015f)-.5f)*(i==4?21.6f:31);
                    const float v=(lat-.605f)*(i==4?22:34);
                    float spot=u*u+v*v;
                    if(spot<1.85f){
                        float swirl=.48f+.28f*std::sin(spot*17+2*std::atan2(u,v)+age*1.63f)+.22f*spot;
                        Color storm=i==4?mix({156,34,11},{254,101,17},swirl):
                                         mix({3,6,89},{4,67,211},swirl);
                        Color rim=i==4?Color(255,221,169):Color(75,176,255);
                        base=mix(storm,rim,smooth((spot-.61f)*1.69f));
                        base=mix(base,maps.sample(i,lon,lat),smooth((spot-1.13f)*1.36f));
                    }
                }
                float lit=n.dot(sun);
                float power=.15f+.93f*std::sqrt(unit(.11f+.9f*lit));
                float edge=unit(1-n.dot(eye)*1.91f);
                Color c=scale(base,power);
                if(i==5 && std::abs(axis.dot(sun))>.0001f){
                    float hit=-axis.dot(n)/axis.dot(sun);
                    float band=(n+sun*hit).length();
                    if(hit>0&&band>1.24f&&band<2.1f)c=scale(c,.57f);
                }
                Color rim=i==2?Color(40,219,255):i==7?Color(67,164,255):b.tint;
                if(i!=0)c=mix(c,rim,edge*(.47f+.35f*unit(lit)));
                depth[y][x]=z;
                f.set(x,y,c);
            }
        if(ringed)rings(center,axis,sun,b.radius,i);
    }

    void satellites(int i){
        const auto& b=bodies[i];
        const Vec home=planetAt(i,ms);
        Vec direction=radial(bearing(i,ms)+tau*.5f+.88f);
        Vec right={direction.z,0,-direction.x};
        int count=i==2?1:i==4?3:1;
        for(int j=0;j<count;j++){
            float a=.001f*(ms-landing(i))*(i==2?.95f:.48f+j*.14f)+1.85f*j;
            float radius=b.radius*(i==2?1.39f:1.28f+.24f*j);
            Vec pos=home+(direction*std::sin(a)+right*std::cos(a))*radius;
            pos.y+=b.radius*(.32f*std::cos(a)+.11f*j);
            Vec pt=cam.local(pos);
            if(pt.z<=.01f)continue;
            float u=cx+focus*pt.x/pt.z,v=cy-focus*pt.y/pt.z;
            float r=focus*b.radius*(i==2?.148f:.057f)/pt.z;
            if(r<.38f || std::abs(u-cx)>40 || std::abs(v-cy)>40)continue;
            for(int y=int(v-r);y<=v+r+1;y++)for(int x=int(u-r);x<=u+r+1;x++){
                if(!Frame::inside(x,y)||depth[y][x]<pt.z)continue;
                float dx=(x-u)/r,dy=(y-v)/r;
                float d=dx*dx+dy*dy;
                if(d>1)continue;
                float lum=unit(.34f-.73f*dx-.2f*dy+.52f*std::sqrt(1-d));
                f.set(x,y,scale({237,226,209},lum));
                depth[y][x]=pt.z;
            }
        }
    }
    void belt(){
        if(cam.map>.3f || cam.planet!=4 || cam.warp<.1f)return;
        for(int j=0;j<330;j++){
            float a=tau*fx::random(j)+ms*.000091f;
            Vec rock=radial(a)*(47+8*fx::random(j+38));
            rock.y=(fx::random(j+57)-.5f)*4.8f;
            Vec p=cam.local(rock);
            if(p.z<=1)continue;
            float u=cx+focus*p.x/p.z,v=cy-focus*p.y/p.z;
            dot(f,u,v,{231,165,99},cam.warp*std::min(1.7f,25/p.z));
        }
    }
    void captionLayer(){
        const int i=cam.planet;
        const float k=i<0?cam.map:cam.label;
        if(k>.01f){
            const auto title=i<0?"SOLAR SYSTEM":bodies[i].name;
            int width=caption::size(title);
            for(int y=55;y<=62;y++)for(int x=30-width/2;x<=34+width/2;x++)
                f.set(x,y,scale(f.get(x,y),1-.91f*k));
            Color color=i<0?Color(255,195,77):mix(bodies[i].tint,{250,251,255},.55f);
            caption::center(f,32,57,title,scale(color,k));
        }
        if(i>=0 && cam.map<.35f){
            for(int j=0;j<8;j++){
                int x=17+4*j;
                Color light=j==i?Color(255,250,203):j<i?bodies[j].tint:Color(61,74,108);
                f.rect(x,53,2,j==i?2:1,light);
            }
        }
    }
};
} // namespace

void solar(Frame& f,const Input& input){
    f.clear();
    Sky sky(f,float(input.ms%tour::cycle));
    const float jump=input.boost_ms*.001f;
    const float punch=fx::smooth(jump*4)*fx::smooth((2.3f-jump)*2.1f);
    sky.background(punch);
    sky.belt();
    for(int i=0;i<8;i++)sky.planet(i);
    if(sky.cam.planet==2 || sky.cam.planet==4)sky.satellites(sky.cam.planet);
    if(punch>0)for(int j=0;j<3;j++){
        float r=fx::phase(j/3.f+jump*.86f);
        fx::ring(f,cx,cy,8+38*r,8+38*r,{53,184,255},punch*.82f*(1-r));
    }
    sky.captionLayer();
}
} // namespace cp
