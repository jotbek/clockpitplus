#pragma once
#include "graphics.hpp"
#include "clock_face.hpp"
#include "metrics.hpp"
#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace cp {
using Time = std::chrono::steady_clock;
struct Module { const char *id,*pl,*en,*group,*action; };
inline constexpr Module modules[]={
    {"clock","Zegar","Clock","classic",""},
    {"fireplasma","Ognista plazma","Fire plasma","classic",""},
    {"gameoflife","Gra w życie","Game of Life","classic",""},
    {"donut","Torus 3D","Donut","classic",""},
    {"spiral","Spirala","Spiral","classic",""},
    {"matrixrain","Cyfrowy deszcz","Matrix rain","classic",""},
    {"bounce","Odbicia","Bounce","classic",""},
    {"colorvortex","Kolorowy wir","Color vortex","classic",""},
    {"lava","Lawa","Lava","classic",""},
    {"fireplace","Kominek","Fireplace","classic",""},
    {"rainbow","Tęcza","Rainbow","classic",""},
    {"maze","Labirynt","Maze","classic",""},
    {"santree","Choinka 3D","Christmas tree 3D","classic","sparkle"},
    {"mandelbrot","Mandelbrot","Mandelbrot","classic",""},
    {"daycycle","Cykl dnia","Day cycle","classic",""},
    {"pulsar","Pulsar 3D","Pulsar 3D","classic","portal"},
    {"tunnel","Tunel 3D","Tunnel 3D","classic","boost"},
    {"aurora","Zorza polarna","Northern lights","plus",""},
    {"terrain","Lot nad górami","Terrain flight","plus",""},
    {"eclipse","Czarna dziura","Black hole","plus",""},
    {"reef","Meduza","Jellyfish","plus",""},
    {"skyline","Noc nad miastem","Fireworks over the city","plus",""},
    {"telemetry","Device stats","Device stats","device",""},
    {"networkaddress","Adres sieciowy","Network address","device",""}
};
inline bool known(const std::string& id) {
    for (auto &m:modules) if(id==m.id) return true;
    return false;
}
struct Settings {
    std::string id="tunnel";
    int brightness=255, rotation=0,slideshow=0;
    double speed=1;
    bool power=true,paused=false,overlay=false;
    ClockStyle clock;
    std::vector<std::string> playlist;
};
struct Stats {
    double fps=0,scan_hz=0,render_ms=0;
    unsigned peak_channels=0;
    std::uint64_t frames=0,skipped=0,scan_errors=0;
    bool panel_fault=false;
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
    Metrics metrics;
    Stats stats;
    Frame preview;
    Frame clockBackground;
    std::tm clockTime{};
    std::string clockScene;
    std::shared_ptr<const Clip> clip;
    std::map<std::string,std::string> thumbs;
    std::string url;
    bool simulate=false,hardware_pwm=false;
    int maxBrightness=255;
    unsigned generation=1,trigger=0;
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
    int outputBrightness=255;
    unsigned generation=0,trigger=0;
    double elapsed=0,activated=-1;
    Time::time_point last{};
    bool was_studio=false;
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
