#include "app.hpp"
#include "clockpit_tunnel.hpp"
#include <cstdio>
#include <cstring>
#include <string_view>

namespace cp {
using namespace std::chrono;
namespace {
const Color ice(105,220,255), gold(255,172,46), mint(49,255,158);
using Text=std::u32string;
Text decode(const std::string& str) {
    Text result;
    for(size_t i=0;i<str.size();) {
        unsigned char c=str[i++];
        char32_t u=c;
        if(c>=128) {
            int n=c>=240 ? 3 : c>=224 ? 2 : 1;
            u=c&((1<<(6-n))-1);
            while(n-->0 && i<str.size()) u=(u<<6)|(str[i++]&63);
        }
        if(u>='a' && u<='z') u-=32;
        auto p=std::u32string_view(U"ąćęłńóśźż").find(u);
        if(p!=Text::npos) u=U"ĄĆĘŁŃÓŚŹŻ"[p];
        result+=u;
    }
    return result;
}
void glyph(Frame&f,int x,int y,char32_t u,Color color,int sz){
    static constexpr std::u32string_view chars=U"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,!?:;-_+/=*<>()\"'#%&@♥ ";
    static constexpr const char *rows[]={
        "EHHVHHH","UHHUHHU","FGGGGGF","UHHHHHU","VGGUGGV","VGGUGGG","FGGNHHF",
        "HHHVHHH","E44444E","72222IC","HIKOKIH","GGGGGGV","HRLLHHH","HPNLJHH",
        "EHHHHHE","UHHUGGG","EHHHLID","UHHUKIH","FGGE11U","V444444","HHHHHHE",
        "HHHHHA4","HHHLLLA","HHA4AHH","HHA4444","V1248GV","EHJLPHE","4C4444E",
        "EH1248V","U11E11U","26AIV22","VGGU11U","EGGUHHE","V112488","EHHEHHE",
        "EHHF11E","0000004","0000048","4444404","EH12404","0400040","0400048",
        "000V000","000000V","004V400","112448G","00V0V00","0LAEAL0","248G842",
        "8421248","2488842","8422248","AA00000","4400000","AAVAVAA","HP248JH",
        "CHIKLID","EHNNNGF","0AVVVE4","0000000"
    };
    static_assert(chars.size()==std::size(rows));
    auto mark=std::u32string_view(U"ĄĆĘŁŃÓŚŹŻ").find(u);
    if(mark!=Text::npos)u=U"ACELNOSZZ"[mark];
    auto p=chars.find(u);
    if(p==Text::npos) p=chars.find('?');
    for(int j=0;j<7;++j) {
        char a=rows[p][j];
        int bits=a<='9'?a-'0':a-'A'+10;
        for(int i=0;i<5;++i)if(bits&(16>>i))f.rect(x+i*sz,y+j*sz,sz,sz,color);
    }
    if(mark==0||mark==2)f.rect(x+3*sz,y+7*sz,sz,sz,color);
    else if(mark==3)f.line(x,y+4*sz,x+3*sz,y+2*sz,color);
    else if(mark!=Text::npos)f.rect(x+2*sz,y-sz,mark==8?sz:sz*2,sz,color);
}
void text(Frame& f,int x,int y,const Text& s,Color c,int sz=1){
    for(auto ch:s) {
        if(x>=64)break;
        if(x+5*sz>0)glyph(f,x,y,ch,c,sz);
        x+=6*sz;
    }
}
void center(Frame&f,int y,const std::string& s,Color c,int sz=1){
    Text t=decode(s);
    text(f,(64-int(t.size())*6*sz+sz)/2,y,t,c,sz);
}
void ticker(Frame&f,const std::string& s,Color c,std::int64_t ms,int y){
    const auto t=decode(s);
    if(t.size()<=5){text(f,(66-int(t.size())*12)/2,y,t,c,2);return;}
    int start=64-int((ms/40)%(64+12*t.size()));
    text(f,start,y,t,c,2);
}
void digits(Frame&f,int x,int y,int n,Color c,int sz,bool shadow){
    constexpr const char *shapes[]={"75557","26227","71747","71717","55711",
                                    "74717","74757","71111","75757","75717"};
    if(shadow) f.rect(x-2,y-2,sz*7+4,sz*5+4,{});
    for(int d=0;d<2;++d)for(int j=0;j<5;++j)for(int k=0;k<3;++k)
        if((shapes[d?n%10:n/10][j]-'0')&(4>>k))
            f.rect(x+(4*d+k)*sz,y+j*sz,sz,sz,c);
}
void clock_face(Frame&f,const Input&in,bool alone){
    if(alone){
        f.clear();
        digits(f,8,7,in.local.tm_hour,Color(45,115,255),4,false);
        digits(f,28,36,in.local.tm_min,mint,4,false);
        for(int j=0;j<60;++j){
            int k=((in.local.tm_sec+60-j)%60*252/60+31)%252;
            const int x=k<63?k:k<126?63:k<189?189-k:0;
            const int y=k<63?0:k<126?k-63:k<189?63:252-k;
            f.rect(std::min(x,62),std::min(y,62),2,2,hsv(38+3*j,.83f,1-j/61.f));
        }
    }else if(in.id=="tunnel"||in.id=="pulsar"||in.id=="spiral"||
             in.id=="eclipse"||in.id=="reef"||in.id=="skyline"){
        digits(f,2,2,in.local.tm_hour,ice,2,true);
        digits(f,48,52,in.local.tm_min,gold,2,true);
    }else{
        f.rect(6,22,52,20,{});
        digits(f,8,24,in.local.tm_hour,ice,3,false);
        digits(f,35,24,in.local.tm_min,gold,3,false);
        f.rect(31,28,2,2,mint);f.rect(31,34,2,2,mint);
    }
}
std::string value(double d,int prec=0) {
    if(!std::isfinite(d))return "--";
    char out[48]; std::snprintf(out,sizeof(out),"%.*f",prec,d);return out;
}
void telemetry(Frame& f,std::int64_t ms,const Metrics&m,const Stats&s){
    const int page=int(ms/4000%9);
    const Color accent=hsv(172+page*34,.78,1);
    const auto rate=[](double kbps) {
        if(!std::isfinite(kbps))return std::string("--");
        if(kbps<999.5)return value(kbps,kbps<9.95?1:0)+"KBPS";
        return value(kbps/1000.,kbps<9950?1:0)+"MBPS";
    };
    const std::string labels[]={"PANEL","CPU","POWER","MEMORY","WI-FI","UPTIME","STORAGE","FRAMES","SYSTEM"};
    const std::string primary[]={value(s.fps),value(m.temp_c,1),value(m.core_v,3),
        value(m.ram_used_mb),value(m.wifi_dbm),value(m.uptime_s/3600.,1),
        value(m.disk_used_gb,1),value(s.frames),value(m.load1,2)};
    const std::string units[]={"FPS","DEG C","V CORE","MIB USED","DBM","HOURS","GIB USED","TOTAL","LOAD 1M"};
    const std::string more[]={value(s.scan_hz)+" HZ",value(m.cpu_pct)+"% CPU","5V INPUT",
        "OF "+value(m.ram_total_mb)+" MIB","RX "+rate(m.rx_kbps),m.ntp?"NTP OK":"NTP --",
        "OF "+value(m.disk_total_gb,m.disk_total_gb<99.95?1:0)+"GIB","PEAK "+value(s.peak_channels),"IP ADDRESS"};
    const std::string extra[]={value(s.render_ms,1)+" MS",value(m.cpu_mhz)+" MHZ","NO SENSOR",
        "APP "+value(m.process_mb,m.process_mb<9.95?1:0)+"MIB","TX "+rate(m.tx_kbps),
        m.throttled.empty()?"FLAGS --":("FLAGS "+m.throttled),
        value(m.disk_total_gb-m.disk_used_gb,1)+" FREE","REP "+value(s.skipped),m.ip.empty()?"--":m.ip};
    // Ten 5x7 glyphs fit. Pause at both ends of a long IP, flag or counter.
    const auto line=[&](int y,const std::string& str,Color color){
        if(str.size()<=10){center(f,y,str,color);return;}
        const int overflow=int(str.size())*6-1-60;
        const int progress=std::clamp(int(ms%4000)-500,0,3000);
        text(f,2-overflow*progress/3000,y,decode(str),color);
    };
    f.clear(); center(f,2,labels[page],accent);
    f.rect(3,12,58,1,scale(accent,.28f));
    if(primary[page].size()<=5)center(f,16,primary[page],{230,246,255},2);
    else line(16,primary[page],{230,246,255});
    center(f,33,units[page],accent);
    line(43,more[page],mint);line(52,extra[page],gold);
    for(int i=0;i<9;++i)f.rect(1+i*7,62,6,2,i==page?accent:scale(accent,.18f));
}
void scene(Frame&f,const Input&in,const Metrics&m,const Stats&s,const std::string&url,bool overlay) {
    f.clear();
    const auto &id=in.id;
    if(id=="clock"){clock_face(f,in,true);return;}
    if(id=="telemetry"){telemetry(f,in.ms,m,s);return;}
    if(id=="networkaddress"){
        center(f,5,"CLOCKPIT+",ice);
        ticker(f,url.empty()?m.ip:url,mint,in.ms,23);
        center(f,51,m.ip.empty()?"OFFLINE":"WI-FI",gold);return;
    }
    if(id=="tunnel"){
        static clockpit::Tunnel tunnel;
        tunnel.scene(int(in.ms%clockpit::period),in.boost_ms<0?4000:std::min(4000,in.boost_ms));
        f.data=tunnel.frame;
    }else if(id=="aurora"||id=="terrain")showcase(f,in);
    else if(id=="eclipse")eclipse(f,in);
    else if(id=="reef")reef(f,in);
    else if(id=="skyline")skyline(f,in);
    else{
        effects(f,in);
        motion(f,in);
    }
    if(overlay) clock_face(f,in,false);
}
Frame rotate(const Frame& f,int degrees){
    if(!degrees)return f;
    Frame out;
    for(int x=0;x<64;++x)for(int y=0;y<64;++y){
        auto c=f.get(x,y);
        if(degrees==90)out.set(63-y,x,c);
        else if(degrees==180)out.set(63-x,63-y,c);
        else out.set(y,63-x,c);
    }
    return out;
}
}
std::string rgb_bytes(const Frame& f){
    std::string bytes(12288,'\0');
    for(int y=0;y<64;++y)for(int x=0;x<64;++x)
        std::memcpy(&bytes[3*(y*64+x)],f.data.data()+Frame::offset(x,y),3);
    return bytes;
}
void make_thumbs(App& a) {
    for(auto &m:modules) {
        Frame f; Input in;in.id=m.id;in.reset=true;in.ms=2700;
        in.local.tm_hour=14;in.local.tm_min=38;in.local.tm_sec=20;
        if(in.id=="networkaddress")in.ms=2600;
        if(in.id=="maze")in.ms=17500;
        if(in.id=="bounce")in.ms=3350;
        if(in.id=="reef")in.ms=3000;
        if(in.id=="skyline")in.ms=900;
        if(in.id=="telemetry")in.ms=5000;
        if(in.id=="daycycle")in.local.tm_hour=17;
        scene(f,in,a.metrics,a.stats,a.url,false);
        a.thumbs.emplace(m.id,rgb_bytes(f));
    }
}
void App::plan(){next_slide=Time::now()+seconds(settings.slideshow);}
void App::choose(const std::string& id){
    settings.id=id;settings.paused=false;settings.power=true;
    clip.reset();++generation;trigger=0;plan();
}
void App::step(int direction,bool automatic){
    std::vector<std::string> ids;
    if(automatic) ids=settings.playlist;
    if(ids.empty())for(auto &m:modules)
        if(!automatic || std::string_view(m.group)!="device")ids.push_back(m.id);
    auto it=std::find(ids.begin(),ids.end(),settings.id);
    int n=int(ids.size());
    int at=it==ids.end()?(direction>0?-1:0):int(it-ids.begin());
    choose(ids[(at+n+direction)%n]);
}
Frame Renderer::render(Time::time_point now) {
    std::unique_lock<std::mutex> g(app.guard);
    if(app.clip && app.clip->remaining(now)==0){app.clip.reset();app.plan();}
    if(!app.clip && app.settings.slideshow && app.settings.power && !app.settings.paused &&
       now>=app.next_slide)app.step(1,true);
    auto cfg=app.settings;
    auto clip=app.clip;
    const bool reset=generation!=app.generation;
    bool pulse=trigger!=app.trigger && app.trigger;
    generation=app.generation; trigger=app.trigger;
    Metrics metrics=app.metrics;
    Stats stats=app.stats;
    g.unlock();
    if(reset){elapsed=0;activated=-1;}
    else if(!clip && !was_studio && !cfg.paused && cfg.power)
        elapsed+=duration<double,std::milli>(now-last).count()*cfg.speed;
    last=now;
    if(pulse)activated=elapsed;
    if(reset || (!cfg.paused && cfg.power && !clip) || (was_studio && !clip)){
        Input in;in.id=cfg.id;in.ms=std::int64_t(elapsed);in.reset=reset;
        auto t=std::time(nullptr);localtime_r(&t,&in.local);
        if(activated>=0){
            auto age=std::int64_t(elapsed-activated);
            if(cfg.id=="tunnel" && age<4000)in.boost_ms=int(age);
            if(cfg.id=="pulsar")in.boost_ms=int(age%16000);
        }
        scene(raw,in,metrics,stats,app.url,cfg.overlay);
    }
    was_studio=bool(clip);
    Frame out=raw;
    if(clip){
        const auto ms=std::max<std::int64_t>(0,duration_cast<milliseconds>(now-clip->start).count());
        if(clip->frames.empty()){out.clear();ticker(out,clip->text,clip->color,ms,25);}
        else out=clip->frames[(ms/clip->delay_ms)%clip->frames.size()];
    }
    out=rotate(out,cfg.rotation);
    if(!cfg.power)out.clear();
    g.lock();app.preview=out;g.unlock();
    outputBrightness=app.hardware_pwm?cfg.brightness:255;
    if(!app.hardware_pwm && cfg.brightness!=255)
        for(auto &v:out.data)v=std::uint8_t((v*cfg.brightness+127)/255);
    return out;
}
}
