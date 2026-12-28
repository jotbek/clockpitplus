#include "atlas_land.hpp"
#include "light.hpp"

// A self-contained, north-up travel map. The phone can take over at any
// time. No tiles, search service or network are needed for this tour.
namespace cp {
namespace {
using namespace fx;
constexpr float rad=tau/360;
struct City {const char* name;float lon,lat;};
constexpr City ports[]={
    {"WARSAW",21.01f,52.23f},{"PARIS",2.35f,48.86f},{"NEW YORK",-74.01f,40.71f},
    {"RIO",-43.17f,-22.91f},{"CAPE TOWN",18.42f,-33.92f},{"CAIRO",31.24f,30.04f},
    {"DUBAI",55.27f,25.20f},{"SINGAPORE",103.85f,1.29f},{"SYDNEY",151.21f,-33.87f},
    {"TOKYO",139.69f,35.68f},{"HONOLULU",-157.86f,21.31f},{"SEATTLE",-122.33f,47.61f},
    {"REYKJAVIK",-21.94f,64.15f},{"ROME",12.49f,41.90f}
};
struct Countries {
    std::array<unsigned char,land::width*land::height> cells{};
    Countries(){
        std::size_t n=0;
        for(auto run:land::runs){
            std::fill_n(cells.begin()+n,run>>8,run&255);
            n+=run>>8;
        }
    }
    int at(int x,int y)const{
        return cells[y*land::width+(x+land::width)%land::width];
    }
};

float wrap(float lon){return lon-360*std::floor((lon+180)/360);}
float north(float lat){return std::asinh(std::tan(lat*rad))/rad;}
struct Spot {float x,y;};
Spot globe(City city){return {city.lon,north(city.lat)};}
struct Track {
    float x,y,z;
    static Track from(City city){
        float c=std::cos(city.lat*rad);
        return {std::cos(city.lon*rad)*c,std::sin(city.lon*rad)*c,std::sin(city.lat*rad)};
    }
};
struct Route {
    Track from,to;
    float angle;
    Route(City a,City b):from(Track::from(a)),to(Track::from(b)),
        angle(std::acos(std::clamp(from.x*to.x+from.y*to.y+from.z*to.z,-1.f,1.f))){}
    Spot at(float t)const{
        float a=std::sin((1-t)*angle),b=std::sin(t*angle);
        float x=from.x*a+to.x*b,y=from.y*a+to.y*b,z=from.z*a+to.z*b;
        return {std::atan2(y,x)/rad,std::asinh(z/std::sqrt(x*x+y*y))/rad};
    }
};

struct Camera {
    Spot center;
    float scale;
    Spot project(Spot p)const{
        return {31.5f+wrap(p.x-center.x)/scale,29.5f+(center.y-p.y)/scale};
    }
};
void geography(Frame& f,Camera cam){
    static const Countries atlas;
    static const Color shades[]={{54,153,119},{32,130,113},{22,112,108},{72,165,104},
                                 {132,166,92},{40,122,98},{112,167,108}};
    // Lookup tables take the inverse Mercator and longitude wrap out of
    // the inner loop. Borders are shaded on their land side.
    int columns[66];
    for(int x=0;x<66;++x)
        columns[x]=std::clamp(int((180+wrap(cam.center.x+(x-32.5f)*cam.scale))*4),0,land::width-1);
    int rows[57];
    for(int y=0;y<57;++y){
        float lat=std::atan(std::sinh((cam.center.y+(30.5f-y)*cam.scale)*rad))/rad;
        rows[y]=std::clamp(int((90-lat)*4),0,land::height-1);
    }
    for(int y=0;y<55;y++)for(int x=0;x<64;x++){
        int col=columns[x+1],row=rows[y+1];
        int here=atlas.at(col,row),above=atlas.at(col,rows[y]),left=atlas.at(columns[x],row);
        Color c;
        if(!here){
            bool coast=left||above||atlas.at(columns[x+2],row)||atlas.at(col,rows[y+2]);
            c=coast?Color{23,140,214}:Color{6,34,86};
        }else{
            c=shades[here%std::size(shades)];
            float lat=std::abs(row-360)*.25f;
            if(lat>59)c=mix(c,{161,221,233},(lat-59)/18);
            if(!above||!left)c={113,230,177};
            else if(here!=left||here!=above)c=scale(c,.48f);
        }
        f.set(x,y,c);
    }
}

void plane(Frame& f,Spot p,float angle){
    float co=std::cos(angle),si=std::sin(angle);
    // Inverse mapping keeps the cabin and swept wings solid at a turn.
    for(int dy=-6;dy<=6;++dy)for(int dx=-6;dx<=6;++dx){
        float u=dx*co+dy*si,v=std::abs(dy*co-dx*si);
        bool cabin=std::abs(u)<5 && v<1.12f;
        bool wing=v<5 && u<2-.66f*v && u>-.9f-.37f*v;
        bool tail=u< -2.6f && u> -4.7f && v<2.4f;
        if(!cabin&&!wing&&!tail)continue;
        int x=int(std::lround(p.x))+dx,y=int(std::lround(p.y))+dy;
        f.set(x,y,tail?Color{255,89,42}:wing&&!cabin?Color{255,196,44}:Color{255,255,234});
    }
}
} // namespace

const char* atlasTour(Frame& f,const Input& in){
    constexpr int leg=13000;
    int index=int((in.ms/leg)%std::size(ports));
    auto now=ports[index],next=ports[(index+1)%std::size(ports)];
    const float t=float(in.ms%leg)*.001f;
    const float radar=in.boost_ms>=0?envelope(in.boost_ms*.001f):0;
    const float travel=smooth((t-4)/8.6f);
    const float lifted=smooth((t-3.65f)/2.75f)*smooth((12.9f-t)/2.75f);
    Route path(now,next);
    const float span=std::max(2.35f,path.angle/(25*rad));
    Camera cam{path.at(travel),1.2f+(span-1.2f)*lifted+radar*2.15f};
    geography(f,cam);
    if(radar>0){
        const float phase=in.boost_ms*.001f;
        for(int i=0;i<3;i++){
            float r=std::fmod(phase*10+i*12,36.f);
            ring(f,31.5f,29.5f,r,r,{56,255,144},radar*(1-r/42));
        }
        for(const auto& port:ports){
            Spot city=cam.project(globe(port));
            glint(f,city.x,city.y,{255,191,49},radar);
        }
        for(int i=0;i<10;i++){
            float a=phase*2.7f-.024f*i;
            stroke(f,31.5f,29.5f,31.5f+39*std::cos(a),29.5f+39*std::sin(a),
                   {72,255,180},radar*.36f*(1-.09f*i));
        }
    }
    const Color marker{255,66,33},gold{255,186,32};
    if(t>=3.65f && t<12.9f){
        for(int i=0;i<=100;i++){
            float u=i*.01f;
            if(u>travel && (i%9)>=4)continue;
            Spot pt=cam.project(path.at(u));
            dot(f,pt.x,pt.y,u<travel?gold:Color{255,248,206},1.7f*lifted);
        }
        for(City port:{now,next}){
            auto p=cam.project(globe(port));
            f.disc(int(std::lround(p.x)),int(std::lround(p.y)),2,marker);
        }
        auto ahead=cam.project(path.at(travel+.012f));
        plane(f,{31.5f,29.5f},std::atan2(ahead.y-29.5f,ahead.x-31.5f));
    }else{
        float pulse=phase(t*.72f);
        ring(f,32,30,4+pulse*10,4+pulse*10,gold,1-pulse);
        for(int i=0;i<5;i++)f.line(32-i,30-i,32+i,30-i,marker);
        f.disc(32,23,5,marker);f.disc(32,23,2,{255,250,195});
    }
    f.rect(0,54,64,10,{});
    f.line(0,54,63,54,{24,69,106});
    f.line(0,54,int(t*63/13),54,gold);
    return t<3.65f?now.name:next.name;
}
} // namespace cp
