#include "app.hpp"
#include "brightness.hpp"
#include "clockpit_tunnel.hpp"
#include "light.hpp"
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
void vitals(Frame& f,float t,const Metrics& m,const Stats& s) {
    Frame gauges;
    const double ram=m.ram_total_mb>0?100*m.ram_used_mb/m.ram_total_mb:NAN;
    const double readings[]={m.cpu_pct,ram,s.fps};
    const std::string labels[]={"CPU","RAM","FPS"};
    const Color colors[]={mint,ice,gold};
    for(int i=0;i<3;i++){
        const int cy=10+i*21;
        const std::string reading=value(readings[i])+(i<2?"%":"");
        text(gauges,26,cy-8,decode(labels[i]),colors[i]);
        text(gauges,26,cy+1,decode(reading),{224,239,255});
        float amount=std::isfinite(readings[i])?fx::unit(readings[i]/(i==2?50:100)):0;
        amount*=fx::smooth((t-.16f*i)*1.25f);
        for(int p=0;p<56;p++){
            float a=(p/55.f-.5f)*5.15f;
            float x=std::sin(a),y=-std::cos(a);
            bool on=p<56*amount;
            fx::dot(gauges,11+9*x,cy+9*y,colors[i],on?1.18f:.21f);
            fx::dot(gauges,11+8*x,cy+8*y,colors[i],on?.92f:.12f);
        }
        if(std::isfinite(readings[i])){
            float a=(amount-.5f)*5.15f;
            fx::stroke(gauges,11,cy,11+6*std::sin(a),cy-6*std::cos(a),colors[i],1.2f);
            fx::glow(gauges,11,cy,2.1f,colors[i]);
        }
    }
    fx::dissolve(f,gauges,fx::envelope(t));
}
void beacon(Frame& f,float t,const Metrics& m) {
    Frame radio;
    const Color tint=std::isfinite(m.wifi_dbm)?mint:gold;
    const float sweep=t*2.7f;
    for(int i=0;i<3;i++)fx::ring(radio,31.5f,24,7+i*8,7+i*8,tint,.38f);
    for(int i=0;i<30;i++){
        float a=sweep-i*.032f;
        fx::stroke(radio,31.5f,24,31.5f+23*std::cos(a),24+23*std::sin(a),tint,
                   i?.16f*(1-i/30.f):1.4f);
    }
    for(int i=0;i<3;i++){
        float p=fx::phase(t*.76f+i/3.f);
        fx::ring(radio,31.5f,24,25*p,25*p,ice,1.3f*(1-p));
    }
    for(int j:{-1,1}){
        fx::stroke(radio,31.5f,23,31.5f+j*5.5f,38,{207,245,255},1.42f);
        fx::stroke(radio,31.5f-j*2.5f,30,31.5f+j*4,35,{207,245,255});
    }
    fx::glint(radio,31.5f,23,gold,1.45f);
    center(radio,53,value(m.wifi_dbm)+" DBM",tint);
    fx::dissolve(f,radio,fx::envelope(t));
}
void scene(Frame&f,const Input&in,const Metrics&m,const Stats&s,const std::string&url) {
    f.clear();
    const auto &id=in.id;
    if(id=="clock")return;
    if(id=="telemetry"){
        telemetry(f,in.ms,m,s);
        if(in.boost_ms>=0)vitals(f,in.boost_ms*.001f,m,s);
        return;
    }
    if(id=="networkaddress"){
        center(f,5,"CLOCKPIT+",ice);
        ticker(f,url.empty()?m.ip:url,mint,in.ms,23);
        center(f,51,m.ip.empty()?"OFFLINE":"WI-FI",gold);
        if(in.boost_ms>=0)beacon(f,in.boost_ms*.001f,m);
        return;
    }
    if(id=="tunnel"){
        static clockpit::Tunnel tunnel;
        tunnel.scene(int(in.ms%clockpit::period),in.boost_ms<0?4000:std::min(4000,in.boost_ms));
        f.data=tunnel.frame;
    }else if(id=="aurora")center(f,56,atlasTour(f,in),ice);
    else if(id=="terrain")showcase(f,in);
    else if(id=="eclipse")eclipse(f,in);
    else if(id=="reef")reef(f,in);
    else if(id=="skyline")skyline(f,in);
    else if(id=="santree")christmas(f,in);
    else if(id=="koi")koi(f,in);
    else if(id=="planet")planet(f,in);
    else if(id=="clockwork")aquarium(f,in);
    else if(id=="butterfly")butterfly(f,in);
    else if(id=="lighthouse")lighthouse(f,in);
    else if(id=="solar")solar(f,in);
    else if(id=="rush")rush(f,in);
    else if(id=="dragon")dragon(f,in);
    else if(id=="express")express(f,in);
    else if(id=="reactor")reactor(f,in);
    else if(id=="pinball")pinball(f,in);
    else{
        effects(f,in);
        motion(f,in);
    }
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
        in.local.tm_wday=1;in.local.tm_mday=28;in.local.tm_mon=11;
        if(in.id=="networkaddress")in.ms=2600;
        if(in.id=="maze")in.ms=17500;
        if(in.id=="bounce")in.ms=3350;
        if(in.id=="reef")in.ms=3000;
        if(in.id=="skyline")in.ms=900;
        if(in.id=="lighthouse")in.ms=0;
        if(in.id=="clockwork")in.ms=450;
        if(in.id=="solar")in.ms=tour::landing(5)+2300;
        if(in.id=="telemetry")in.ms=5000;
        if(in.id=="daycycle")in.local.tm_hour=17;
        scene(f,in,a.metrics,a.stats,a.url);
        if(in.id=="clock")drawClock(f,in.local,in.id,ClockStyle{});
        a.thumbs.emplace(m.id,rgb_bytes(f));
    }
}
void App::plan(){next_slide=Time::now()+seconds(settings.slideshow);}
void App::choose(const std::string& id){
    player.stop();
    atlas.clear();
    settings.id=id;settings.paused=false;settings.power=true;
    clip.reset();++generation;trigger=0;effectRemaining=0;
    requested=encounter=tank::Event::Shark;
    target={};
    autoRemaining=settings.interval()*1000;plan();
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
Frame Renderer::render(Time::time_point now,int pwmCeiling) {
    std::unique_lock<std::mutex> g(app.guard);
    app.player.tick(now);
    if(app.player.active()){
        // Freeze the scene, slideshow and timed effects behind the player.
        // Keep the last clock picture while the helper opens its local data.
        last=now;
        if(!was_game)app.recent.clear();
        was_game=true;
        if(app.player.latest()){
            Frame game;
            game.data=app.player.display();
            app.preview=rotate(game,app.settings.rotation);
            app.recent.push(app.preview,now);
        }
        Frame out=app.preview;
        const int brightness=app.settings.brightness;
        g.unlock();
        outputBrightness=app.hardware_pwm?brightness:255;
        if(!app.hardware_pwm && brightness<255)
            for(auto& c:out.data)c=std::uint8_t((c*brightness+127)/255);
        return out;
    }
    if(was_game){
        was_game=false;last=now;
        app.recent.clear();app.plan();
    }
    if(app.clip && app.clip->remaining(now)==0){app.clip.reset();app.plan();}
    app.atlas.expire(now);
    const bool mapOpen=app.atlas.engaged();
    const auto mapFrame=app.atlas.picture();
    if(was_map && !mapOpen){last=now;app.plan();}
    const bool slideDue=!mapOpen && !app.clip && app.settings.slideshow && app.settings.power &&
                        !app.settings.paused && now>=app.next_slide;
    if(slideDue && !app.effectRemaining)app.step(1,true);
    auto cfg=app.settings;
    const auto weather=app.currentWeather();
    auto clip=app.clip;
    const bool reset=generation!=app.generation;
    bool pulse=(reset || trigger!=app.trigger) && app.trigger;
    const bool manual=pulse;
    const auto requested=app.requested;
    const auto target=app.target;
    generation=app.generation; trigger=app.trigger;
    Metrics metrics=app.metrics;
    Stats stats=app.stats;
    g.unlock();
    const double delta=reset?0:std::max(0.,duration<double,std::milli>(now-last).count());
    if(reset){elapsed=0;activated=-1;route={};aquarium={};pond=tank::Event::Feed;meal={};}
    else if(!clip && !was_studio && !cfg.paused && cfg.power)elapsed+=delta*cfg.speed;
    last=now;
    // Measure real playback time. Slowing the animation extends an effect,
    // but leaves the requested start interval unchanged. Skip busy slots.
    const int period=cfg.interval()*1000;
    const bool running=period && cfg.power && cfg.brightness && !cfg.paused && !clip && !mapOpen;
    if(mapOpen){activated=-1;untilEffect=period;}
    const int length=moduleFor(cfg.id)->duration_ms;
    if(reset || interval!=period || pulse)untilEffect=period;
    else if(running && counting){
        untilEffect-=delta;
        if(untilEffect<=0){
            // Let an overdue slide take the first free frame. Count a new
            // interval from the frame actually shown so a late start does
            // not shorten the next interval and skip a five-second effect.
            if(!slideDue && (activated<0 || elapsed-activated>=length))pulse=true;
            untilEffect=period;
        }
    }
    counting=running;interval=period;
    if(pulse){
        if(cfg.id=="koi"){
            const auto next=manual && requested!=tank::Event::Shark?requested:tank::Event::Feed;
            meal.redirect(manual?target:tank::Bait{},std::int64_t(elapsed),pond,
                          activated<0?-1:int(elapsed-activated));
            pond=next;
        }
        activated=elapsed;
        if(cfg.id=="dragon")focus=manual?target:ScreenPoint{};
        if(cfg.id=="solar")route.advance(elapsed);
        if(cfg.id=="clockwork")
            aquarium.start(elapsed,manual?requested:tank::Event::Shark,!manual && cfg.aquariumMix);
    }
    int remaining=0,effect=-1;
    if(activated>=0){
        const auto age=std::int64_t(elapsed-activated);
        if(age<length){remaining=length-int(age);effect=int(age);}
        // The original portal sets a new phase for the 16 second pulsar cycle.
        if(cfg.id=="pulsar")effect=int(age%16000);
        else if(!remaining)activated=-1;
    }
    const bool treePWM=pwmCeiling && cfg.id=="santree";
    const bool relight=treePWM && !clip && cfg.brightness!=outputBrightness;
    if(reset || (!cfg.paused && cfg.power && !clip && !mapFrame) || (was_studio && !clip) || relight){
        Input in;in.id=cfg.id;in.ms=std::int64_t(elapsed);in.reset=reset;
        if(cfg.id=="solar")in.ms=route.sample(elapsed);
        if(treePWM)in.stable_channel=hub75::stableChannel(cfg.brightness,pwmCeiling);
        // A paused tree can change exposure without advancing the clock or motion.
        if(relight && cfg.paused && !reset)in.local=localTime;
        else {
            // Read the calendar and the subsecond hand from the same
            // wall clock instant, independent of the animation speed.
            const auto instant=system_clock::now();
            const auto whole=floor<seconds>(instant);
            const auto wall=system_clock::to_time_t(whole);
            localtime_r(&wall,&in.local);
            localMillis=int(duration_cast<milliseconds>(instant-whole).count());
        }
        in.boost_ms=effect;
        if(cfg.id=="dragon" && effect>=0)in.focus=focus;
        if(cfg.id=="koi"){in.encounter=pond;in.meal=meal;}
        if(cfg.id=="clockwork"){
            if(effect<0)in.boost_ms=aquarium.idle(elapsed,period?untilEffect*cfg.speed:1e10);
            in.encounter=aquarium.playing;
        }
        scene(raw,in,metrics,stats,app.url);
        if(effect>=0)reaction(raw,in);
        localTime=in.local;
    }
    const bool cut=reset || pulse || was_studio!=bool(clip) || was_map!=mapOpen;
    was_map=mapOpen;
    was_studio=bool(clip);
    Frame out=raw;
    if(clip){
        const auto ms=std::max<std::int64_t>(0,duration_cast<milliseconds>(now-clip->start).count());
        if(clip->frames.empty()){out.clear();ticker(out,clip->text,clip->color,ms,25);}
        else {
            const auto index=clip->fps?ms*clip->fps/1000:ms/clip->delay_ms;
            out=clip->frames[index%clip->frames.size()];
        }
    }
    else if(mapFrame)out=*mapFrame;
    else if(cfg.id!="telemetry" && cfg.id!="networkaddress" &&
            (cfg.id=="clock" || cfg.overlay || cfg.details.date.enabled || cfg.details.weather.enabled)){
        cfg.positionsFor(cfg.id).apply(cfg.clock,cfg.details);
        drawClock(out,localTime,cfg.id,cfg.clock,true,localMillis,effect,cfg.details,weather,cfg.overlay);
    }
    out=rotate(out,cfg.rotation);
    if(!cfg.power)out.clear();
    g.lock();
    if(generation==app.generation && trigger==app.trigger){
        app.effectRemaining=remaining;
        if(cfg.id=="clockwork")app.encounter=aquarium.playing;
        if(cfg.id=="koi")app.encounter=pond;
        if(app.settings.interval()==cfg.interval())app.autoRemaining=int(std::ceil(untilEffect));
    }
    app.preview=out;
    // A request can change the scene while this frame is being drawn.
    // Do not refill a cleared history with the previous view.
    if(!app.player.active() && generation==app.generation && trigger==app.trigger && clip==app.clip &&
       cfg.power==app.settings.power && cfg.paused==app.settings.paused &&
       cfg.rotation==app.settings.rotation && cfg.overlay==app.settings.overlay &&
       cfg.positions==app.settings.positions && app.atlas.picture()==mapFrame){
        if(cut)app.recent.clear();
        app.recent.push(out,now);
    }
    app.clockBackground=mapFrame?*mapFrame:raw;
    app.clockTime=localTime;
    app.clockMillis=localMillis;
    app.clockScene=cfg.id;
    g.unlock();
    outputBrightness=app.hardware_pwm?cfg.brightness:255;
    if(!app.hardware_pwm && cfg.brightness<255)
        for(auto &v:out.data)v=std::uint8_t((v*cfg.brightness+127)/255);
    return out;
}
}
