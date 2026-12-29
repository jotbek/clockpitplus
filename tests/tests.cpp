#include "app.hpp"
#include "media.hpp"
#include "pwm_link.hpp"
#include "pwm_gpio.hpp"

#include <cstdio>
#include <cstring>
#include <set>
#include <stdexcept>

namespace cp {
namespace {
using namespace std::chrono;
using namespace std::chrono_literals;

void check(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error(message);
}

std::uint32_t checksum(const Frame& f) {
    std::uint32_t hash = 2166136261u;
    for (auto v : f.data) hash = (hash ^ v)*16777619u;
    return hash;
}

bool same(Color a, Color b) {
    return a.r==b.r && a.g==b.g && a.b==b.b;
}

int lit(const Frame& f) {
    int total = 0;
    for (int i = 0; i < int(f.data.size()); i += 3)
        total += (f.data[i] | f.data[i+1] | f.data[i+2]) != 0;
    return total;
}

void collection() {
    App app;
    app.url = "http://192.0.2.1:8080";
    Renderer renderer(app);
    hub75::Encoder encoder;
    hub75::Frame packed;
    const auto t = Time::now();
    std::set<std::string> ids;
    std::set<std::uint32_t> scenes;
    make_thumbs(app);
    for (auto& m : modules) {
        std::string id = m.id;
        check(ids.insert(id).second, "duplicate module " + id);
        check(app.thumbs.at(id).size()==64*64*3, id + " thumbnail length");
        app.choose(id);
        Frame first = renderer.render(t);
        Frame last;
        double us = 0;
        for (int n = 1; n <= 6; ++n) {
            auto start = Time::now();
            last = renderer.render(t + n*40ms);
            us += duration<double,std::micro>(Time::now()-start).count();
            check(lit(last)>8, id + " rendered an empty frame");
            encoder.encode(last.data, n, packed);
            check(hub75::valid(packed) && packed.peak<=80 && packed.timestamp==n,
                  id + " invalid panel output");
        }
        bool wallClock = id=="clock" || id=="daycycle";
        if (!wallClock && id!="telemetry")
            check(first.data!=last.data, id + " did not move");
        if (!wallClock) {
            app.choose(id);
            check(renderer.render(t).data==first.data, id + " failed to restart");
        }
        auto sum = checksum(last);
        check(scenes.insert(sum).second, id + " duplicates another scene");
        std::printf("%-16s %4d lit   %08x   %8.1f us/frame\n",
                    m.id, lit(last), unsigned(sum), us/6);
    }
}

void new_scenes() {
    App app;
    Renderer renderer(app);
    hub75::Encoder encoder;
    hub75::Frame packed;
    auto t = Time::now();
    for (std::string id : {"eclipse", "reef", "skyline", "santree", "koi", "planet",
                           "clockwork", "butterfly", "lighthouse", "solar",
                           "rush", "dragon", "express", "reactor", "pinball"}) {
        app.choose(id);
        std::set<std::uint32_t> frames;
        for (int ms : {0, 900, 2700, 8000, 14500, 27980, 28000, 67310, 3600000}) {
            auto image=renderer.render(t+milliseconds(ms));
            check(lit(image)>60,id+" too few lit pixels");
            encoder.encode(image.data,ms,packed);
            check(hub75::valid(packed) && packed.peak<=80,id+" unsafe panel encoding");
            frames.insert(checksum(image));
        }
        check(frames.size()>=7,id+" insufficient motion");
    }
}

void dragon_focus() {
    const auto t=Time::now();
    for(int angle:{0,90,180,270}){
        App app;
        Renderer renderer(app);
        app.choose("dragon");
        app.settings.rotation=angle;
        app.settings.autoEffect=6;
        app.target=ScreenPoint::fromScreen(4,58,angle);
        ++app.trigger;
        renderer.render(t);
        auto image=renderer.render(t+1500ms);
        // The slit moves into the tapped quadrant after
        // rotation. The next timed effect must look straight ahead.
        const auto slit=angle%180 ? image.get(27,42) : image.get(21,36);
        check(slit.r<60 && slit.b<60,
              "pupil follows the tap on the rotated display");
        check(image.get(32,32).r>148,"eye moved away from the centre");
        renderer.render(t+6s);
        image=renderer.render(t+7500ms);
        check(app.effectRemaining==3500 && image.get(32,32).r<60,
              "automatic dragon fire forgets the last tap");
    }
}

void pinball_table(){
    Frame board;
    Input in;in.id="pinball";
    std::set<std::uint32_t> scores;
    int left=0,right=0;
    for(int tick=0;tick<6000;tick+=100){
        in.ms=tick;
        pinball(board,in);
        Frame digits;
        for(int x=22;x<37;x++)for(int y=1;y<=5;y++)digits.set(x,y,board.get(x,y));
        scores.insert(checksum(digits));
        for(int x=6;x<53;x++)for(int y=8;y<55;y++){
            auto c=board.get(x,y);
            if(c.r>225 && c.g>225 && c.b>225)(x<29?left:right)++;
        }
    }
    check(scores.size()>5 && left>10 && right>10,"pinball crosses the table and scores");
    in.ms=2250;
    pinball(board,in);
    auto normal=board;
    in.boost_ms=1600;
    pinball(board,in);
    check(normal.data!=board.data,"bonus balls enter play");
    in.boost_ms=-1;
    pinball(board,in);
    check(normal.data==board.data,"pinball sampling is independent of frame order");
}

void morpho_flight() {
    Input in;in.id="butterfly";
    Frame f;
    auto image=[&](int ms,int boost=-1){
        in.ms=ms;in.boost_ms=boost;butterfly(f,in);
        return f;
    };
    struct View {int blue=0,x=0,gold=0,nectar=0;};
    auto view=[&](int ms){
        image(ms);
        View v;
        for(int x=0;x<64;x++)for(int y=0;y<64;y++){
            auto c=f.get(x,y);
            if(c.b>90&&c.b>c.r+52){v.blue++;v.x+=x;}
            if(y>=39&&c.r>205&&c.g>145&&c.b<90){v.gold++;v.nectar+=x;}
        }
        check(v.blue>25,"morpho remains visible at a distance");
        v.x/=v.blue;
        if(v.gold)v.nectar/=v.gold;
        return v;
    };
    for(int lap:{0,24600}){
        auto close=view(lap),out=view(lap+5100),across=view(lap+7600);
        check(close.blue>out.blue*2 && view(lap+24300).blue>across.blue*2,
              "morpho recedes and returns to a close-up");
        check(std::abs(out.x-across.x)>24,"flight crosses the panel");
        auto perched=view(lap+17800);
        check(perched.gold>28 && (lap?perched.nectar<31:perched.nectar>32),
              "the two approaches land on opposite sides of the meadow");
        check(view(lap+22800).gold<15,"the blossom leaves the frame after takeoff");
        auto still=image(lap+17800);
        check(still.data!=image(lap+18500).data,"the wings move on the blossom");
        check(still.data==image(lap+17800,5000).data,"a swarm returns to the landing pose");
    }
}

void atlas_flights(){
    const auto* slot=moduleFor("aurora");
    check(slot&&std::string(slot->en)=="Atlas","favorites keep the old gallery slot");
    Input in;in.id="aurora";
    Frame a,b;
    std::set<std::string> stops;
    for(int leg=0;leg<14;++leg){
        in.ms=leg*13000;
        stops.insert(atlasTour(a,in));
        in.ms+=6700;atlasTour(b,in);
        check(a.data!=b.data && lit(b)>2400,"a moving map at each stop");
        in.ms+=6299;atlasTour(b,in);
        in.ms++;atlasTour(a,in);
        int jumps=0;
        for(int x=0;x<64;x++)for(int y=0;y<53;y++)jumps+=!same(a.get(x,y),b.get(x,y));
        check(jumps<400,"smooth landing across the date line and at loop end");
    }
    check(stops.size()==14,"fourteen distinct offline cities");
    auto t=Time::now();
    AtlasFeed view;
    std::string first(32,'a'),other(32,'b'),packet=first;
    packet.append(4,'\0');packet[35]=1;
    packet.append(AtlasFeed::bytes,'\0');
    packet[36+3*(12*64+25)]=char(231);
    check(view.start(first,t)&&!view.start(other,t),"one map controller");
    check(!view.finish(first,t,true),"an empty view cannot be pinned");
    check(!view.receive(packet.substr(1),t)&&!view.receive(packet+"0",t),"exact map packet size");
    check(view.receive(packet,t+1s)&&!view.receive(packet,t+2s),"stale map frame rejected");
    check(same(view.picture()->get(25,12),{231,0,0}),"row-major map upload");
    check(view.keep(first,t+6s)&&!view.keep(other,t+6s),"heartbeat has an owner");
    check(view.finish(first,t+12s,true)&&!view.live()&&view.pinned,"pin freezes a frame in memory");
    auto original=view.pinned;
    check(view.start(other,t+13s)&&!view.receive(packet,t+13s),"old controller cannot take over");
    packet.replace(0,32,other);
    check(view.receive(packet,t+14s)&&view.picture()!=original,"new map preview");
    view.expire(t+22s);
    check(!view.live()&&view.picture()==original,"lost connection returns to previous pin");
    App app;
    app.choose("aurora");app.settings.overlay=true;
    app.settings.autoEffect=5;app.settings.slideshow=5;
    app.next_slide=t+5s;
    app.atlas=std::move(view);
    Renderer renderer(app);
    renderer.render(t);
    check(renderer.render(t+25s).data==original->data&&app.settings.id=="aurora"&&
          !app.effectRemaining,"map has no clock, auto effect or slideshow over it");
    app.choose("clockwork");
    check(!app.atlas.engaged()&&!app.atlas.picture(),"changing scene forgets the map");
}

void aquarium_life(){
    const auto *fish=moduleFor("clockwork");
    check(fish && std::string(fish->en)=="Aquarium" && std::string(fish->action)=="shark",
          "existing Clockwork playlists open Aquarium");
    Input in;in.id=fish->id;
    Frame before,diving,after;
    in.ms=4000;aquarium(before,in);
    in.boost_ms=4000;aquarium(diving,in);
    int whiteBelly=0,empty=0;
    for(int x=0;x<64;x++)for(int y=16;y<39;y++){
        whiteBelly+=same(diving.get(x,y),{190,240,255});
        empty+=same(before.get(x,y),{});
    }
    check(whiteBelly>42 && empty>550,"shark silhouette and dark swimming space");
    in.boost_ms=fish->duration_ms;aquarium(after,in);
    check(before.data==after.data,"fish return to the undisturbed timeline");
    auto overlay=before;
    drawClock(overlay,{},"clockwork",ClockStyle{});
    for(int y=40;y<64;y++)for(int x=0;x<64;x++)
        check(same(overlay.get(x,y),before.get(x,y)),"automatic clock leaves the crab visible");

    using tank::Event;
    std::set<std::uint32_t> visitors;
    for(auto e:tank::events){
        in.encounter=e;
        in.boost_ms=4000;aquarium(diving,in);
        visitors.insert(checksum(diving));
        in.boost_ms=tank::duration;aquarium(after,in);
        check(before.data==after.data,"each visitor leaves on time");
    }
    check(visitors.size()==tank::events.size(),"distinct aquarium encounters");
    in.encounter=Event::Pearl;
    for(auto [at,x]:{std::pair{2400,42},{3900,28},{5300,42}}){
        in.boost_ms=at;aquarium(diving,in);
        auto pearl=[](Color c){return c.r>=246 && c.g==255 && c.b==255;};
        check(pearl(diving.get(x,44)),"pearl reaches raised claw with or without a glint");
        check(!pearl(diving.get(53,52)),"no duplicate pearl inside clam");
    }
    in.encounter=Event::Feed;
    in.boost_ms=6500;aquarium(diving,in);
    check(same(diving.get(32,16),{255,50,123}),"shared meal ends in a heart");
    in.encounter=Event::Turtles;
    in.boost_ms=3900;aquarium(diving,in);
    check(same(diving.get(10,30),{246,255,255}),"hatchling inside bubble");
    in.boost_ms=4800;aquarium(diving,in);
    check(!same(diving.get(10,30),{246,255,255}),"bubble pops after rescue");

    App app;
    Renderer renderer(app);
    auto start=Time::now();
    auto step=[&](int ms){return renderer.render(start+milliseconds(ms));};
    app.choose("clockwork");step(0);step(1800);
    check(renderer.aquarium.playing==Event::Pearl && !app.effectRemaining,
          "the habitat stays lively with the effect timer off");
    app.settings.autoEffect=10;app.settings.speed=1.15;
    app.choose("clockwork");step(2000);step(3750);
    check(renderer.aquarium.ambient>=0,"opening visit fits in a ten second gap at 1.15x");
    std::set<Event> seen;
    for(int i=1;i<=5;i++){
        step(2000+10000*i);
        check(app.effectRemaining==tank::duration,"aquarium keeps the requested interval");
        seen.insert(app.encounter);
    }
    check(seen.size()==5,"the timed rotation includes all residents");
    app.requested=Event::Feed;++app.trigger;step(53000);
    check(app.encounter==Event::Feed,"manual visit interrupts the rotation");
    app.settings.paused=true;auto frozen=step(54000);
    check(frozen.data==step(70000).data,"pause freezes lunch");
    app.settings.paused=false;step(70020);
    app.settings.aquariumMix=false;step(80020);
    check(app.encounter==Event::Shark,"shark-only mode ignores the previous manual visit");
    app.choose("clockwork");app.settings.speed=.25;step(81000);step(89000);
    check(renderer.aquarium.ambient<0,"do not cut a slow visit short for a timer");
}

void pond_life(){
    using tank::Event;
    for(int rotation:{0,90,180,270}){
        const auto bait=tank::Bait::fromScreen(7,46,rotation);
        App tap;Renderer preview(tap);
        tap.choose("koi");tap.settings.rotation=rotation;tap.settings.overlay=false;
        tap.requested=Event::Feed;tap.target=bait;++tap.trigger;
        auto mark=preview.render(Time::now());
        check(mark.get(7,46).r>200,"tap follows panel rotation");
    }
    Input in;in.id="koi";in.ms=2740;
    Frame still,scene;
    koi(still,in);
    std::set<std::uint32_t> visitors;
    hub75::Encoder encoder;
    hub75::Frame packed;
    for(auto e:tank::pondEvents){
        in.encounter=e;
        for(int ms:{120,820,1510,2270,3340,4230,4810}){
            in.boost_ms=ms;koi(scene,in);
            encoder.encode(scene.data,ms,packed,280,160);
            check(hub75::valid(packed)&&packed.peak<=80,"pond respects the channel limit");
            if(ms==2270)visitors.insert(checksum(scene));
        }
        in.boost_ms=5000;koi(scene,in);
        check(still.data==scene.data,"a visit rejoins the pond timeline");
    }
    check(visitors.size()==tank::pondEvents.size(),"each pond visitor changes the picture");
    in.encounter=Event::Feed;
    for(int x:{0,32,63})for(int y:{0,32,63}){
        in.meal.to={float(x),float(y)};
        in.boost_ms=0;koi(scene,in);
        check(scene.get(x,y).r>200,"food lands at the tapped pixel");
        in.boost_ms=2300;koi(scene,in);
        int warm=0;
        for(int u=0;u<64;u++)for(int v=0;v<64;v++){
            auto c=scene.get(u,v);
            warm+=c.r>130 && c.g>45;
        }
        check(warm>245,"both koi stay in the pond near a bank");
    }
    App app;Renderer renderer(app);
    auto start=Time::now();
    auto step=[&](int ms){return renderer.render(start+milliseconds(ms));};
    app.settings.autoEffect=10;
    app.choose("koi");step(0);
    app.requested=Event::Frog;++app.trigger;step(100);
    check(app.encounter==Event::Frog && app.effectRemaining==5000,"frog starts on demand");
    app.requested=Event::Feed;app.target={15,48};++app.trigger;step(1700);step(2400);
    auto previous=renderer.raw;
    app.target={55,20};++app.trigger;step(2400);
    check(renderer.meal.interrupted && renderer.meal.to.x==55,"a second tap redirects the fish");
    int moved=0;
    for(int u=0;u<64;u++)for(int v=0;v<64;v++){
        auto c=previous.get(u,v);
        if(c.r>160 && c.g>80 && renderer.raw.get(u,v).r<90)moved++;
    }
    check(moved<66,"a second drop should not teleport the koi");
    step(7400);
    check(!app.effectRemaining,"feeding completes");
    step(12400);
    check(app.encounter==Event::Feed && renderer.meal.to.x==31.5f && renderer.meal.to.y==31.5f,
          "the timer still feeds in the center");
    app.choose("koi");app.settings.autoEffect=0;step(13000);step(29000);
    check(!app.effectRemaining && renderer.raw.get(31,31).g>110,
          "the frog visits naturally with the timer disabled");
}

void interactions() {
    App app;
    Renderer renderer(app);
    hub75::Encoder encoder;
    hub75::Frame packed;
    app.hardware_pwm = true;
    app.metrics.cpu_pct=39; app.metrics.ram_total_mb=416; app.metrics.ram_used_mb=170;
    app.metrics.wifi_dbm=-49; app.stats.fps=49.9;
    const auto t=Time::now();
    const auto onset=t+2050ms;
    std::set<std::string> actions;
    for (const auto& m:modules) {
        std::string id=m.id;
        check(*m.action && *m.action_en && *m.action_pl && actions.insert(m.action).second,
              id+" missing or duplicate button");
        app.choose(id);
        renderer.render(t,160);
        renderer.render(onset,160);
        auto normal=renderer.render(onset+1900ms,160);
        auto after=renderer.render(onset+milliseconds(m.duration_ms),160);
        app.choose(id);
        renderer.render(t,160);
        ++app.trigger;
        renderer.render(onset,160);
        check(app.effectRemaining==m.duration_ms,id+" initial duration");
        auto active=renderer.render(onset+1900ms,160);
        int changed=0;
        for (size_t i=0;i<active.data.size();i+=3) {
            int diff=0;
            for (int c=0;c<3;c++)
                diff+=std::abs(active.data[i+c]-normal.data[i+c]);
            if (diff>48) ++changed;
        }
        check(changed>=32,id+" button did not visibly change the frame");
        for (int level:{39,255,510}) {
            encoder.encode(active.data,1900,packed,level,160);
            check(hub75::valid(packed)&&packed.peak<=80&&packed.pulses>0,id+" effect output");
        }
        app.settings.paused=true;
        check(renderer.render(onset+2900ms,160).data==active.data &&
              app.effectRemaining==m.duration_ms-1900,id+" frozen action");
        app.settings.paused=false;
        auto finished=renderer.render(onset+1000ms+milliseconds(m.duration_ms),160);
        check(app.effectRemaining==0 && app.settings.id==id,id+" effect end");
        if (id!="clock" && id!="daycycle" && id!="pulsar" && id!="solar")
            check(after.data==finished.data,id+" did not return to the original timeline");
        ++app.trigger;
        renderer.render(onset+10s,160);
        renderer.render(onset+11s,160);
        ++app.trigger;
        renderer.render(onset+11s,160);
        check(app.effectRemaining==m.duration_ms,id+" replay");
        app.choose(id);
        check(!app.effectRemaining && !app.trigger,id+" stale action");
    }
    app.settings.playlist={"clock","rainbow"};
    app.settings.slideshow=5;
    app.settings.speed=.5;
    app.choose("clock");
    app.next_slide=t+5s;
    renderer.render(t);
    ++app.trigger;
    renderer.render(t+4s);
    renderer.render(t+6s);
    check(app.settings.id=="clock" && app.effectRemaining==4000,"slideshow interrupted a slow action");
    renderer.render(t+14s);
    renderer.render(t+14020ms);
    check(app.settings.id=="rainbow" && !app.effectRemaining,"slideshow did not resume");
}

void automatic_effects(){
    App app;
    Renderer render(app);
    auto t=Time::now();
    auto step=[&](int ms){render.render(t+milliseconds(ms));};
    app.choose("tunnel");step(0);step(60000);
    check(!app.autoRemaining&&!app.effectRemaining,"auto effects default off");
    app.settings.autoEffect=10;
    app.settings.speed=2;
    step(60100);step(70099);
    check(app.autoRemaining==1&&!app.effectRemaining,"timer uses real seconds");
    step(70100);
    check(app.autoRemaining==10000&&app.effectRemaining==4000,"auto boost begins");
    ++app.trigger;step(70600);
    check(app.autoRemaining==10000&&app.effectRemaining==4000,"manual press resets interval");
    step(73000);app.settings.paused=true;step(73020);step(99900);
    check(app.autoRemaining==7600,"pause preserves interval");
    app.settings.paused=false;step(100000);step(101000);
    app.settings.brightness=0;step(101100);step(122000);
    check(app.autoRemaining==6600,"black screen suspends interval");
    app.settings.brightness=255;step(122100);
    app.settings.power=false;step(122120);step(180000);
    app.settings.power=true;step(180010);
    check(app.autoRemaining==6600,"power switch suspends interval");
    auto clip=std::make_shared<Clip>();
    clip->start=t+181s;clip->duration=5;clip->frames.resize(1);
    app.clip=clip;step(181000);step(185000);step(186000);
    check(!app.clip&&app.autoRemaining==6600&&!app.effectRemaining,"Studio suspends timer");
    step(192600);check(app.effectRemaining==4000,"auto effects resume after Studio");
    app.settings.effectOverrides={{"clock",0},{"pulsar",5}};
    app.choose("clock");step(192620);step(202620);
    check(!app.autoRemaining&&!app.effectRemaining,"explicit scene opt-out");
    app.settings.speed=.25;app.choose("pulsar");step(203000);step(208000);
    check(app.effectRemaining==7700,"short scene override");
    step(213000);check(app.effectRemaining==6450&&app.autoRemaining==5000,"busy slot skipped");
    app.settings.effectOverrides.clear();step(213100);
    check(app.autoRemaining==10000,"restore global interval");
    step(313100);check(app.effectRemaining==7700,"no backlog after a delayed frame");
    app.settings.autoEffect=0;step(313120);
    check(!app.autoRemaining&&app.effectRemaining>0,"disabling timer lets an action finish");
    app.settings.autoEffect=5;app.settings.speed=1;
    app.choose("clock");step(320000);step(325017);
    check(app.effectRemaining==5000&&app.autoRemaining==5000,"late start gets a full interval");
    step(330005);step(330018);
    check(app.effectRemaining==5000,"frame jitter must not drop every other action");
    app.settings.playlist={"clock","rainbow"};app.settings.slideshow=8;
    app.choose("clock");app.next_slide=t+348s;
    step(340000);step(345000);step(348000);
    check(app.effectRemaining==2000&&app.settings.id=="clock","slideshow waits for running action");
    step(350000);step(350020);
    check(!app.effectRemaining&&app.settings.id=="rainbow"&&app.autoRemaining==5000,
          "repeating action must not starve an overdue slideshow");
}

void solar_trip(){
    tour::Route route;
    check(route.sample(0)==0 && route.sample(tour::cycle)==0,"tour loop");
    int now=0;
    std::set<std::uint32_t> stops;
    for(int p=0;p<=8;p++){
        auto current=route.sample(now);
        route.advance(now);
        check(route.sample(now)==current,"no jump cut on navigation");
        now+=tour::Route::jump;
        const auto arrival=route.sample(now);
        check(arrival==tour::landing(p%8),"next planet in orbital order");
        Input in;in.id="solar";in.ms=arrival+2700;
        Frame frame;solar(frame,in);
        check(lit(frame)>340,"solar close-up");
        if(p<8)check(stops.insert(checksum(frame)).second,"eight distinct planets");
    }
    route={};route.advance(500);route.advance(700);
    check(route.sample(700+tour::Route::jump)==tour::landing(1),"advance a second time in transit");
    App app;Renderer render(app);app.choose("solar");auto t=Time::now();
    auto opening=render.render(t);
    ++app.trigger;render.render(t+100ms);render.render(t+4100ms);
    check(render.route.sample(render.elapsed)==tour::landing(0)+1800,"retain landing after effect");
    app.choose("solar");check(opening.data==render.render(t+4200ms).data,"restart at overview");

    // The automatic clock must leave both the stop indicator and every
    // caption intact, including the longer name of the opening map.
    std::tm when{};when.tm_hour=20;when.tm_min=12;
    for(int p=-1;p<8;p++){
        Input in;in.id="solar";in.ms=p<0?300:tour::landing(p)+3000;
        Frame scene;solar(scene,in);
        if(p>=0)check(same(scene.get(17+p*4,54),{255,250,203}),"active planet marker");
        for(auto font:{"pixel","mono","segment"})for(int size=0;size<=4;++size){
            ClockStyle style;style.font=font;style.size=size;
            Frame out=scene;
            auto bounds=drawClock(out,when,"solar",style);
            check(bounds.h<=24 && out.data!=scene.data,"solar overlay along top edge");
            bool intact=true;
            for(int y=53;y<64;y++)for(int x=0;x<64;x++)
                intact&=same(out.get(x,y),scene.get(x,y));
            check(intact,"solar clock must preserve the marker and title");
        }
    }
}

void flights() {
    App app;
    Renderer renderer(app);
    auto t = Time::now();
    // FNV-1a of the original Python Tunnel(64,64) column-major RGB buffers.
    // Cover all four materials, period wrap and the complete boost timeline.
    app.choose("tunnel");
    const std::pair<int, std::uint32_t> frames[] = {
        {0,0xf415d573u}, {10000,0xc0d09452u}, {16700,0xe919497fu},
        {25000,0xfb5920d7u}, {32000,0xf415d573u}
    };
    for (auto [ms, expected] : frames)
        check(checksum(renderer.render(t+milliseconds(ms)))==expected,
              "tunnel reference at " + std::to_string(ms) + " ms");
    ++app.trigger;
    check(checksum(renderer.render(t+32s))==frames[0].second, "boost start pose");
    check(checksum(renderer.render(t+34s))==0x17b59d01u, "boost midpoint");
    check(checksum(renderer.render(t+36s))==0x484790d4u, "boost rejoin");

    app.choose("pulsar");
    renderer.render(t);
    Frame pose = renderer.render(t+2100ms);
    ++app.trigger;
    check(renderer.render(t+2100ms).data==pose.data, "portal start pose");
    Frame portal = renderer.render(t+5100ms);
    check(renderer.render(t+21100ms).data==portal.data, "portal period");
    app.choose("pulsar");
    renderer.render(t);
    check(renderer.render(t+5100ms).data!=portal.data, "manual portal activation");
}

void festive(){
    App app;
    Renderer renderer(app);
    auto t=Time::now();
    app.choose("santree");
    const auto first=renderer.render(t);
    const auto turn=renderer.render(t+3750ms);
    check(lit(first)<2800 && lit(turn)<2800,"Christmas tree has a true black backdrop");
    int motion=0;
    for(int x=12;x<52;x++)for(int y=15;y<51;y++){
        const auto a=first.get(x,y),b=turn.get(x,y);
        motion+=std::abs(a.r-b.r)+std::abs(a.g-b.g)+std::abs(a.b-b.b)>80;
    }
    check(motion>220,"Christmas tree rotates across the center");
    check(renderer.render(t+120s).data==first.data,"seamless tree cycle");
    auto ordinary=renderer.render(t+122s);
    auto after=renderer.render(t+125s);
    app.choose("santree");
    renderer.render(t+130s);
    ++app.trigger;
    renderer.render(t+130s);
    const auto wave=renderer.render(t+132s);
    check(wave.data!=ordinary.data,"Christmas light show");
    check(renderer.render(t+135s).data==after.data,"light show returns to continuous rotation");
    hub75::Encoder encoder;
    hub75::Frame packed;
    encoder.encode(wave.data,1,packed,510,160);
    check(hub75::valid(packed)&&packed.peak<=80,"Christmas light show at full exposure");
    // Verify the actual pins in both halves, including channels split between
    // pulses. The RGB preview alone cannot show holes from quantization.
    for(int ms=0;ms<120000;ms+=3750){
        Input input;
        input.ms=ms;
        if(ms%15000==3750)input.boost_ms=2200;
        for(int level : {32,39,51,64,255,510}){
            input.stable_channel=hub75::stableChannel(level,160);
            Frame tree;
            christmas(tree,input);
            encoder.encode(tree.data,ms,packed,level,160);
            check(hub75::valid(packed) && packed.peak<=80,"Christmas scan peak");
            int holes=0,leaks=0;
            for(int y=0;y<64;y++){
                hub75::Word channels=0;
                for(int c=0;c<3;c++)channels|=hub75::bit(hub75::lines[(y/32)*3+c]);
                for(int x=0;x<64;x++){
                    hub75::Word bits=0;
                    for(const auto& plane:packed.rows){
                        const auto& row=plane[y%32];
                        for(int part=0;part<row.parts();part++)bits|=row.mask[part][x];
                    }
                    const bool on=(bits&channels)!=0;
                    if(y>=14 && y<49 && std::abs(x-31.5)<(y-10)*.413-.25 && !on)++holes;
                    if(on && same(tree.get(x,y),{}))++leaks;
                }
            }
            check(!holes && !leaks,"Christmas foliage stays solid against black");
        }
    }
    app.hardware_pwm=true;
    app.choose("santree");
    renderer.render(t+140s,160);
    auto angle=renderer.render(t+146692ms,160);
    app.settings.paused=true;
    app.settings.brightness=39;
    auto dim=renderer.render(t+147s,160);
    check(dim.data!=angle.data && renderer.outputBrightness==39,"relight a paused tree");
    check(dim.data==renderer.render(t+149s,160).data,"paused shadows stay still");
    app.settings.brightness=255;
    check(angle.data==renderer.render(t+150s,160).data,"restore exact branch positions");
    Input sameAngle;
    sameAngle.ms=6692;
    Frame unchanged;
    christmas(unchanged,sameAngle);
    check(angle.data==unchanged.data,"brightness at normal exposure is unchanged");
}

void controls() {
    App app;
    Renderer renderer(app);
    auto t = Time::now();
    app.choose("rainbow");
    Frame base = renderer.render(t);
    check(checksum(base)==0xc63e7d11u, "rainbow reference");
    auto bytes = rgb_bytes(base);
    check(bytes.size()==base.data.size(), "preview length");
    app.settings.paused = true;
    check(renderer.render(t+2s).data==base.data, "pause");
    for (int rotation : {90,180,270}) {
        app.settings.rotation = rotation;
        Frame out = renderer.render(t+2s);
        for (int x = 0; x < 64; ++x) for (int y = 0; y < 64; ++y) {
            int u = x, v = y;
            for (int angle = 0; angle < rotation; angle += 90) {
                int old = u;
                u = 63-v;
                v = old;
            }
            auto c = base.get(x,y);
            int offset = 3*(64*y+x);
            auto raw = reinterpret_cast<const unsigned char*>(bytes.data()+offset);
            if (!same(out.get(u,v),c) || !same(Color(raw[0],raw[1],raw[2]),c))
                throw std::runtime_error("rotation or preview RGB layout");
        }
    }
    app.settings.rotation = 0;
    app.settings.brightness = 85;
    Frame dim = renderer.render(t+3s);
    check(app.preview.data==base.data, "preview before brightness control");
    for (std::size_t i = 0; i < dim.data.size(); ++i)
        if (dim.data[i]!=(base.data[i]+1)/3) throw std::runtime_error("brightness");
    app.hardware_pwm=true;
    check(renderer.render(t+3s).data==base.data && renderer.outputBrightness==85,
          "PWM keeps the unscaled RGB frame and brightness together");
    app.hardware_pwm=false;
    app.settings.brightness = 255;
    app.settings.power = false;
    check(lit(renderer.render(t+4s))==0, "power off");
    app.settings.power = true;
    app.settings.paused = false;
    app.settings.speed = 2;
    renderer.render(t+4100ms);
    check(renderer.elapsed==200, "resume and playback speed");
    app.settings.overlay = true;
    Frame clock = renderer.render(t+4100ms);
    check(same(clock.get(31,28),Color(49,255,158)) && same(clock.get(6,22),{}),
          "central clock and contrast margin");
    for (const char* id : {"spiral", "pulsar", "tunnel"}) {
        app.choose(id);
        Frame corners = renderer.render(t);
        int hours = 0, minutes = 0;
        for (int x = 0; x < 18; ++x) for (int y = 0; y < 14; ++y) {
            hours += same(corners.get(x,y),Color(105,220,255));
            minutes += same(corners.get(46+x,50+y),Color(255,172,46));
        }
        check(hours >= 20 && minutes >= 20, std::string(id) + " corner clock");
    }
    app.settings.playlist = {"aurora","terrain"};
    app.settings.slideshow = 8;
    app.choose("terrain");
    app.next_slide = t + 8s;
    renderer.render(t+7999ms);
    check(app.settings.id=="terrain", "early slide");
    renderer.render(t+8s);
    check(app.settings.id=="aurora", "playlist wrap");
}

void slideshow_positions(){
    App app;
    Renderer renderer(app);
    auto& s=app.settings;
    s.overlay=s.details.date.enabled=s.details.weather.enabled=true;
    s.clock.size=1;s.clock.font="segment";
    app.weather={2,12.5,true,false,std::time(nullptr)};
    s.playlist={"rainbow","tunnel","koi"};
    s.slideshow=5;
    const Positions base(s.clock,s.details);
    auto left=base,right=base;
    left.time={"stacked",0,50};left.date={false,100,0};left.weather={false,100,100};
    right.time={"inline",100,100};right.date={false,0,0};right.weather={false,100,0};
    const auto table=std::make_shared<const PositionMap>(PositionMap{{"rainbow",left},{"koi",right}});
    s.positions=table;
    app.choose("rainbow");
    const auto display=[&](const std::string& id,const Positions& layout,Time::time_point now){
        const auto frame=renderer.render(now);
        check(s.id==id && app.clockScene==id,"slideshow module "+id);
        auto expected=app.clockBackground;
        auto style=s.clock;auto details=s.details;
        layout.apply(style,details);
        drawClock(expected,app.clockTime,id,style,true,app.clockMillis,-1,details,app.weather);
        check(frame.data==expected.data,"slideshow time, weather and date for "+id);
        check(Positions(s.clock,s.details)==base && s.positions==table,"slides preserve saved positions");
    };
    display("rainbow",left,Time::now());
    display("tunnel",base,app.next_slide);
    display("koi",right,app.next_slide);
    display("rainbow",left,app.next_slide);
}

void preview_buffer() {
    PreviewBuffer buffer;
    Frame f;
    auto publish=[&](int n){
        f.set(0,0,Color(n,0,0));
        buffer.push(f,Time::time_point{}+n*20ms);
    };
    check(buffer.since(0).frames.empty(),"no preview before first render");
    publish(0);
    auto initial=buffer.since(0);
    check(initial.reset && initial.frames.size()==1,"instant first preview");
    publish(1);
    check(buffer.since(initial.cursor).frames.empty(),"no duplicate in a 40 ms slot");
    for(int n=2;n<=16;++n)publish(n);
    auto batch=buffer.since(initial.cursor);
    check(!batch.reset && batch.frames.size()==8,"last eight frames available");
    for(int i=0;i<8;i++)
        check(batch.frames[i].get(0,0).r==2*(i+1),"preview frame order");
    auto second=buffer.since(batch.cursor-2);
    check(second.frames.size()==2 && second.frames.back().data==batch.frames.back().data,
          "independent preview cursors");
    publish(18);
    for(auto after:{initial.cursor,batch.cursor+50}){
        auto late=buffer.since(after);
        check(late.reset && late.frames.size()==1 && late.frames[0].get(0,0).r==18,
              "resynchronize a slow or restarted preview");
    }
    auto previous=buffer.since(0).cursor;
    buffer.clear();publish(19);
    auto cut=buffer.since(previous);
    check(cut.reset && cut.frames.size()==1 && cut.frames[0].get(0,0).r==19,
          "a cut forgets the previous scene");
    publish(40);
    check(buffer.since(cut.cursor).reset,"resync after a gap");
}

void studio() {
    App app;
    Renderer renderer(app);
    auto t = Time::now();
    app.choose("spiral");
    renderer.render(t);
    Frame before = renderer.render(t+1s);
    auto clip = std::make_shared<Clip>();
    clip->start = t+1s;
    clip->duration = 1;
    clip->delay_ms = 200;
    clip->frames.resize(2);
    clip->frames[0].set(1,2,{29,43,98});
    clip->frames[1].set(62,61,{212,44,12});
    app.clip = clip;
    for (int ms : {0,199,200,399,400,999}) {
        auto frame = renderer.render(clip->start+milliseconds(ms));
        check(frame.data==clip->frames[ms/200%2].data, "studio frame timing");
    }
    check(renderer.render(t+2s).data==before.data && !app.clip, "studio timeout and restore");
    auto message = std::make_shared<Clip>();
    message->start = t+2s;
    message->duration = 1;
    message->text = "ŁÓDŹ";
    app.clip = message;
    check(lit(renderer.render(t+2s))>100, "studio UTF-8 message");
    check(renderer.render(t+3s).data==before.data && !app.clip, "message timeout");
    MediaUpload upload;
    upload.start(300,15,600,t);
    check(!upload.complete() && upload.matches(upload.id,t+59s),"pending clip");
    upload.expire(t+60s);
    check(!upload.clip && upload.id.empty(),"release stalled uploads");
    upload.start(15,15,600,t);
    for(int i=0;i<15;++i){
        std::string bytes=upload.id+std::string(2,'\0');
        bytes[33]=char(i);
        bytes.resize(MediaUpload::header+MediaUpload::frameSize,0);
        bytes[MediaUpload::header+3*(64*11+57)]=char(i+1);
        check(upload.append(bytes,t+seconds(i)),"append frame");
    }
    check(upload.complete(),"ready to play");
    upload.clip->start=t+3s;
    app.clip=upload.clip;
    upload.clear();
    for(int ms:{0,66,67,133,134,999,1000,599999}){
        auto frame=renderer.render(t+3s+milliseconds(ms));
        check(frame.get(57,11).r==1+ms*15/1000%15,"exact media timing and orientation");
    }
    check(renderer.render(t+603s).data==before.data && !app.clip,"media auto-restore");
}

void clock_styles() {
    std::tm time{};
    time.tm_hour=18;time.tm_min=43;time.tm_sec=25;
    Frame original;
    original.clear({40,80,120});
    ClockStyle style;
    for(auto layout:{"inline","stacked"})for(int size=0;size<=4;++size)
        for(int x:{0,50,100})for(int y:{0,50,100}){
            std::set<std::uint32_t> faces;
            for(auto font:{"pixel","mono","segment"}){
                style.layout=layout;style.size=size;style.font=font;style.x=x;style.y=y;
                Frame sample=original;
                auto box=drawClock(sample,time,"aurora",style);
                check(box.x>=0 && box.y>=0 && box.w+box.x<=64 && box.h+box.y<=64,
                      "clock fits every alignment");
                if(!x)check(box.x==0,"left clock alignment");
                if(!y)check(box.y==0,"top clock alignment");
                if(x==100)check(box.x+box.w==64,"right clock alignment");
                if(y==100)check(box.y+box.h==64,"bottom clock alignment");
                int hours=0,minutes=0;
                for(int u=0;u<64;++u)for(int v=0;v<64;++v){
                    auto c=sample.get(u,v);
                    if(u<box.x || u>=box.x+box.w || v<box.y || v>=box.y+box.h)
                        check(same(c,original.get(u,v)),"clock stays inside bounds");
                    hours+=same(c,{105,220,255});
                    minutes+=same(c,{255,172,46});
                }
                check(hours>0 && minutes>0,"clock must show both digit pairs");
                faces.insert(checksum(sample));
            }
            check(faces.size()==3,"fonts have distinct glyphs");
        }
    for(auto scene:{"clock","tunnel","aurora"}){
        style=ClockStyle{};
        style.opacity=0;
        Frame layer=original;
        drawClock(layer,time,scene,style);
        check(std::string(scene)=="clock"?lit(layer)==0:layer.data==original.data,"invisible clock");
    }
    style=ClockStyle{};style.layout="inline";style.opacity=50;style.backdrop=50;
    Frame blended=original;
    drawClock(blended,time,"aurora",style);
    check(same(blended.get(6,22),{30,60,90}),"independent backdrop opacity");
    check(same(blended.get(31,28),mix(original.get(31,28),{49,255,158},.5f)),
          "clock digits blend directly with source");
    style.backdrop=0;
    Frame transparent=original;
    drawClock(transparent,time,"aurora",style);
    check(same(transparent.get(6,22),original.get(6,22)),"transparent backdrop");
}

void conditions_and_calendar(){
    constexpr std::int64_t now=1780000000;
    const auto sample=parseWeather(
        R"({"current":{"temperature_2m":-4.25,"weather_code":71,"is_day":0,"time":1779999500}})",now);
    check(sample.available()&&!sample.day&&sample.celsius==-4.25&&sky(sample.code)==Sky::Snow,
          "current Open-Meteo reading");
    for(auto fields:{
        R"({"temperature_2m":null,"weather_code":0,"is_day":1,"time":1780000000})",
        R"({"temperature_2m":12,"weather_code":4,"is_day":1,"time":1780000000})",
        R"({"temperature_2m":12,"weather_code":3,"is_day":2,"time":1780000000})",
        R"({"temperature_2m":12,"weather_code":3,"is_day":1,"time":1779990000})",
        R"({"temperature_2m":12,"weather_code":3,"is_day":1,"time":1780000400})",
        R"({"temperature_2m":12,"weather_code":"3","is_day":1,"time":1780000000})",
        R"({})","!"})
        check(!parseWeather(std::string("{\"current\":")+fields+"}",now).available(),
              "ignore invalid, stale or future weather observations");

    App app;
    app.weather=sample;
    app.weather.observed=std::time(nullptr)-3800;
    check(!app.currentWeather().available(),"old weather disappears even while offline");
    app.weather.observed=std::time(nullptr)-1200;app.weather.stale=true;
    check(app.currentWeather().stale,"retain a flagged recent reading on a failed refresh");

    std::tm time{};
    time.tm_year=126;time.tm_mon=10;time.tm_mday=26;time.tm_wday=4;
    time.tm_hour=23;time.tm_min=59;
    Details d;ClockStyle clock;
    d.weather.face=true;
    hub75::Encoder encoder;
    hub75::Frame packed;
    for(const auto face:{"horizon","orbit","metro","classic"}){
        clock.face=face;
        std::set<std::uint32_t> codes;
        for(int code:{-1,0,2,3,45,51,63,71,95}){
            Frame f;
            drawClock(f,time,"clock",clock,false,540,-1,d,Weather{code,-12.1,false});
            check(codes.insert(checksum(f)).second,"distinct weather icons on "+clock.face);
            encoder.encode(f.data,0,packed,510,160);
            check(hub75::valid(packed)&&packed.peak<=80,"weather fits the panel budget");
        }
        Frame day,night,hidden;
        drawClock(day,time,"clock",clock,false,540,-1,d,Weather{0,7,true});
        drawClock(night,time,"clock",clock,false,540,-1,d,Weather{0,7,false});
        check(day.data!=night.data,"day and night weather symbols");
        d.date.face=false;
        drawClock(hidden,time,"clock",clock,false,540,-1,d,Weather{0,7,false});
        check(hidden.data!=night.data,"the clock can hide its calendar");
        d.date.face=true;
    }

    d.weather.enabled=true;
    Frame blank,base;base.clear({21,37,62});
    for(int x:{0,100})for(int y:{0,100})for(int size:{1,2})for(auto unit:{"C","F","icon"}){
        d.units=unit;
        d.weather.automatic=false;d.weather.x=x;d.weather.y=y;d.weather.size=size;
        Frame f=base;
        const auto box=drawClock(f,time,"butterfly",clock,true,0,-1,d,Weather{95,-77,false},false,Layer::Weather);
        check(f.data!=base.data && box.x>=0&&box.y>=0&&box.x+box.w<=64&&box.y+box.h<=64,
              "weather without time and a signed temperature at each corner");
        for(int i=0;i<64;i++)for(int j=0;j<64;j++)
            if(i<box.x||j<box.y||i>=box.x+box.w||j>=box.y+box.h)
                check(same(f.get(i,j),base.get(i,j)),"weather stays within its drag bounds");
    }
    d.weather.opacity=0;
    Frame f=base;
    drawClock(f,time,"butterfly",clock,true,0,-1,d,sample,false);
    check(f.data==base.data,"zero opacity leaves no shade or icons");
    d.date.enabled=true;
    std::set<std::uint32_t> labels;
    for(auto format:{"dmy","dot","mdy"}){
        d.format=format;
        f=blank;
        drawClock(f,time,"butterfly",clock,true,0,-1,d,sample,false);
        check(lit(f)>20&&labels.insert(checksum(f)).second,"independent calendar formats");
    }
    d=Details{};d.date.enabled=d.weather.enabled=true;
    auto date=drawClock(blank,time,"butterfly",clock,true,0,-1,d,sample,true,Layer::Date);
    auto weather=drawClock(blank,time,"butterfly",clock,true,0,-1,d,sample,true,Layer::Weather);
    check(date.x==0&&date.y>45&&weather.x>18&&weather.y==0,"Auto avoids both halves of a split clock");
}

void standalone_clocks(){
    ClockStyle style;
    std::tm time{};
    time.tm_hour=23;time.tm_min=59;time.tm_sec=59;
    time.tm_mon=11;time.tm_mday=31;time.tm_wday=4;
    std::set<std::uint32_t> faces;
    Frame animation;
    animation.clear({140,80,40});
    drawClock(animation,time,"tunnel",style);
    hub75::Encoder encoder;
    hub75::Frame packed;
    for(auto name:{"horizon","orbit","metro","classic"}){
        style.face=name;
        Frame face,sub,midnight;
        drawClock(face,time,"clock",style,false,123);
        drawClock(sub,time,"clock",style,false,875);
        check(lit(face)>150 && faces.insert(checksum(face)).second,"distinct clock faces");
        Input in;in.id="clock";in.local=time;in.boost_ms=1800;
        Frame show;reaction(show,in);
        drawClock(show,time,"clock",style,true,123,in.boost_ms);
        check(show.data!=face.data,"light sweep changes every face");
        if(style.face!="classic")check(face.data!=sub.data,"continuous seconds indicator");
        std::tm day{};day.tm_wday=5;day.tm_mday=1;
        drawClock(midnight,day,"clock",style);
        check(lit(midnight)>150 && face.data!=midnight.data,"clock rolls over at midnight");
        for(int level:{39,255,510}){
            encoder.encode(face.data,0,packed,level,160);
            check(hub75::valid(packed)&&packed.peak<=80&&packed.pulses>0,"safe clock mask");
        }
        Frame layer;
        layer.clear({140,80,40});
        drawClock(layer,time,"tunnel",style);
        check(layer.data==animation.data,"standalone face leaves animation overlay unchanged");
    }
}

void telemetry() {
    App app;
    Renderer renderer(app);
    auto t = Time::now();
    app.choose("telemetry");
    std::set<std::uint32_t> pages;
    for (int page = 0; page < 9; ++page) {
        auto frame = renderer.render(t+page*4s);
        check(pages.insert(checksum(frame)).second, "telemetry page cycle");
        if (page && page!=7) {
            int pixels = 0;
            for (int y = 16; y < 30; ++y)
                for (int x = 0; x < 64; ++x) pixels += frame.get(x,y).r>0;
            check(pixels==40, "unavailable telemetry should show two dashes");
        }
    }
    app.metrics.temp_c = 52.3;
    auto cpu = renderer.render(t+40s);
    check(!pages.count(checksum(cpu)), "CPU temperature update");

    app.metrics.rx_kbps = 12345;
    app.metrics.tx_kbps = 165;
    auto wifi = renderer.render(t+52s);
    check(checksum(wifi)==checksum(renderer.render(t+55s)), "Wi-Fi rates should fit without scrolling");
    for (int y=43; y<59; ++y)
        for (int x : {0,1,62,63})
            check(same(wifi.get(x,y),{}), "Wi-Fi text clipped");

    app.metrics.ip = "192.0.2.123";
    auto first = checksum(renderer.render(t+68s));
    check(first==checksum(renderer.render(t+68400ms)), "hold start of IP");
    auto last = checksum(renderer.render(t+71600ms));
    check(first!=last && last==checksum(renderer.render(t+71900ms)), "scroll and hold end of IP");
}

// Inject a missing rising edge, without ever touching the Pi GPIO.
struct TestBus {
    hub75::Word pins=hub75::OE, mismatch=hub75::CLK;
    int enables=0,latches=0;
    bool badMode=false,stuck=false,pulseFault=false,missLatch=false;
    bool pulse(unsigned) {
        if(pulseFault)return false;
        clear(hub75::OE); set(hub75::OE);
        return true;
    }
    void set(hub75::Word mask){
        pins|=mask;
        if(mask&hub75::LAT)++latches;
    }
    void clear(hub75::Word mask){
        pins&=~mask;
        if(mask&hub75::OE)++enables;
    }
    hub75::Word level() const {
        if(missLatch && (pins&hub75::LAT))return pins&~hub75::LAT;
        return (pins&hub75::CLK)?pins^mismatch:pins;
    }
    void blank(){pins=hub75::OE|(stuck?hub75::LAT:0);}
    bool ready() const {return !badMode;}
};

template<hub75::ShiftClock timing>
void fault_handling() {
    hub75::Encoder encoder;
    hub75::Frame packed;
    Frame source;
    source.set(0,0,{255,0,0});
    encoder.encode(source.data,0,packed);
    hub75::ScanGuard guard;
    hub75::ScanFault fault;
    using hub75::Result;
    TestBus bus;
    const auto now=Time::now();
    volatile std::sig_atomic_t stop=0;
    check(guard.refresh<timing>(bus,packed,stop,fault,now)==Result::dropped,"discard incomplete shift");
    check(bus.level()==hub75::OE && !bus.enables && !bus.latches && guard.errors==1 &&
          fault.column==0 && (fault.expected^fault.actual)==hub75::CLK,"blank before latch");
    bus.mismatch=0;
    check(guard.refresh<timing>(bus,packed,stop,fault,now+12ms)==Result::displayed &&
          bus.enables==2 && bus.latches==2,"restart whole scan");
    bus.mismatch=hub75::CLK;
    check(guard.refresh<timing>(bus,packed,stop,fault,now+6s)==Result::dropped,"isolated missed clock");
    check(guard.refresh<timing>(bus,packed,stop,fault,now+7s)==Result::locked,"repeated clock fault");
    bus.mismatch=0;
    check(guard.refresh<timing>(bus,packed,stop,fault,now+20s)==Result::locked && bus.enables==2,
          "never resume after a persistent fault");
    for (auto error : {hub75::OE,hub75::RED,hub75::LAT,hub75::ADDR}) {
        TestBus fake; fake.mismatch=error;
        check(hub75::ScanGuard{}.refresh<timing>(fake,packed,stop,fault,now)==Result::locked &&
              !fake.enables,"unexpected shift levels must lock");
    }
    TestBus latch;
    latch.mismatch=0;
    latch.missLatch=true;
    hub75::ScanGuard latchGuard;
    check(latchGuard.refresh<timing>(latch,packed,stop,fault,now)==Result::dropped &&
          latch.latches==1 && !latch.enables && latch.level()==hub75::OE,
          "never enable a row after missing a latch");
    latch.missLatch=false;
    check(latchGuard.refresh<timing>(latch,packed,stop,fault,now+15ms)==Result::displayed &&
          latch.enables==2 && latch.latches==3,"replace the suspect latch with a complete row");
    latch.missLatch=true;
    check(latchGuard.refresh<timing>(latch,packed,stop,fault,now+1s)==Result::locked &&
          latch.enables==2,"repeated latch faults lock output");
    // A read immediately after clearing LAT may still return its old level.
    // The full settling time must follow that read, with OE inactive.
    struct DelayedClear : TestBus {
        int lag=1;
        mutable int pending=0;
        void clear(hub75::Word mask){
            if((mask&pins&hub75::LAT)!=0)pending=lag;
            TestBus::clear(mask);
        }
        hub75::Word level()const{
            if(pending>0){--pending;return pins|hub75::LAT;}
            return TestBus::level();
        }
    };
    DelayedClear posted;
    posted.mismatch=0;
    check(hub75::ScanGuard{}.refresh<timing>(posted,packed,stop,fault,now)==Result::displayed &&
          posted.enables==2 && posted.latches==2 && !posted.pending,
          "drain the falling LAT write before timing the settled low sample");
    DelayedClear high;
    high.mismatch=0;
    high.lag=2;
    check(hub75::ScanGuard{}.refresh<timing>(high,packed,stop,fault,now)==Result::locked &&
          high.enables==0 && high.latches==1 && high.pins==hub75::OE &&
          std::string(fault.phase)=="enable-check" && (fault.expected^fault.actual)==hub75::LAT,
          "a high LAT after settling still locks before exposure");
    for(bool badMode : {false,true}){
        TestBus fake; fake.badMode=badMode; fake.stuck=!badMode;
        check(hub75::ScanGuard{}.refresh<timing>(fake,packed,stop,fault,now)==Result::locked,
              "unstable bus cannot resume");
    }
    TestBus failedTimer;
    failedTimer.mismatch=0;
    failedTimer.pulseFault=true;
    check(hub75::ScanGuard{}.refresh<timing>(failedTimer,packed,stop,fault,now)==Result::locked &&
          failedTimer.level()==hub75::OE && !failedTimer.enables,"timer failure must blank");
    packed.peak=hub75::PEAK+1;
    check(hub75::ScanGuard{}.refresh<timing>(bus,packed,stop,fault,now)==Result::locked &&
          bus.enables==2,"reject invalid frame before scan");
}

void readback_shift() {
    using namespace hub75;
    struct Monitor : TestBus {
        int edges=0;
        Word setupError=0;
        bool lowFirst=true;
        std::vector<Word> words;
        void set(Word mask) {
            if(mask&CLK){
                if((pins&(OE|CLK|LAT))!=OE)lowFirst=false;
                words.push_back(pins&(ADDR|DATA));
                ++edges;
            }
            TestBus::set(mask);
        }
        Word level()const{
            return TestBus::level()^((pins&CLK)?0:setupError);
        }
    };
    using Mode=hub75::ShiftClock;
    for (auto scene:{"colorvortex","rainbow"}) {
        Input in;in.id=scene;in.ms=2187;
        cp::Frame source;
        motion(source,in);
        Encoder encoder;
        hub75::Frame frame;
        encoder.encode(source.data,0,frame,231,160);
        check(frame.pulses>=120 && frame.peak<=80,"full-screen scan regression fixture");
        Monitor slow,fast;
        slow.mismatch=fast.mismatch=0;
        ScanFault fault;
        volatile std::sig_atomic_t stop=0;
        check(scan<Mode::timed>(slow,frame,stop,fault) && scan<Mode::readback>(fast,frame,stop,fault),
              "both shift modes display complete frames");
        check(fast.lowFirst && fast.words==slow.words && fast.edges==frame.pulses*64 &&
              fast.enables==frame.pulses && fast.latches==frame.pulses,"identical clock edges and data");
        for(Word signal:{OE,CLK,LAT,RED,GREEN,BLUE,ADDR}){
            Monitor bad;
            bad.mismatch=0;bad.setupError=signal;
            ScanGuard guard;
            check(guard.refresh<Mode::readback>(bad,frame,stop,fault,Clock::now())==Result::locked &&
                  !bad.edges && !bad.enables && !bad.latches && bad.pins==OE &&
                  std::string(fault.phase)=="setup","bad data before rising edge locks output");
        }
    }
}

void pwm_link() {
    static_assert(hub75::pwmTicks(nullptr)==20 && hub75::pwmTicks("2")==20);
    static_assert(hub75::pwmTicks("3")==30 && hub75::pwmTicks("4")==40);
    static_assert(hub75::pwmTicks("6")==60 && hub75::pwmTicks("8")==80);
    static_assert(hub75::pwmTicks("16")==160 && !hub75::pwmTicks("160") && !hub75::pwmTicks("15"));
    static_assert(hub75::brightnessLimit(80)==255 && hub75::brightnessLimit(160)==510);
    check(hub75::readCeiling(hub75::greeting(160))==160, "extended PWM handshake");
    static_assert(!hub75::pwmTicks("") && !hub75::pwmTicks("0") && !hub75::pwmTicks("5"));
    static_assert(!hub75::pwmTicks("9") && !hub75::pwmTicks("60") && !hub75::pwmTicks("-1"));
    check(hub75::readCeiling(hub75::greeting(81))==0 &&
          hub75::readCeiling(hub75::Ack(0x43500101))==0,"reject unsafe or obsolete PWM greeting");
    using hub75::Ack;
    using hub75::Result;
    hub75::Frame frame,decoded;
    hub75::Encoder encoder;
    Frame pixels;
    pixels.set(13,5,{255,0,0});
    encoder.encode(pixels.data,1234,frame);
    hub75::PwmClient client;
    hub75::ScanGuard guard;
    hub75::ScanFault fault;
    int pair[2];
    auto connect_pair=[&]{
        check(socketpair(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0,pair)==0,"PWM local socket pair");
        check(hub75::reply(pair[1],hub75::greeting(80)) && client.handshake(pair[0]) &&
              client.maxTicks()==80,"PWM handshake");
    };
    connect_pair();
    for (auto ack:{Ack::shown,Ack::dropped,Ack::shown}) {
        check(hub75::reply(pair[1],ack),"queue PWM reply");
        const auto result=client.refresh(frame,guard,fault);
        check(!guard.locked && result==(ack==Ack::shown?Result::displayed:Result::dropped),
              "isolated PWM drop is recoverable");
        check(recv(pair[1],&decoded,sizeof decoded,MSG_TRUNC|MSG_DONTWAIT)==ssize_t(sizeof decoded)
              && hub75::valid(decoded) && decoded.timestamp==frame.timestamp && decoded.peak==1,
              "a frame travels as one complete packet");
    }
    check(guard.errors==1,"PWM counts one dropped scan");
    const Ack oversized[]={Ack::shown,Ack::shown};
    check(hub75::sendPacket(pair[1],oversized,sizeof oversized) &&
          client.refresh(frame,guard,fault)==Result::locked && guard.locked && guard.errors==2,
          "never accept a truncated acknowledgement");
    close(pair[1]);
    guard={};
    connect_pair();
    close(pair[1]);
    check(client.refresh(frame,guard,fault)==Result::locked && guard.locked,
          "PWM disconnect locks output without SIGPIPE");
    guard={};
    connect_pair();
    check(hub75::reply(pair[1],Ack::locked) && hub75::reply(pair[1],Ack::closed) &&
          client.refresh(frame,guard,fault)==Result::locked && guard.locked,
          "PWM worker lock propagates to the app");
    close(pair[1]);
    // Exercise SO_RCVTIMEO on a real socket. Even with a delayed scanner
    // only one frame may be in flight.
    for (Ack delayed:{Ack::shown,Ack::dropped,Ack::locked,Ack::closed}) {
        guard={};
        connect_pair();
        timeval timeout{0,12000};
        check(!setsockopt(pair[0],SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout),
              "test PWM timeout");
        check(client.refresh(frame,guard,fault)==Result::pending && !guard.locked &&
              client.waiting() && guard.errors==1,"late acknowledgement is pending");
        check(recv(pair[1],&decoded,sizeof decoded,MSG_DONTWAIT)==ssize_t(sizeof decoded),
              "single in-flight frame");
        for(int i=0;i<5;i++)
            check(client.refresh(frame,guard,fault)==Result::pending && guard.errors==1,
                  "waiting never counts duplicate errors");
        check(recv(pair[1],&decoded,sizeof decoded,MSG_DONTWAIT)<0 &&
              (errno==EAGAIN||errno==EWOULDBLOCK),"no second frame before confirmation");
        if(delayed==Ack::closed)close(pair[1]);
        else check(hub75::reply(pair[1],delayed),"delayed scan result");
        if(delayed==Ack::locked)check(hub75::reply(pair[1],Ack::closed),"worker shutdown");
        auto result=client.refresh(frame,guard,fault);
        check(!client.waiting(),"waiting state ends when the result arrives");
        if(delayed==Ack::shown||delayed==Ack::dropped){
            check(!guard.locked && result==(delayed==Ack::shown?Result::displayed:Result::dropped),
                  "preserve a valid delayed reply");
            check(hub75::reply(pair[1],Ack::shown) &&
                  client.refresh(frame,guard,fault)==Result::displayed,"new scan after recovery");
            check(recv(pair[1],&decoded,sizeof decoded,MSG_DONTWAIT)==ssize_t(sizeof decoded),
                  "exactly one new scan");
            check(hub75::reply(pair[1],Ack::closed),"close after recovery");
            client.finish();
        }else check(guard.locked && result==Result::locked,"disconnect and hard lock stay fatal");
        if(delayed!=Ack::closed)close(pair[1]);
    }
}

void panel() {
    hub75::Encoder encoder;
    hub75::Frame packed;
    Frame source;
    encoder.encode(source.data,0,packed);
    check(hub75::valid(packed) && !packed.pulses, "black frame");
    source.clear(Color(255,255,255));
    encoder.encode(source.data,1,packed);
    check(hub75::valid(packed) && packed.peak==80, "full-white peak channel limit");
    for (const auto& plane : packed.rows) for (const auto& row : plane)
        check(row.count==384 && row.parts()==5, "white frame must preserve all channels");
    encoder.encode(source.data,1,packed,510,160);
    check(hub75::valid(packed) && packed.brightness==510 && packed.peak==80 &&
          packed.pulses==320,"extended profile preserves the peak limit even on white");
    encoder.encode(source.data,1,packed,510,80);
    check(packed.brightness==255,"older profiles clamp extended settings");

    source.clear();
    source.set(13,5,{255,0,0});
    source.set(13,37,{0,0,255});
    encoder.encode(source.data,2,packed);
    auto channels = hub75::bit(hub75::lines[0]) | hub75::bit(hub75::lines[5]);
    for (const auto& plane : packed.rows)
        check(plane[5].mask[0][13]==channels, "upper/lower half RGB mapping");
    source.clear();
    source.rect(0,0,16,16,{137,137,137});
    unsigned sum = 0;
    encoder.encode(source.data,0,packed);
    for (int y=0;y<16;++y)for(int x=0;x<16;++x){
        for (int p = 0; p < hub75::PLANES; ++p) {
            auto mask = packed.rows[p][y].mask[0][x];
            check(!mask || __builtin_popcount(mask)==3, "neutral grey dither");
            if (mask) sum += 1u << p;
        }
    }
    check(sum==encoder.curve[137], "dither energy across a complete spatial tile");
    check(std::set<int>(std::begin(encoder.rank),std::end(encoder.rank)).size()==256,
          "every spatial rank occurs exactly once");
    // The test backdrop used to produce crawling red, green and blue specks.
    // Compare the actual shift masks, independent of the frame timestamp.
    source.clear({4,5,17});
    source.rect(2,2,43,30,{7,12,32});
    source.rect(12,21,24,17,{199,23,152});
    hub75::Frame still;
    for(int brightness:{1,39,255,510}){
        encoder.encode(source.data,0,still,brightness,160);
        for(int n=1;n<=128;++n){
            encoder.encode(source.data,n,packed,brightness,160);
            check(std::memcmp(still.rows,packed.rows,sizeof packed.rows)==0 &&
                  still.pulses==packed.pulses,"unchanged pixels cannot flicker between scans");
        }
    }
    for (int cap:{20,30,40,60,80,160}) {
        int previous=0;
        for(int level=0;level<=hub75::brightnessLimit(cap);++level) {
            const auto width=hub75::exposureTicks(level,cap);
            const int stable=hub75::stableChannel(level,cap);
            const double gain=hub75::colorGain(level,cap);
            check(stable==256 ? gain<1./3 : std::lround(encoder.curve.at(stable)*gain)>=256,
                  "stable channel survives the lowest dither rank");
            check(width>=20 && width<=cap && width>=previous,"bounded OE duration");
            if(level<=255)check(width==std::max(20,(level*std::min(cap,80)+254)/255),
                                "previously saved levels retain their pulse widths");
            previous=width;
        }
        check(previous==cap,"full brightness uses configured OE duration");
    }
    source.clear();
    source.rect(0,0,16,16,{255,0,0});
    source.rect(16,0,16,16,{0,255,0});
    source.rect(32,0,16,16,{0,0,255});
    for(int brightness:{0,1,26,39,62,64,127,254,255,256,320,383,509,510}){
        int hits[3]{},energy[3]{};
        const int ticks=hub75::exposureTicks(brightness,160);
        encoder.encode(source.data,0,packed,brightness,160);
        check(hub75::valid(packed),"dimmed frame validation");
        for(int y=0;y<16;y++)for(int x=0;x<16;x++){
            for(int c=0;c<3;++c){
                int weight=0;
                for(int p=0;p<2;++p){
                    const auto channel=packed.rows[p][y].mask[0][x+16*c];
                    check(!channel || channel==hub75::bit(hub75::lines[c]),"preserve RGB separation");
                    if(channel)weight+=1<<p;
                }
                hits[c]+=weight!=0;
                energy[c]+=ticks*weight;
            }
        }
        for(int c=0;c<3;++c){
            check(std::abs(energy[c]-256*3*80*brightness/255.)<=ticks+1,"linear global dimming");
            if(brightness>=26)check(hits[c]==256,"saturated bars retain all pixels");
            if(!brightness)check(!hits[c],"zero brightness remains dark");
        }
    }
    packed.brightness=-1;
    check(!hub75::valid(packed),"invalid negative brightness");
    packed.brightness=511;
    check(!hub75::valid(packed),"invalid high brightness");
    packed.brightness=0;
    check(!hub75::valid(packed),"zero brightness with active output");
}
} // namespace

int self_test() {
    try {
        collection();
        interactions();
        automatic_effects();
        solar_trip();
        flights();
        controls();
        slideshow_positions();
        clock_styles();
        standalone_clocks();
        conditions_and_calendar();
        preview_buffer();
        studio();
        festive();
        new_scenes();
        dragon_focus();
        pinball_table();
        morpho_flight();
        pond_life();
        atlas_flights();
        aquarium_life();
        telemetry();
        panel();
        fault_handling<hub75::ShiftClock::timed>();
        fault_handling<hub75::ShiftClock::readback>();
        readback_shift();
        pwm_link();
        std::printf("PASS  %zu scenes, controls, studio, telemetry and HUB75 encoder\n",
                    std::size(modules));
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "FAIL  %s\n", e.what());
        return 1;
    }
}
} // namespace cp
