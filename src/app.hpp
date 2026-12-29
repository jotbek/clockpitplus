#pragma once
#include "graphics.hpp"
#include "atlas_feed.hpp"
#include "clock_face.hpp"
#include "preview.hpp"
#include "game.hpp"
#include "solar.hpp"
#include "metrics.hpp"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace cp {
using Time = std::chrono::steady_clock;
struct Module {
    const char *id,*pl,*en,*group,*action,*action_en,*action_pl;
    int duration_ms=5000;
};
inline constexpr Module modules[]={
    {"clock","Zegar","Clock","classic","dial","Light sweep","Fala światła"},
    {"fireplasma","Ognista plazma","Fire plasma","classic","phoenix","Phoenix","Feniks"},
    {"gameoflife","Gra w życie","Game of Life","classic","gliders","Gliders","Szybowce"},
    {"donut","Torus 3D","Donut","classic","link","Link rings","Połącz pierścienie"},
    {"spiral","Spirala","Spiral","classic","bloom","Bloom","Rozkwit"},
    {"matrixrain","Cyfrowy deszcz","Matrix rain","classic","decode","Decode","Odkoduj"},
    {"bounce","Odbicia","Bounce","classic","multiball","Multiball","Więcej kul"},
    {"colorvortex","Kolorowy wir","Color vortex","classic","kaleido","Kaleidoscope","Kalejdoskop"},
    {"lava","Lawa","Lava","classic","globules","Lava lamp","Lampa lawowa"},
    {"fireplace","Kominek","Fireplace","classic","bluefire","Blue flame","Błękitny ogień"},
    {"rainbow","Tęcza","Rainbow","classic","prism","Prism","Pryzmat"},
    {"maze","Labirynt","Maze","classic","trace","Trace path","Pokaż drogę"},
    {"santree","Choinka 3D","Christmas tree 3D","classic","sparkle","Light show","Rozświetl"},
    {"mandelbrot","Mandelbrot","Mandelbrot","classic","julia","Julia set","Zbiór Julii"},
    {"daycycle","Cykl dnia","Day cycle","classic","timelapse","Fast day","Cała doba"},
    {"pulsar","Pulsar 3D","Pulsar 3D","classic","portal","Open portal","Otwórz portal",7700},
    {"tunnel","Tunel 3D","Tunnel 3D","classic","boost","Boost","Boost",4000},
    {"aurora","Atlas","Atlas","plus","radar","Radar","Radar"},
    {"terrain","Lot nad górami","Terrain flight","plus","gates","Fly gates","Przelot"},
    {"eclipse","Czarna dziura","Black hole","plus","quasar","Quasar","Kwazar"},
    {"reef","Meduza","Jellyfish","plus","shoal","Fish school","Ławica"},
    {"skyline","Noc nad miastem","Fireworks over the city","plus","finale","Finale","Finał"},
    {"koi","Staw z karpiami koi","Koi pond","plus","feed","Feeding time","Karmienie"},
    {"planet","Błękitna planeta","Blue planet","plus","launch","Launch","Start rakiety"},
    // Keep the storage ID so playlists, device settings and browser favorites survive the replacement.
    {"clockwork","Akwarium","Aquarium","plus","shark","Shark!","Rekin!",tank::duration},
    {"butterfly","Motyl Morpho","Blue morpho","plus","flutter","Butterfly swarm","Rój motyli"},
    {"lighthouse","Latarnia morska","Lighthouse","plus","storm","Thunderstorm","Burza"},
    {"solar","Układ Słoneczny","Solar journey","plus","jump","Next planet","Kolejna planeta",4000},
    {"rush","Neonowy wyścig","Neon rush","plus","nitro","Nitro","Nitro"},
    {"dragon","Smocze oko","Dragon eye","plus","firebreath","Dragon fire","Ogień smoka"},
    {"express","Nocny ekspres","Midnight express","plus","skyrail","Sky rails","Lot po gwiazdach"},
    {"reactor","Kryształowy reaktor","Prism reactor","plus","fracture","Core burst","Eksplozja rdzenia"},
    {"pinball","Kosmiczny flipper","Cosmic pinball","plus","jackpot","Multiball jackpot","Kumulacja kul"},
    {"telemetry","Device stats","Device stats","device","vitals","Vitals","Vitals"},
    {"networkaddress","Adres sieciowy","Network address","device","beacon","Beacon","Sygnał"}
};
inline const Module* moduleFor(const std::string& id) {
    for (const auto& m:modules) if(id==m.id) return &m;
    return nullptr;
}
inline bool known(const std::string& id) {return moduleFor(id)!=nullptr;}

// Keep placement separate from shared preferences such as font and opacity.
// The time layout determines whether x/y are used and how far the clock fits.
template<class Mode> struct Position {
    Mode mode;
    int x,y;
    bool operator==(const Position& other)const{
        return mode==other.mode && x==other.x && y==other.y;
    }
};
struct Positions {
    Position<std::string> time;
    Position<bool> date,weather;
    Positions(const ClockStyle& c,const Details& d):
        time{c.layout,c.x,c.y},date{d.date.automatic,d.date.x,d.date.y},
        weather{d.weather.automatic,d.weather.x,d.weather.y}{}
    void apply(ClockStyle& c,Details& d)const{
        c.layout=time.mode;c.x=time.x;c.y=time.y;
        d.date.automatic=date.mode;d.date.x=date.x;d.date.y=date.y;
        d.weather.automatic=weather.mode;d.weather.x=weather.x;d.weather.y=weather.y;
    }
    bool operator==(const Positions& other)const{
        return time==other.time && date==other.date && weather==other.weather;
    }
};
using PositionMap=std::map<std::string,Positions>;
struct Settings {
    std::string id="tunnel";
    int brightness=255, rotation=0,slideshow=0;
    double speed=1;
    bool power=true,paused=false,overlay=false;
    ClockStyle clock;
    Details details;
    // The global styles retain the original installation's default positions.
    // Render snapshots share the immutable table, even on a full playlist.
    std::shared_ptr<const PositionMap> positions=std::make_shared<PositionMap>();
    Positions positionsFor(const std::string& module)const{
        const auto i=positions->find(module);
        return i==positions->end()?Positions(clock,details):i->second;
    }
    Place place;
    bool wantsWeather()const{
        return !place.name.empty() && (details.weather.enabled || details.weather.face);
    }
    std::vector<std::string> playlist;
    int autoEffect=0;
    bool aquariumMix=true;
    std::map<std::string,int> effectOverrides;
    int interval()const{
        const auto i=effectOverrides.find(id);
        return i==effectOverrides.end()?autoEffect:i->second;
    }
};
struct Stats {
    double fps=0,scan_hz=0,render_ms=0;
    unsigned peak_channels=0;
    std::uint64_t frames=0,skipped=0,scan_errors=0;
    bool panel_fault=false,panel_waiting=false;
};
struct Clip {
    std::vector<Frame> frames;
    std::string text;
    Color color{255,255,255};
    int delay_ms=200,duration=30,fps=0;
    Time::time_point start{};
    int remaining(Time::time_point t)const {
        return std::max(0,duration-int(std::chrono::duration_cast<std::chrono::seconds>(t-start).count()));
    }
};
struct App {
    std::mutex guard;
    Settings settings;
    std::condition_variable weatherChanged;
    unsigned weatherVersion=0;
    Weather weather;
    bool weatherError=false;
    Weather currentWeather()const{
        if(!weather.available())return {};
        const auto age=std::time(nullptr)-weather.observed;
        return age>3600||age< -300?Weather{}:weather;
    }
    Metrics metrics;
    Stats stats;
    Frame preview;
    PreviewBuffer recent;
    game::Player player;
    AtlasFeed atlas;
    Frame clockBackground;
    std::tm clockTime{};
    int clockMillis=0;
    std::string clockScene;
    std::shared_ptr<const Clip> clip;
    std::map<std::string,std::string> thumbs;
    std::string url;
    bool simulate=false,hardware_pwm=false;
    int maxBrightness=255;
    unsigned generation=1,trigger=0;
    int effectRemaining=0,autoRemaining=0;
    tank::Event requested=tank::Event::Shark,encounter=tank::Event::Shark;
    ScreenPoint target{};
    Time::time_point next_slide{};
    std::atomic<bool> stop{false};
    void choose(const std::string& id);
    void plan();
    void step(int direction,bool automatic);
};
struct Renderer {
    App& app;
    Frame raw;
    std::tm localTime{};
    int localMillis=0;
    int outputBrightness=255;
    unsigned generation=0,trigger=0;
    double elapsed=0,activated=-1;
    tour::Route route;
    tank::Director aquarium;
    tank::Event pond=tank::Event::Feed;
    tank::Meal meal{};
    ScreenPoint focus{};
    int interval=0;
    double untilEffect=0;
    bool counting=false;
    Time::time_point last{};
    bool was_studio=false,was_game=false;
    bool was_map=false;
    explicit Renderer(App& a):app(a){}
    Frame render(Time::time_point now,int pwmCeiling=0);
};
std::string rgb_bytes(const Frame&);
void make_thumbs(App&);
int self_test();
int panel_loop(App&);
void load_settings(App&,const std::string&);
void serve(App&,int port,const std::string& state_file);
}
