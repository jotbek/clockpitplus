#include "light.hpp"
#include <initializer_list>

namespace cp {
namespace {
using namespace fx;

struct Geo {int lon,lat;};
struct Atlas {
    static constexpr int W=256,H=128;
    std::uint8_t land[H][W]{},cloud[H][W]{};
    struct Point {float lon,lit,edge,spec;int y;};
    Point view[64][64]{};
    enum {ocean,forest,desert,ice,coast};

    // Hand-drawn silhouettes in longitude/latitude. Rasterize the atlas once
    // and wrap texture coordinates at the antimeridian on every rotation.
    void shape(std::initializer_list<Geo> polygon,int value=forest){
        for(int y=0;y<H;y++){
            float lat=90-180*(y+.5f)/H;
            auto p=*(polygon.end()-1);
            std::array<int,64> cuts{};
            int count=0;
            for(auto q:polygon){
                if((q.lat>lat)!=(p.lat>lat)){
                    float lon=p.lon+(lat-p.lat)*(q.lon-p.lon)/(q.lat-p.lat);
                    cuts.at(count++)=std::clamp(int((lon+180)*W/360+.5f),0,W);
                }
                p=q;
            }
            std::sort(cuts.begin(),cuts.begin()+count);
            for(int j=1;j<count;j+=2)
                for(int x=cuts[j-1];x<cuts[j];x++)land[y][x]=value;
        }
    }

    Atlas(){
        shape({{-169,65},{-164,70},{-141,70},{-127,70},{-115,73},{-95,74},
               {-85,67},{-95,62},{-81,53},{-79,63},{-69,59},{-53,49},{-68,46},
               {-75,39},{-80,32},{-80,25},{-85,30},{-93,29},{-96,24},{-93,18},
               {-86,21},{-83,13},{-76,8},{-81,7},{-91,14},{-103,19},{-111,26},
               {-117,32},{-124,39},{-125,49},{-139,58},{-152,60},{-166,55},{-158,60}});
        shape({{-81,75},{-65,82},{-20,83},{-13,74},{-23,68},{-42,60},{-54,66},{-58,76}});
        shape({{-82,8},{-71,12},{-61,10},{-49,1},{-35,-7},{-39,-18},{-47,-27},
               {-58,-35},{-67,-55},{-75,-52},{-73,-32},{-80,-14},{-77,-8}});
        shape({{-17,15},{-13,26},{-6,36},{11,37},{13,33},{21,32},{31,31},
               {36,22},{43,12},{51,12},{48,4},{41,-3},{40,-17},{34,-24},
               {29,-33},{18,-35},{12,-21},{11,-8},{8,4},{-6,5},{-12,9}});
        shape({{-11,25},{-4,33},{29,30},{34,21},{38,12},{24,13},{10,16},{-13,17}},desert);
        shape({{-9,37},{-10,44},{-3,44},{-6,48},{8,55},{14,54},{11,57},{5,60},
               {15,68},{30,71},{45,67},{63,68},{74,73},{98,77},{108,74},{124,73},{141,72},
               {164,68},{180,66},{180,61},{157,60},{160,53},{147,59},{139,53},{130,43},
               {127,36},{122,39},{122,29},{117,23},{107,20},{105,10},{100,11},{102,2},
               {98,9},{94,20},{88,22},{82,14},{77,7},{70,20},{64,25},{56,26},{57,21},
               {47,14},{41,13},{34,29},{36,36},{26,36},{25,40},{17,44},{17,39},{11,43},
               {7,43},{0,42},{-4,36}});
        shape({{36,34},{47,32},{55,22},{48,15},{43,15},{38,23}},desert);
        shape({{-7,50},{-7,59},{-1,58},{2,52}});
        shape({{25,42},{33,47},{41,45},{39,41}},ocean);
        shape({{48,47},{52,45},{53,36},{48,38}},ocean);
        shape({{131,31},{138,36},{142,44},{145,42},{141,35}});
        shape({{96,5},{104,1},{115,-7},{126,-8},{120,-10},{105,-7}});
        shape({{110,2},{117,6},{120,-4},{113,-4}});
        shape({{132,-2},{143,-3},{150,-9},{138,-7}});
        shape({{114,-21},{129,-15},{132,-12},{139,-17},{143,-10},{153,-25},{150,-35},
               {144,-39},{132,-33},{121,-34},{114,-30}});
        shape({{120,-24},{132,-18},{145,-24},{138,-32},{121,-30}},desert);
        shape({{166,-46},{174,-40},{177,-36},{177,-41},{169,-47}});
        shape({{44,-24},{46,-15},{51,-12},{48,-24}});
        shape({{180,-70},{142,-66},{110,-67},{72,-72},{30,-70},{0,-71},{-33,-74},
               {-64,-62},{-78,-72},{-126,-74},{-180,-70},{-180,-90},{180,-90}},ice);
        for(int y=0;y<H;y++)for(int x=0;x<W;x++){
            auto& cell=land[y][x];
            if(y<5 || (cell&&y<13))cell=ice;
            if(cell==forest&&y>0&&y+1<H&&(!land[y][(x+1)%W]||!land[y][(x+W-1)%W]||
                !land[y+1][x]||!land[y-1][x]))cell=coast;
            float a=x*tau/W,b=y*tau/H;
            float lat=b+std::sin(a*4+b*3)*.17f+std::sin(7*a-5*b)*.084f;
            float v=std::sin(13*lat+2*a)+.63f*std::cos(8*a-7*lat)+.36f*std::sin(18*a+14*b);
            cloud[y][x]=std::uint8_t(176*unit((v-.83f)*1.47f));
        }
        for(int x=0;x<64;x++)for(int y=0;y<64;y++){
            float u=(x-31.5f)/23.7f,v=(31.5f-y)/23.7f;
            float rr=u*u+v*v;
            auto& s=view[x][y];
            if(rr>1){s.y=-1;s.edge=unit(1-(rr-1)*3.65f);continue;}
            float z=std::sqrt(1-rr);
            float a=u*.95106f-v*.30902f,b=v*.95106f+u*.30902f;
            float lat=.97437f*b+.22495f*z;
            s.lon=std::atan2(a,.97437f*z-.22495f*b)/tau+.5f;
            s.y=std::clamp(int(H*(.5f-2*std::asin(std::clamp(lat,-1.f,1.f))/tau)),0,H-1);
            s.lit=-.817f*u+.38f*v+.432f*z;
            s.edge=unit(1-2.27f*z);
            float spec=unit(-.486f*u+.227f*v+.843f*z);
            for(int i=0;i<6;i++)spec*=spec;
            s.spec=spec;
        }
    }
};

const Atlas& earthAtlas(){
    static const Atlas earth;
    return earth;
}

Color surface(const Atlas& a,float longitude,int y,float clouds){
    const Color colors[]={{7,90,246},{33,197,97},{232,175,79},{196,243,255},{96,222,102}};
    float u=Atlas::W*phase(longitude);
    int i=int(u)%Atlas::W,j=(i+1)%Atlas::W;
    Color base=mix(colors[a.land[y][i]],colors[a.land[y][j]],u-int(u));
    float dx=Atlas::W*phase(clouds);
    int l=int(dx)%Atlas::W;
    float mist=a.cloud[y][l]+(dx-int(dx))*(a.cloud[y][(l+1)%Atlas::W]-a.cloud[y][l]);
    return mix(base,{231,251,255},mist/255);
}

void globe(Frame& f,const Atlas& a,float turns){
    for(int x=0;x<64;x++)for(int y=0;y<64;y++){
        const auto& p=a.view[x][y];
        if(p.y<0){
            if(p.edge>0)f.add(x,y,scale({20,147,255},p.edge*p.edge));
            continue;
        }
        float u=Atlas::W*phase(p.lon+turns);
        int tile=a.land[p.y][int(u)%Atlas::W];
        float sunlight=smooth((p.lit+.16f)*2.1f);
        Color base=surface(a,p.lon+turns,p.y,p.lon+turns*1.25f);
        Color shaded=scale(base,.13f+(.59f+.38f*unit(p.lit))*sunlight);
        if(!tile)shaded=mix(shaded,{73,222,255},p.spec*.84f);
        f.set(x,y,mix(shaded,{80,217,255},p.edge*(.36f+.59f*sunlight)));
    }
    // Project the night lights separately. A texture lookup can skip over
    // an entire city near the limb of a 47-pixel globe.
    constexpr Geo cities[]={{-123,48},{-118,34},{-96,30},{-74,41},{-83,41},{-99,19},
        {-46,-24},{-58,-34},{-75,5},{-71,-33},{0,51},{-4,40},{2,49},{12,42},{17,52},
        {30,31},{38,55},{28,41},{4,7},{29,-26},{74,19},{90,24},{102,14},{55,25},
        {116,40},{114,23},{121,31},{139,35},{151,-34},{106,-7},{77,29},{127,37}};
    for(auto city:cities){
        float lon=tau*(city.lon/360.f-turns),lat=tau*city.lat/360;
        float h=std::cos(lat)*std::cos(lon),s=std::sin(lat);
        float x=std::cos(lat)*std::sin(lon),y=.97437f*s-.22495f*h,z=.22495f*s+.97437f*h;
        if(z<=0)continue;
        float u=.95106f*x+.30902f*y,v=.95106f*y-.30902f*x;
        float k=unit((.14f+.817f*u-.38f*v-.432f*z)*4)*unit(6*z);
        dot(f,31.5f+23.7f*u,31.5f-23.7f*v,{255,154,32},1.88f*k);
    }
}

void moon(Frame& f,float a){
    const float cx=31.5f+28*std::cos(a),cy=31.5f+10*std::cos(a)+17*std::sin(a);
    for(int x=std::max(0,int(cx-4));x<=std::min(63,int(cx+4));x++)
        for(int y=std::max(0,int(cy-4));y<=std::min(63,int(cy+4));y++){
            float u=(x-cx)/3.45f,v=(y-cy)/3.45f,r=u*u+v*v;
            if(r>1)continue;
            float key=unit(.25f-.65f*u-.4f*v+.56f*std::sqrt(1-r));
            if((u+.3f)*(u+.3f)+(v-.1f)*(v-.1f)<.084f)key*=.65f;
            f.set(x,y,scale({255,242,217},key));
        }
}

struct Pose {float x,y,z;};
Pose flight(float age){
    if(age<1){
        float p=1-age;
        return {4.2f+9*p*p,38.7f+31*p,.1f};
    }
    const float a=tau*(.5f+(age-1)/2.92f);
    const float exit=smooth((age-4.1f)*1.3f);
    return {31.5f+27.3f*std::cos(a)+18*exit,
            31.5f+11.5f*std::sin(a)-7.2f*std::cos(a)-32*exit,-std::sin(a)};
}
void rocket(Frame& f,float t,bool front){
    const float k=envelope(t);
    if(k<=0)return;
    for(int j=63;j>0;j--){
        auto p=flight(t-.014f*j);
        if((p.z>=0)!=front)continue;
        float q=j/64.f;
        Color c=mix({255,205,65},{230,27,5},unit(2*q));
        dot(f,p.x,p.y,c,k*(1-q)*1.25f);
        if(j<11)glow(f,p.x,p.y,2.1f,c,.24f*k);
    }
    auto p=flight(t);
    if((p.z>=0)!=front)return;
    auto q=flight(t+.012f);
    float dx=q.x-p.x,dy=q.y-p.y,n=std::sqrt(dx*dx+dy*dy);
    dx/=n;dy/=n;
    for(int i=-4;i<=5;i++){
        float x=p.x+i*dx,y=p.y+i*dy;
        const Color paint=i>=3?Color(255,66,34):Color(221,238,255);
        float w=i>=3?.45f*(5-i):1.24f;
        stroke(f,x-dy*w,y+dx*w,x+dy*w,y-dx*w,paint,k*1.5f);
        if(i<-1)for(int j:{-1,1})
            dot(f,x-j*dy*(1-i*.42f),y+j*dx*(1-i*.42f),{255,57,15},2*k);
    }
    f.disc(int(p.x+dx+.5f),int(p.y+dy+.5f),1,{15,58,139});
    dot(f,p.x+dx,p.y+dy,{36,242,255},1.6f*k);
}
} // namespace

Color earthTexture(float longitude,float latitude,float clouds){
    return surface(earthAtlas(),longitude,std::clamp(int(latitude*Atlas::H),0,Atlas::H-1),clouds);
}

void planet(Frame& f,const Input& input){
    const float turns=float(input.ms%104000)/26000-.085f;
    const float t=float(input.ms%24000)*fx::tau/24000;
    const float a=t*3+1.62f;
    float age=input.boost_ms*.001f;
    f.clear();
    for(int i=1;i<100;i++){
        float x=63*fx::random(i),y=63*fx::random(i+173);
        auto c=i%4?Color(158,194,255):Color(255,158,78);
        float k=.8f+.44f*std::sin(t*(3+i%6)+i);
        if(i%21==0)fx::glint(f,x,y,c,k*.57f);
        else fx::dot(f,x,y,c,k);
    }
    if(std::sin(a)<0)moon(f,a);
    rocket(f,age,false);
    globe(f,earthAtlas(),turns);
    if(std::sin(a)>=0)moon(f,a);
    rocket(f,age,true);
}
} // namespace cp
