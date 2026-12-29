#include "app.hpp"
#include "brightness.hpp"
#include "media.hpp"
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <openssl/crypto.h>
#include <charconv>
#include <zlib.h>
#include <fstream>
#include <thread>
#include <sys/stat.h>

namespace cp {
namespace {
using J=nlohmann::json;
using Req=httplib::Request;
using Res=httplib::Response;
using namespace std::chrono;
std::string read_file(const std::string& path){
    std::ifstream in(path,std::ios::binary);
    if(!in)throw std::runtime_error("Cannot open "+path);
    return {std::istreambuf_iterator<char>(in),{}};
}
void check(bool valid) {if(!valid)throw std::invalid_argument("Invalid field");}
void keys(const J& j, std::initializer_list<std::string_view> allowed) {
    check(j.is_object() && !j.empty());
    for(auto it=j.begin();it!=j.end();++it)
        check(std::find(allowed.begin(),allowed.end(),it.key())!=allowed.end());
}
int integer(const J& j,int lo,int hi){
    check(j.is_number_integer() && j>=lo && j<=hi);return j.get<int>();
}
J parse(const std::string &body){
    auto j=J::parse(body,[](int depth,J::parse_event_t, J&){check(depth<6);return true;});
    check(j.is_object());return j;
}
J clockConfig(const ClockStyle& c){
    return {{"layout",c.layout},{"font",c.font},{"size",c.size},{"opacity",c.opacity},
            {"backdrop",c.backdrop},{"x",c.x},{"y",c.y},{"face",c.face}};
}
ClockStyle clockChange(ClockStyle c,const J& j){
    keys(j,{"layout","font","size","opacity","backdrop","x","y","face"});
    if(j.contains("face"))c.face=j.at("face").get<std::string>();
    check(c.face=="horizon" || c.face=="orbit" || c.face=="metro" || c.face=="classic");
    if(j.contains("layout"))c.layout=j.at("layout").get<std::string>();
    if(j.contains("font"))c.font=j.at("font").get<std::string>();
    check(c.layout=="auto" || c.layout=="inline" || c.layout=="stacked");
    check(c.font=="pixel" || c.font=="mono" || c.font=="segment");
    if(j.contains("size"))c.size=integer(j.at("size"),0,4);
    if(j.contains("opacity"))c.opacity=integer(j.at("opacity"),0,100);
    if(j.contains("backdrop"))c.backdrop=integer(j.at("backdrop"),0,100);
    if(j.contains("x"))c.x=integer(j.at("x"),0,100);
    if(j.contains("y"))c.y=integer(j.at("y"),0,100);
    return c;
}
J badgeConfig(const Badge& b){
    return {{"enabled",b.enabled},{"face",b.face},{"auto",b.automatic},{"x",b.x},{"y",b.y},
            {"size",b.size},{"opacity",b.opacity},{"backdrop",b.backdrop}};
}
void changeBadge(Badge& b,const J& j){
    keys(j,{"enabled","face","auto","x","y","size","opacity","backdrop"});
    if(j.contains("enabled"))b.enabled=j.at("enabled").get<bool>();
    if(j.contains("face"))b.face=j.at("face").get<bool>();
    if(j.contains("auto"))b.automatic=j.at("auto").get<bool>();
    if(j.contains("x"))b.x=integer(j.at("x"),0,100);
    if(j.contains("y"))b.y=integer(j.at("y"),0,100);
    if(j.contains("size"))b.size=integer(j.at("size"),1,2);
    if(j.contains("opacity"))b.opacity=integer(j.at("opacity"),0,100);
    if(j.contains("backdrop"))b.backdrop=integer(j.at("backdrop"),0,100);
}
void changeDetails(Details& d,const J& j){
    keys(j,{"date","weather","format","units"});
    if(j.contains("date"))changeBadge(d.date,j.at("date"));
    if(j.contains("weather"))changeBadge(d.weather,j.at("weather"));
    if(j.contains("format"))d.format=j.at("format").get<std::string>();
    if(j.contains("units"))d.units=j.at("units").get<std::string>();
    check(d.format=="dmy" || d.format=="dot" || d.format=="mdy");
    check(d.units=="C" || d.units=="F" || d.units=="icon");
}
Place readPlace(const J& j){
    if(j.is_null())return {};
    keys(j,{"name","lat","lon"});
    const auto name=j.at("name").get<std::string>();
    check(!name.empty() && name.size()<=192 && name.find_first_not_of(' ')!=std::string::npos);
    for(unsigned char c:name)check(c>=32 && c!=127);
    const auto coord=[&](const char* key,int bound){
        const auto& value=j.at(key);
        check(value.is_number() && value>=-bound && value<=bound);
        return int(std::round(value.get<double>()*100));
    };
    return {name,coord("lat",90),coord("lon",180)};
}
// Device pages have no overlay. Their editor controls the standalone clock.
std::string editorScene(const std::string& id){
    return id=="telemetry" || id=="networkaddress"?"clock":id;
}
J positionConfig(const Positions& p,const Positions* defaults=nullptr){
    J out=J::object();
    if(!defaults || !(p.time==defaults->time))
        out["time"]={{"layout",p.time.mode},{"x",p.time.x},{"y",p.time.y}};
    const auto badge=[](const Position<bool>& b){
        return J{{"auto",b.mode},{"x",b.x},{"y",b.y}};
    };
    if(!defaults || !(p.date==defaults->date))out["date"]=badge(p.date);
    if(!defaults || !(p.weather==defaults->weather))out["weather"]=badge(p.weather);
    return out;
}
PositionMap readPositions(const J& entries,const Positions& defaults){
    check(entries.is_object() && entries.size()<=std::size(modules));
    PositionMap out;
    for(auto it=entries.begin();it!=entries.end();++it){
        check(known(it.key()) && editorScene(it.key())==it.key());
        const auto& fields=it.value();
        keys(fields,{"time","date","weather"});
        auto p=defaults;
        if(fields.contains("time")){
            const auto& t=fields.at("time");
            keys(t,{"layout","x","y"});check(t.size()==3);
            const auto c=clockChange({},t);
            p.time={c.layout,c.x,c.y};
        }
        const auto badge=[&](const char* key,Position<bool>& b){
            if(!fields.contains(key))return;
            const auto& v=fields.at(key);
            keys(v,{"auto","x","y"});
            b={v.at("auto").get<bool>(),integer(v.at("x"),0,100),integer(v.at("y"),0,100)};
        };
        badge("date",p.date);badge("weather",p.weather);
        if(!(p==defaults))out.emplace(it.key(),std::move(p));
    }
    return out;
}
void changeOverlays(Settings& s,const J& j,bool loading){
    // On disk and in a full backup the styles contain the shared defaults.
    // Older files have no table, so all scenes inherit their old coordinates.
    const bool restore=loading || j.contains("positions");
    const auto scene=j.value("position_module",editorScene(s.id));
    if(j.contains("position_module")){
        check(!restore && known(scene) && editorScene(scene)==scene);
        check(j.contains("clock") || j.contains("details"));
    }
    if(!restore && !j.contains("clock") && !j.contains("details"))return;
    const Positions defaults(s.clock,s.details);
    const auto previous=s.positionsFor(scene);
    if(!restore)previous.apply(s.clock,s.details);
    if(j.contains("clock"))s.clock=clockChange(s.clock,j.at("clock"));
    if(j.contains("details"))changeDetails(s.details,j.at("details"));
    if(restore){
        if(j.contains("positions"))
            s.positions=std::make_shared<PositionMap>(readPositions(j.at("positions"),Positions(s.clock,s.details)));
        return;
    }
    const Positions next(s.clock,s.details);
    defaults.apply(s.clock,s.details);
    if(next==previous)return;
    auto edits=std::make_shared<PositionMap>(*s.positions);
    if(next==defaults)edits->erase(scene);
    else edits->insert_or_assign(scene,next);
    s.positions=std::move(edits);
}
J configuration(const Settings&s,bool live=false){
    auto c=s.clock;
    auto d=s.details;
    const Positions defaults(c,d);
    if(live)s.positionsFor(editorScene(s.id)).apply(c,d);
    const auto& p=s.place;
    const J location=p.name.empty()?J(nullptr):J{{"name",p.name},{"lat",p.lat/100.},{"lon",p.lon/100.}};
    J out={{"details",{{"date",badgeConfig(d.date)},{"weather",badgeConfig(d.weather)},
                        {"format",d.format},{"units",d.units}}},{"weather_location",location},
            {"id",s.id},{"speed",s.speed},{"overlay",s.overlay},{"brightness",s.brightness},
            {"paused",s.paused},{"power",s.power},{"rotation",s.rotation},
            {"slideshow",s.slideshow},{"playlist",s.playlist},{"clock",clockConfig(c)},
            {"auto_effect",s.autoEffect},{"effect_overrides",s.effectOverrides},
            {"aquarium_mix",s.aquariumMix}};
    if(live)out["position_defaults"]=positionConfig(defaults);
    if(live || !s.positions->empty()){
        auto& table=out["positions"];
        table=J::object();
        for(const auto& [id,p]:*s.positions)table[id]=positionConfig(p,&defaults);
    }
    return out;
}
struct PlaybackChange {
    Settings settings;
    bool select,stop_clip,pulse,reschedule;
    tank::Event encounter;
    ScreenPoint target;

    void publish(App& a) {
        if(!settings.power || !settings.brightness || pulse || settings.paused!=a.settings.paused)
            a.player.stop();
        if(!settings.power || !settings.brightness || settings.paused)a.atlas.cancel();
        if(pulse)a.atlas.clear();
        const bool retime=select || pulse || a.settings.interval()!=settings.interval();
        if(select || pulse || stop_clip || settings.rotation!=a.settings.rotation ||
           settings.power!=a.settings.power || settings.overlay!=a.settings.overlay ||
           settings.paused!=a.settings.paused || settings.positions!=a.settings.positions)a.recent.clear();
        if(select)a.choose(settings.id);
        const bool reload=!(settings.place==a.settings.place) ||
                          settings.wantsWeather()!=a.settings.wantsWeather();
        a.settings=std::move(settings);
        if(reload){
            ++a.weatherVersion;
            a.weather={};a.weatherError=false;
            a.weatherChanged.notify_one();
        }
        if(retime)a.autoRemaining=a.settings.interval()*1000;
        if(stop_clip)a.clip.reset();
        if(pulse){
            ++a.trigger;
            a.requested=a.encounter=encounter;
            a.target=target;
            a.effectRemaining=moduleFor(a.settings.id)->duration_ms;
        }
        if(reschedule)a.plan();
    }
};
PlaybackChange prepare(Settings s,const J& j,int maxBrightness,bool loading=false) {
    keys(j,{"id","brightness","speed","overlay","power","paused","rotation",
            "slideshow","playlist","action","clock","details","weather_location","auto_effect","effect_overrides",
            "aquarium_mix","bait","focus","positions","position_module"});
    const auto period=[](const J& item){
        int seconds=integer(item,0,3600);
        check(!seconds || seconds>=5);
        return seconds;
    };
    if(j.contains("auto_effect"))s.autoEffect=period(j.at("auto_effect"));
    if(j.contains("aquarium_mix"))s.aquariumMix=j.at("aquarium_mix").get<bool>();
    if(j.contains("effect_overrides")){
        const auto& values=j.at("effect_overrides");
        check(values.is_object() && values.size()<=std::size(modules));
        s.effectOverrides.clear();
        for(auto it=values.begin();it!=values.end();++it){
            check(known(it.key()));
            s.effectOverrides[it.key()]=period(it.value());
        }
    }
    if(j.contains("id")){
        s.id=j.at("id").get<std::string>();check(known(s.id));
        s.power=true;s.paused=false;
    }
    if(j.contains("brightness"))s.brightness=integer(j.at("brightness"),0,maxBrightness);
    if(j.contains("speed")){
        s.speed=j.at("speed").get<double>();
        check(j.at("speed").is_number() && s.speed>=.25 && s.speed<=3.);
    }
    if(j.contains("overlay"))s.overlay=j.at("overlay").get<bool>();
    if(j.contains("weather_location"))s.place=readPlace(j.at("weather_location"));
    if(j.contains("paused"))s.paused=j.at("paused").get<bool>();
    if(j.contains("power"))s.power=j.at("power").get<bool>();
    if(j.contains("rotation")){
        s.rotation=integer(j.at("rotation"),0,270);check(s.rotation%90==0);
    }
    if(j.contains("slideshow")){
        s.slideshow=integer(j.at("slideshow"),0,3600);check(!s.slideshow||s.slideshow>=5);
    }
    if(j.contains("playlist")){
        const auto& ids=j.at("playlist");
        check(ids.is_array() && ids.size()<=std::size(modules));
        s.playlist.clear();
        for(const auto& item:ids){
            auto id=item.get<std::string>();check(known(id));
            check(std::find(s.playlist.begin(),s.playlist.end(),id)==s.playlist.end());
            s.playlist.push_back(id);
        }
    }
    const std::string action=j.value("action","");
    bool pulse=!action.empty() && action==moduleFor(s.id)->action;
    auto encounter=tank::Event::Shark;
    if(s.id=="clockwork" || s.id=="koi"){
        const auto& visits=s.id=="clockwork"?tank::events:tank::pondEvents;
        for(auto e:visits)if(action==tank::name(e)){encounter=e;pulse=true;}
    }
    ScreenPoint target;
    if(j.contains("bait") || j.contains("focus")){
        const bool food=j.contains("bait");
        check(food ? !j.contains("focus") && s.id=="koi" && action=="feed"
                   : s.id=="dragon" && action=="firebreath");
        const auto& point=j.at(food?"bait":"focus");
        check(point.is_array() && point.size()==2);
        target=ScreenPoint::fromScreen(integer(point.at(0),0,63),integer(point.at(1),0,63),s.rotation);
    }
    check(action.empty() || action=="next" || action=="prev" || action=="restart" ||
          action=="stop_studio" || pulse);
    const bool step=action=="next" || action=="prev";
    if(step){
        // Manual navigation uses the full catalogue, including device pages.
        const auto it=std::find_if(std::begin(modules),std::end(modules),
                                  [&](const Module& m){return s.id==m.id;});
        const int n=int(std::size(modules)), index=int(it-std::begin(modules));
        s.id=modules[(index+n+(action=="prev"?-1:1))%n].id;
    }
    if(step || action=="restart"){s.power=true;s.paused=false;}
    changeOverlays(s,j,loading);
    const bool select=j.contains("id") || step || action=="restart";
    const bool reschedule=select || action=="stop_studio" || j.contains("slideshow") ||
                          j.contains("playlist") || j.contains("paused") || j.contains("power");
    return {std::move(s),select,action=="stop_studio",pulse,reschedule,encounter,target};
}
unsigned hex(char c){
    if(c>='0'&&c<='9')return c-'0';
    if(c>='A'&&c<='F')return c-'A'+10;
    if(c>='a'&&c<='f')return c-'a'+10;
    throw std::invalid_argument("Invalid RGB");
}
Color color(const char *p){
    auto byte=[](const char *q){return hex(q[0])*16+hex(q[1]);};
    return Color(byte(p),byte(p+2),byte(p+4));
}
std::shared_ptr<Clip> studio(const J& j){
    keys(j,{"frames","text","color","duration","delay_ms"});
    auto clip=std::make_shared<Clip>();
    clip->duration=integer(j.at("duration"),5,600);
    check(j.contains("frames")!=j.contains("text"));
    if(j.contains("frames")){
        const auto &frames=j.at("frames");
        check(frames.is_array() && !frames.empty() && frames.size()<=4);
        clip->delay_ms=integer(j.at("delay_ms"),100,3000);
        for(auto &item:frames){
            const auto &s=item.get_ref<const std::string&>();check(s.size()==64*64*6);
            Frame f;
            for(int y=0;y<64;++y)for(int x=0;x<64;++x)
                f.set(x,y,color(s.data()+6*(y*64+x)));
            clip->frames.push_back(f);
        }
    }else{
        clip->text=j.at("text").get<std::string>();
        auto chars=std::count_if(clip->text.begin(),clip->text.end(),[](unsigned char c){return (c&192)!=128;});
        check(chars>0 && chars<=96);
        auto s=j.value("color","#ffffff");
        if(s.size()==7 && s.front()=='#')s.erase(0,1);
        check(s.size()==6);clip->color=color(s.data());
    }
    return clip;
}
J state(App&a,bool proxy) {
    std::unique_lock<std::mutex> g(a.guard);
    auto cfg=a.settings;
    const auto weather=a.currentWeather();
    const bool weatherError=a.weatherError;
    const int effectRemaining=a.effectRemaining;
    const auto encounter=a.encounter;
    const bool liveMap=a.atlas.live(),pinnedMap=bool(a.atlas.pinned);
    const int autoRemaining=a.autoRemaining;
    const int maxBrightness=a.maxBrightness;
    auto m=a.metrics;
    auto s=a.stats;
    const int left=a.clip?a.clip->remaining(Time::now()):0;
    const int fps=left?a.clip->fps:0;
    const int frames=left?int(a.clip->frames.size()):0;
    const auto gameTitle=a.player.title();
    const bool playing=a.player.active(),gamePaused=playing && a.player.paused();
    const auto gameRate=a.player.rate();
    g.unlock();
    char now[16]={};
    auto t=std::time(nullptr);std::tm local{};
    localtime_r(&t,&local);std::strftime(now,sizeof(now),"%H:%M:%S",&local);
    J out=configuration(cfg,true);
    // Keep coordinates in the protected settings file, out of the panel,
    // gallery presets and exported backups.
    out.erase("weather_location");
    out["weather"]={{"name",cfg.place.name},
        {"status",!cfg.wantsWeather()?"off":weather.available()?(weather.stale?"stale":"ready"):
                  weatherError?"unavailable":"loading"}};
    if(weather.available()){
        out["weather"]["current"]={{"weather_code",weather.code},{"temperature_2m",weather.celsius},
                                   {"is_day",int(weather.day)},{"time",weather.observed}};
    }
    out["brightness_max"]=maxBrightness;
    out["preview_hz"]=PreviewBuffer::hz;
    out["game"]={{"title",gameTitle},{"active",playing},{"paused",gamePaused},{"fps",gameRate}};
    out["atlas"]={{"live",liveMap},{"pinned",pinnedMap}};
    out["classic_url"]=proxy?"/":"";
    out["proxy"]=proxy;
    out["studio_remaining"]=left;
    out["studio_frames"]=frames;
    out["studio_fps"]=fps;
    out["effect_remaining_ms"]=effectRemaining;
    if(cfg.id=="clockwork" && effectRemaining)out["aquarium_event"]=tank::name(encounter);
    if(cfg.id=="koi" && effectRemaining)out["pond_event"]=tank::name(encounter);
    out["auto_remaining_ms"]=autoRemaining;
    out["modules"]=J::array();
    for(auto& d:modules)out["modules"].push_back({{"id",d.id},{"pl",d.pl},{"en",d.en},
        {"group",d.group},{"action",d.action},
        {"effect",{{"en",d.action_en},{"pl",d.action_pl},{"ms",d.duration_ms}}}});
    out["stats"]={{"fps",s.fps},{"scan_hz",a.simulate?J(nullptr):J(s.scan_hz)},
        {"render_ms",s.render_ms},{"cpu_pct",m.cpu_pct},{"cpu_mhz",m.cpu_mhz},
        {"temp_c",m.temp_c},{"ram_used_mb",m.ram_used_mb},{"ram_total_mb",m.ram_total_mb},
        {"disk_used_gb",m.disk_used_gb},{"disk_total_gb",m.disk_total_gb},{"uptime_s",m.uptime_s},
        {"wifi_dbm",m.wifi_dbm},{"core_v",m.core_v},{"input_v",nullptr},
        {"throttled",m.throttled},{"ip",m.ip},{"hostname",m.hostname},{"model",m.model},
        {"os",m.os},{"time",now},{"voltage_source",m.voltage_source},
        {"peak_channels",s.peak_channels},{"frames",s.frames},{"skipped",s.skipped},
        {"scan_errors",s.scan_errors},{"panel_fault",s.panel_fault},{"panel_waiting",s.panel_waiting},
        {"rx_kbps",m.rx_kbps},{"tx_kbps",m.tx_kbps},{"load1",m.load1},
        {"process_mb",m.process_mb},{"ntp",m.ntp},{"driver",a.simulate?"Simulator":
            (a.hardware_pwm?"HUB75E · Hardware PWM":"HUB75E · Direct GPIO")}};
    return out;
}
bool apply_settings(App& a,const J& j,const std::string& file){
    const std::string next=file+".tmp";
    for(;;){
        std::unique_lock<std::mutex> g(a.guard);
        const unsigned generation=a.generation;
        Settings previous=a.settings;
        const int maxBrightness=a.maxBrightness;
        g.unlock();
        auto change=prepare(previous,j,maxBrightness);
        auto cfg=configuration(change.settings);
        const bool persist=!file.empty() && configuration(previous)!=cfg;
        if(persist){
            std::ofstream out(next,std::ios::trunc);
            out<<cfg.dump()<<'\n';out.close();
            if(!out)return false;
        }
        g.lock();
        // The slideshow can advance while writing. Rebase before committing.
        if(a.generation!=generation)continue;
        if(persist && std::rename(next.c_str(),file.c_str())!=0)return false;
        change.publish(a);
        return true;
    }
}
// A single authenticated POST carries pictures and sound downstream.
// Input uses independent short requests. Neither video compression nor a
// slow socket holds the display mutex. The 16-byte envelope survives HTTP
// chunk splitting and coalescing, including through the SSH reverse proxy.
struct GameFeed {
    App& app;
    const std::string id;
    const std::uint64_t token;
    unsigned cursor,lastPicture=0,lastInput=0,gap=1,lastChange=0,slow=0;
    const int quality;
    const bool sound,adaptive;
    bool compact=false;
    z_stream codec{};
    bool compressed=false;

    GameFeed(App& a,std::string owner,unsigned after,int mode,bool audio,bool adapt,bool compress)
        :app(a),id(std::move(owner)),token(++a.player.stream),cursor(after),
         quality(mode),sound(audio),adaptive(adapt){
        compressed=compress && deflateInit(&codec,Z_BEST_SPEED)==Z_OK;
    }
    ~GameFeed(){if(compressed)deflateEnd(&codec);}
    bool send(httplib::DataSink& sink,std::string bytes,bool end=false){
        if(compressed){
            std::string out(deflateBound(&codec,bytes.size())+128,'\0');
            codec.next_in=reinterpret_cast<Bytef*>(bytes.data());
            codec.avail_in=uInt(bytes.size());
            codec.next_out=reinterpret_cast<Bytef*>(out.data());
            codec.avail_out=uInt(out.size());
            const int result=deflate(&codec,end?Z_FINISH:Z_SYNC_FLUSH);
            if(result!=(end?Z_STREAM_END:Z_OK) || codec.avail_in || !codec.avail_out)return false;
            out.resize(out.size()-codec.avail_out);
            bytes.swap(out);
        }
        if(!bytes.empty() && !sink.write(bytes.data(),bytes.size()))return false;
        if(end)sink.done();
        return true;
    }
    bool next(httplib::DataSink& sink){
        auto& player=app.player;
        std::unique_lock<std::mutex> lock(app.guard);
        const auto ended=[&]{return app.stop || token!=player.stream || !player.owns(id);};
        const auto limit=Time::now()+1800ms;
        while(!ended() && (!player.latest() || player.latest()->seq==cursor)){
            if(Time::now()>=limit){lock.unlock();return send(sink,{},true);}
            player.waitFrame(lock);
        }
        if(ended()){lock.unlock();return send(sink,{},true);}
        const auto batch=player.since(cursor);
        const auto status=player.latest()->status;
        const auto fps=unsigned(player.rate()+.5);
        // The controller echoes the last complete frame it received. Empty
        // the video backlog before it hides a turn or a shot. The sound and
        // HUD still travel on every tick. Probe higher rates gradually.
        if(player.inputSequence()!=lastInput){
            lastInput=player.inputSequence();
            const int lag=player.videoLag();
            // Ignore one brief scheduling jitter. A genuinely stalled reader
            // needs immediate relief even on the first report.
            slow=lag>=5?slow+1:0;
            if(adaptive && quality==1 && lag>=6 && !compact){
                compact=true;lastChange=batch.cursor;
            }
            const unsigned target=lag>=13?7:lag>=9?5:lag>=7?3:lag>=5?2:1;
            if(target>gap && (lag>=7 || slow>=2)){gap=target;lastChange=batch.cursor;}
            else if(gap>1 && lag>=0 && lag<=3 && batch.cursor-lastChange>=24){
                --gap;lastChange=batch.cursor;
            }
            if(compact && gap==1 && lag<=3 && batch.cursor-lastChange>=105){
                compact=false;lastChange=batch.cursor;
            }
        }
        lock.unlock();
        cursor=batch.cursor;
        // A full-size Detail image costs three ticks' bandwidth. Keep
        // sending sound, inputs and status between those larger pictures.
        const unsigned interval=compact?(gap+1)/2:gap*(quality==2?3:1);
        const bool picture=quality && (!lastPicture || cursor-lastPicture>=interval);
        if(picture)lastPicture=cursor;
        const auto payload=batch.encode(picture?(compact?3:quality):0,sound,true);
        std::string bytes;
        bytes.reserve(16+payload.size());
        auto word=[&](unsigned v){bytes+=char(v&255);bytes+=char((v>>8)&255);};
        word(payload.size());word(payload.size()>>16);word(fps);word(status.input);
        word(status.health);word(status.armor);word(status.ammo);word(1);
        bytes+=payload;
        return send(sink,std::move(bytes));
    }
};
void encode(Res& r,std::string& bytes,bool deflate){
    // nginx strips Accept-Encoding before forwarding. The panel opts
    // into HTTP deflate explicitly. Clients can also request uncompressed bytes.
    if(!bytes.empty() && deflate){
        uLongf length=compressBound(bytes.size());
        std::string compressed(length,'\0');
        if(compress2(reinterpret_cast<Bytef*>(compressed.data()),&length,
                     reinterpret_cast<const Bytef*>(bytes.data()),bytes.size(),
                     Z_BEST_SPEED)==Z_OK && length<bytes.size()){
            compressed.resize(length);
            bytes.swap(compressed);
            r.set_header("Content-Encoding","deflate");
        }
    }
}
void binary(Res& r,std::string bytes,bool deflate){
    encode(r,bytes,deflate);
    r.set_content(bytes,"application/octet-stream");
}
void json(Res& r,const J& j) {
    r.set_content(j.dump(-1,' ',false,J::error_handler_t::replace),"application/json; charset=utf-8");
}
}

void load_settings(App& app,const std::string& path) {
    if(path.empty() || !std::ifstream(path))return;
    try {prepare(app.settings,parse(read_file(path)),hub75::MAX_BRIGHTNESS,true).publish(app);}
    catch(const std::exception&){std::fprintf(stderr,"Invalid configuration. Using defaults.\n");}
}
void serve(App& a,int port,const std::string& state_file) {
    const auto token_path=std::getenv("CLOCKPIT_TOKEN_FILE");
    const auto origin_env=std::getenv("CLOCKPIT_ORIGIN");
    const std::string origin=origin_env?origin_env:"";
    std::string token;
    if(token_path)std::getline(std::ifstream(token_path),token);
    const bool proxy=token.size()>=40 && origin.compare(0,8,"https://")==0;
    if((!a.simulate || token_path || origin_env) && !proxy)
        throw std::runtime_error("Configure CLOCKPIT_TOKEN_FILE and CLOCKPIT_ORIGIN");
    httplib::Server server;
    // A mobile browser can open six connections before its first poll.
    // Keep an idle connection from queuing the other half of the UI.
    server.new_task_queue=[](){return new httplib::ThreadPool(7);};
    server.set_keep_alive_timeout(2);
    server.set_tcp_nodelay(true);
    server.set_payload_max_length(112*1024);
    server.set_read_timeout(6,0);server.set_write_timeout(6,0);
    server.set_default_headers({{"Cache-Control","no-store"},{"X-Content-Type-Options","nosniff"},
        {"X-Frame-Options","DENY"},{"Referrer-Policy","no-referrer"},
        {"Content-Security-Policy","default-src 'self'; style-src 'self' 'unsafe-inline'; "
         "worker-src 'self' blob:; connect-src 'self' https://www.youtube.com/oembed "
         "https://geocoding-api.open-meteo.com/v1/search https://api.open-meteo.com/v1/forecast "
         "https://tiles.openfreemap.org https://photon.komoot.io/api/ "
         "https://elevation-tiles-prod.s3.amazonaws.com/terrarium/; "
         "img-src 'self' data: blob: https://i.ytimg.com/vi/; media-src 'self' blob: https:; "
         "frame-ancestors 'none'; base-uri 'none'; object-src 'none'"}});
    server.set_pre_routing_handler([&](const Req& q,Res& r){
        using Result=httplib::Server::HandlerResponse;
        const std::string host=q.get_header_value("Host"),from=q.get_header_value("Origin");
        bool allowed=false;
        if(proxy){
            const std::string key=q.get_header_value("X-Clockpit-Plus-Key");
            allowed=key.size()==token.size() && CRYPTO_memcmp(key.data(),token.data(),token.size())==0 &&
                (from.empty() || from==origin);
        }else{
            const std::string suffix=":"+std::to_string(port);
            allowed=(host=="127.0.0.1"+suffix || host=="localhost"+suffix) &&
                (from.empty() || from=="http://"+host);
        }
        if(!allowed){r.status=403;return Result::Handled;}
        const auto mime=q.get_header_value("Content-Type");
        const bool content=(q.path=="/api/media/chunk" || q.path=="/api/atlas/frame")?mime=="application/octet-stream":
            (mime=="application/json" || mime.find("application/json;")==0);
        if(q.method=="POST" && (from.empty() || !content)){
            r.status=403;return Result::Handled;
        }
        if(q.method!="GET" && q.method!="POST"){r.status=405;return Result::Handled;}
        return Result::Unhandled;
    });
    for(const std::string file:{"index.html","app.css","app.js","studio.js","youtube.js","media.js","clock.js",
                                "game.js","game.css","atlas.js","atlas-style.js","atlas.css"}) {
        const std::string mime=file=="index.html"?"text/html":file.find(".css")!=std::string::npos?"text/css":"application/javascript";
        const auto body=read_file("web/"+file);
        server.Get(file=="index.html"?"/":"/"+file,[body,mime](const Req&,Res& r){
            r.set_content(body,mime+"; charset=utf-8");
        });
    }
    // Load the WebGL library only when the controller opens the map.
    for(const std::string file:{"maplibre-gl.mjs","maplibre-gl-worker.mjs","maplibre-gl.css","LICENSE.txt"}){
        server.Get("/maplibre/"+file,[file](const Req& q,Res& r){
            const char* mime=file=="maplibre-gl.css"?"text/css":file=="LICENSE.txt"?"text/plain":"application/javascript";
            // A fixed-length provider avoids an expensive second compression
            // pass in cpp-httplib on clients that also advertise Brotli.
            auto bytes=std::make_shared<std::string>(read_file("web/maplibre/"+file));
            encode(r,*bytes,q.get_param_value("deflate")=="1");
            r.set_content_provider(bytes->size(),mime,
                [bytes](std::size_t offset,std::size_t length,httplib::DataSink& sink){
                    return sink.write(bytes->data()+offset,length);
                });
        });
    }
    auto reply=[&](Res&r){json(r,state(a,proxy));};
    server.Get("/api/state",[&](const Req&,Res&r){reply(r);});
    server.Get("/api/frame",[&](const Req&,Res&r){
        Frame frame;{std::lock_guard<std::mutex> g(a.guard);frame=a.preview;}
        r.set_content(rgb_bytes(frame),"application/octet-stream");
    });
    server.Get("/api/preview",[&](const Req& q,Res& r){
        std::uint64_t cursor=0;
        if(q.has_param("after")){
            const auto arg=q.get_param_value("after");
            const char *end=arg.data()+arg.size();
            const auto result=std::from_chars(arg.data(),end,cursor);
            if(result.ec!=std::errc{} || result.ptr!=end){r.status=400;return;}
        }
        std::unique_lock<std::mutex> lock(a.guard);
        auto batch=a.recent.since(cursor);
        lock.unlock();
        r.set_header("X-Preview-Sequence",std::to_string(batch.cursor));
        if(batch.reset)r.set_header("X-Preview-Reset","1");
        std::string bytes;
        bytes.reserve(batch.frames.size()*64*64*3);
        for(const auto& frame:batch.frames)bytes+=rgb_bytes(frame);
        binary(r,std::move(bytes),q.get_param_value("deflate")=="1");
    });
    // A draft is rendered on a copy of the clean animation. Editing the
    // clock never advances the scene, alters the live output or writes to SD.
    server.Post("/api/clock-preview",[&](const Req&q,Res&r){
        try {
            auto draft=parse(q.body);
            check(!draft.empty());
            std::string target;
            if(draft.contains("position_module")){
                target=draft.at("position_module").get<std::string>();
                check(known(target) && editorScene(target)==target);
                draft.erase("position_module");
            }
            std::unique_lock<std::mutex> g(a.guard);
            const auto scene=target.empty()?editorScene(a.settings.id):target;
            const bool onScreen=scene==a.clockScene;
            auto cfg=a.settings.clock;
            auto details=a.settings.details;
            a.settings.positionsFor(scene).apply(cfg,details);
            auto weather=a.currentWeather();
            auto background=onScreen?a.clockBackground:Frame{};
            const auto time=a.clockTime;
            const int millis=a.clockMillis;
            const int action=onScreen && scene=="clock" && a.effectRemaining ?
                moduleFor("clock")->duration_ms-a.effectRemaining : -1;
            g.unlock();
            const bool standalone=scene=="clock";
            // A slideshow may have advanced since the editor opened. Use the
            // original module's clean gallery still without interrupting playback.
            if(!onScreen && !standalone){
                const auto& rgb=a.thumbs.at(scene);
                for(int y=0;y<64;++y)for(int x=0;x<64;++x)
                    std::memcpy(background.data.data()+Frame::offset(x,y),rgb.data()+3*(64*y+x),3);
            }
            // Legacy requests contain a flat time style. Rich previews can
            // also show an unsaved city without changing the saved location.
            Layer layer=Layer::Time;
            bool show=true;
            if(draft.contains("layer")){
                const auto field=draft.at("layer").get<std::string>();
                check(field=="time"||field=="date"||field=="weather");
                if(field=="date")layer=Layer::Date;
                if(field=="weather")layer=Layer::Weather;
                draft.erase("layer");
            }
            if(draft.contains("details")){
                changeDetails(details,draft.at("details"));
                draft.erase("details");
            }
            if(draft.contains("overlay")){
                show=draft.at("overlay").get<bool>();
                draft.erase("overlay");
            }
            if(draft.contains("sample")){
                auto& sample=draft.at("sample");
                if(sample.is_null())weather={};
                else {
                    keys(sample,{"weather_code","temperature_2m","is_day","time"});
                    weather=parseWeather(J{{"current",sample}}.dump(),std::time(nullptr));
                    check(weather.available());
                }
                draft.erase("sample");
            }
            if(!draft.empty())cfg=clockChange(cfg,draft);
            auto b=drawClock(background,time,scene,cfg,standalone,millis,action,
                             details,weather,show,layer);
            r.set_header("X-Clock-Bounds",std::to_string(b.x)+","+std::to_string(b.y)+","+
                         std::to_string(b.w)+","+std::to_string(b.h));
            r.set_content(rgb_bytes(background),"application/octet-stream");
        }catch(const std::exception&){r.status=400;json(r,{{"error","Invalid clock style"}});}
    });
    server.Get("/api/thumb/([a-z0-9]+)",[&](const Req&q,Res&r){
        auto it=a.thumbs.find(q.matches[1].str());
        if(it==a.thumbs.end()){r.status=404;return;}
        r.set_content(it->second,"application/octet-stream");
    });
    std::mutex writes;
    MediaUpload upload;
    server.Post("/api/atlas",[&](const Req& q,Res& r){
        try{
            check(q.body.size()<=256);
            const auto body=parse(q.body);
            const auto op=body.at("op").get<std::string>();
            std::lock_guard<std::mutex> serial(writes);
            std::lock_guard<std::mutex> lock(a.guard);
            const auto now=Time::now();
            if(op=="start"){
                keys(body,{"op"});
                const auto& cfg=a.settings;
                if(cfg.id!="aurora"||!cfg.power||cfg.paused||!cfg.brightness||a.clip||a.player.active()||a.stats.panel_fault){
                    r.status=409;json(r,{{"error","display"}});return;
                }
                if(!a.atlas.start(transferId(),now)){r.status=409;json(r,{{"error","busy"}});return;}
                a.recent.clear();
                json(r,{{"id",a.atlas.id}});
                return;
            }
            keys(body,{"op","id"});
            const auto id=body.at("id").get<std::string>();
            check(op=="keep" || op=="close" || op=="pin");
            const bool ok=op=="keep"?a.atlas.keep(id,now):a.atlas.finish(id,now,op=="pin");
            if(!ok){r.status=409;json(r,{{"error","expired"}});return;}
            if(op!="keep"){a.recent.clear();a.plan();}
            json(r,{{"ok",true}});
        }catch(const std::exception&){r.status=400;json(r,{{"error","Invalid map request"}});}
    });
    server.Post("/api/atlas/frame",[&](const Req& q,Res& r){
        std::lock_guard<std::mutex> lock(a.guard);
        if(!a.atlas.receive(q.body,Time::now())){
            r.status=409;json(r,{{"error","stale"}});return;
        }
        json(r,{{"seq",a.atlas.sequence}});
    });
    server.Post("/api/game",[&](const Req& q,Res& r){
        try{
            check(q.body.size()<=512);
            const auto body=parse(q.body);
            const auto op=body.at("op").get<std::string>();
            if(op=="start"){
                keys(body,{"op"});
                std::lock_guard<std::mutex> serialize(writes);
                std::lock_guard<std::mutex> lock(a.guard);
                if(!a.player.available()){r.status=404;json(r,{{"error","unavailable"}});return;}
                if(a.player.active()){r.status=409;json(r,{{"error","busy"}});return;}
                if(!a.settings.power || !a.settings.brightness || a.clip){
                    r.status=409;json(r,{{"error","display"}});return;
                }
                const auto id=a.player.start();
                if(id.empty()){r.status=503;json(r,{{"error","starting"}});return;}
                upload.clear();a.atlas.cancel();a.recent.clear();
                json(r,{{"id",id},{"title",a.player.title()},{"rate",game::sampleRate}});
                return;
            }
            const auto id=body.at("id").get<std::string>();
            if(op=="stop"){
                keys(body,{"op","id"});
                std::lock_guard<std::mutex> lock(a.guard);
                if(!a.player.owns(id)){r.status=409;return;}
                a.player.stop();a.recent.clear();a.plan();r.status=204;return;
            }
            if(op=="stream"){
                keys(body,{"op","id","after","quality","sound","adaptive"});
                const auto after=integer(body.at("after"),0,2147483647);
                const auto quality=integer(body.at("quality"),0,2);
                const bool sound=body.at("sound").get<bool>();
                std::lock_guard<std::mutex> lock(a.guard);
                if(!a.player.owns(id)){r.status=409;return;}
                auto feed=std::make_shared<GameFeed>(a,id,after,quality,sound,body.value("adaptive",false),
                                                      q.get_param_value("deflate")=="1");
                if(feed->compressed)r.set_header("Content-Encoding","deflate");
                r.set_header("X-Accel-Buffering","no");
                r.set_chunked_content_provider("application/octet-stream",
                    [feed](std::size_t,httplib::DataSink& sink){return feed->next(sink);});
                return;
            }
            check(op=="sync" || op=="input");
            keys(body,{"op","id","seq","held","pressed","paused","after","quality","sound",
                       "tone","contrast","framing","turn","aim","edges"});
            const auto sequence=integer(body.at("seq"),1,2147483647);
            game::Controller cmd;
            cmd.pad.held=integer(body.at("held"),0,65535);
            cmd.pad.pressed=integer(body.at("pressed"),0,65535);
            cmd.pad.paused=body.at("paused").get<bool>();
            if(body.contains("turn"))cmd.turn=integer(body.at("turn"),-100,100);
            if(body.contains("aim"))cmd.aim=integer(body.at("aim"),0,65535);
            std::vector<std::pair<unsigned,int>> edges;
            if(body.contains("edges")){
                const auto& items=body.at("edges");
                check(items.is_array() && items.size()<=6);
                for(const auto& item:items){
                    check(item.is_array() && item.size()==2);
                    edges.emplace_back(integer(item[0],1,sequence-1),integer(item[1],1,65535));
                }
            }
            const auto tone=body.contains("tone")?integer(body.at("tone"),0,2):0;
            const auto view=body.contains("framing")?game::Framing(integer(body.at("framing"),0,2)):game::Framing::Square;
            check(!body.contains("tone") || !body.contains("contrast"));
            const auto contrast=body.contains("contrast")?integer(body.at("contrast"),0,100):
                (tone==2?-1:tone==1?0:game::defaultContrast);
            const auto after=op=="sync" || body.contains("after")?integer(body.at("after"),0,2147483647):-1;
            const auto quality=op=="sync"?integer(body.at("quality"),0,2):0;
            const bool sound=op=="sync" && body.at("sound").get<bool>();
            std::unique_lock<std::mutex> lock(a.guard);
            if(!a.player.owns(id)){r.status=409;return;}
            // If a release overtakes its press, deliver the missed tap once.
            for(const auto& [seq,mask]:edges)
                if(seq>a.player.inputSequence())cmd.pad.pressed|=mask;
            a.player.control(sequence,cmd,contrast,view,after);
            if(op=="input"){r.status=204;return;}
            const auto batch=a.player.since(after);
            const int fps=int(a.player.rate()+.5);
            const auto status=a.player.latest()?a.player.latest()->status:game::Status{};
            lock.unlock();
            r.set_header("X-Game-Fps",std::to_string(fps));
            r.set_header("X-Game-Input",std::to_string(status.input));
            r.set_header("X-Game-Status",std::to_string(status.health)+","+std::to_string(status.armor)+","+std::to_string(status.ammo));
            binary(r,batch.encode(quality,sound,body.contains("contrast")),q.get_param_value("deflate")=="1");
        }catch(const std::exception&){r.status=400;json(r,{{"error","Invalid game request"}});}
    });
    auto play=[&](std::shared_ptr<Clip> clip){
        upload.clear();
        std::lock_guard<std::mutex> g(a.guard);
        a.player.stop();
        a.atlas.cancel();
        clip->start=Time::now();a.clip=std::move(clip);a.settings.power=true;
        a.recent.clear();
    };
    server.Post("/api/set",[&](const Req&q,Res&r){
        try {
            auto j=parse(q.body);
            std::lock_guard<std::mutex> serialize(writes);
            if(!apply_settings(a,j,state_file)){
                r.status=500;json(r,{{"error","Could not save settings"}});return;
            }
            if(j.contains("id") || j.contains("power") || j.contains("action"))upload.clear();
            reply(r);
        }catch(const std::exception&){r.status=400;json(r,{{"error","Invalid settings"}});}
    });
    server.Post("/api/studio",[&](const Req&q,Res&r){
        try{
            auto clip=studio(parse(q.body));
            std::lock_guard<std::mutex> serialize(writes);
            play(std::move(clip));
            reply(r);
        }catch(const std::exception&){r.status=400;json(r,{{"error","Invalid studio clip"}});}
    });
    server.Post("/api/media/start",[&](const Req&q,Res&r){
        try{
            const auto j=parse(q.body);
            keys(j,{"frames","fps","duration"});
            std::lock_guard<std::mutex> serialize(writes);
            upload.start(integer(j.at("frames"),1,MediaUpload::limit),integer(j.at("fps"),1,30),
                         integer(j.at("duration"),5,600),Time::now());
            json(r,{{"id",upload.id},{"chunk",MediaUpload::chunk}});
        }catch(const std::exception&){r.status=400;json(r,{{"error","Invalid media settings"}});}
    });
    server.Post("/api/media/chunk",[&](const Req&q,Res&r){
        std::lock_guard<std::mutex> serialize(writes);
        if(!upload.append(q.body,Time::now())){
            r.status=409;json(r,{{"error","Upload expired, replaced or out of order"}});return;
        }
        json(r,{{"received",upload.received()}});
    });
    server.Post("/api/media/(finish|cancel)",[&](const Req&q,Res&r){
        try{
            const auto j=parse(q.body);
            keys(j,{"id"});
            std::lock_guard<std::mutex> serialize(writes);
            if(!upload.matches(j.at("id").get<std::string>(),Time::now())){
                r.status=409;json(r,{{"error","Upload expired or replaced"}});return;
            }
            if(q.path=="/api/media/cancel"){
                upload.clear();json(r,{{"cancelled",true}});return;
            }
            if(!upload.complete()){r.status=409;json(r,{{"error","Missing frames"}});return;}
            play(std::move(upload.clip));
            reply(r);
        }catch(const std::exception&){r.status=400;json(r,{{"error","Invalid upload ID"}});}
    });
    server.Post("/api/logout",[](const Req&,Res&r){r.status=204;});
    if(!server.bind_to_port("127.0.0.1",port))throw std::runtime_error("Port already in use");
    std::thread watch([&]{
        while(!a.stop){
            std::this_thread::sleep_for(milliseconds(120));
            std::unique_lock<std::mutex> lock(writes,std::try_to_lock);
            if(lock)upload.expire(Time::now());
        }
        server.stop();
    });
    const bool ok=server.listen_after_bind();
    a.stop=true;
    watch.join();
    if(!ok)throw std::runtime_error("HTTP listener failed");
}
}
