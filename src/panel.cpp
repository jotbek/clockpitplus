// Pi Zero 2 W + single Adafruit RGB Matrix Bonnet, 64x64 HUB75E.
// The renderer and scan loop own separate frames. Publish at scan boundaries.
#include "app.hpp"
#include "hub75_scan.hpp"
#include "pwm_link.hpp"
#include <condition_variable>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <pthread.h>
#include <sys/mman.h>
#include <thread>
#include <unistd.h>

namespace cp {
using namespace hub75;
using namespace std::chrono;
static volatile std::sig_atomic_t quitting=0;
void interrupted(int) { quitting=1; }

bool pin_thread(int cpu) {
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu,&set);
    return pthread_setaffinity_np(pthread_self(),sizeof(set),&set)==0;
}

struct Exchange {
    hub75::Frame frames[2];
    hub75::Frame *back=&frames[1];
    std::mutex lock;
    std::condition_variable changed;
    bool ready=false,done=false;
    Clock::time_point start=Clock::now();
    double prepare_ms=0;
    void produce(App& app,int ceiling) {
        pin_thread(3);
        Encoder encoder;
        Renderer renderer(app);
        cp::Frame pixels;
        int last=-1;
        for (;;) {
            std::unique_lock<std::mutex> guard(lock);
            changed.wait(guard,[this]{return !ready || done;});
            if (done) return;
            hub75::Frame *target=back;
            guard.unlock();
            const auto elapsed=duration_cast<milliseconds>(Clock::now()-start).count();
            const int ms=int(elapsed%86400000)/20*20;
            const auto render_start=Clock::now();
            // Pick up new player frames at each physical swap. The clock
            // and its animations continue to advance at their usual 50 Hz.
            if (ms!=last || renderer.was_game) {
                pixels=renderer.render(Clock::now(),app.hardware_pwm?ceiling:0); last=ms;
            }
            encoder.encode(pixels.data,ms,*target,renderer.outputBrightness,ceiling);
            guard.lock();
            prepare_ms=duration<double,std::milli>(Clock::now()-render_start).count();
            ready=true;
            changed.notify_one();
        }
    }
    bool take(hub75::Frame *&front,double& prep) {
        std::lock_guard<std::mutex> guard(lock);
        if (!ready) return false;
        std::swap(front,back);
        prep=prepare_ms;
        ready=false;
        changed.notify_one();
        return true;
    }
    void finish() {
        std::lock_guard<std::mutex> guard(lock);
        done=true;
        changed.notify_one();
    }
};

struct Counters {
    unsigned frames=0,scans=0,peak=0,repeats=0;
};

static int play(App& app,Bus *bus,PwmClient *pwm=nullptr) {
    if(bus) {bus->blank();pin_thread(2);}
    Exchange q;
    hub75::Frame *front=&q.frames[0];
    Counters stats;
    int last=-1, reports=0;
    auto mark=q.start,sim_deadline=q.start;
    ScanGuard safety;
    if(pwm && !pwm->openSocket()){
        std::fputs("PWM helper unavailable. Output locked.\n",stderr);
        safety.locked=true;
        std::lock_guard<std::mutex> lock(app.guard);
        app.stats.panel_fault=true;
    }
    const int ceiling=pwm && !safety.locked?pwm->maxTicks():20;
    {
        std::lock_guard<std::mutex> lock(app.guard);
        app.maxBrightness=app.simulate?MAX_BRIGHTNESS:brightnessLimit(ceiling);
        app.settings.brightness=std::min(app.settings.brightness,app.maxBrightness);
    }
    std::thread render(&Exchange::produce,&q,std::ref(app),ceiling);
    double prep=0,total_ms=0;
    while(!quitting && !app.stop) {
        if(!q.take(front,prep)){
            if(last==-1){std::this_thread::yield();continue;}
            ++stats.repeats;
        }
        if(last!=front->timestamp) {
            ++stats.frames;
            total_ms+=prep;
            last=front->timestamp;
        }
        stats.peak=std::max(stats.peak,unsigned(front->peak));
        if(app.simulate){
            sim_deadline+=milliseconds(10);
            if(sim_deadline<Clock::now())sim_deadline=Clock::now();
            std::this_thread::sleep_until(sim_deadline);
        }else if(safety.locked) {
            // Keep the API, diagnostics and preview running with OE inactive.
            std::this_thread::sleep_for(milliseconds(20));
        }else if(!front->pulses && !(pwm && pwm->waiting())) {
            if(bus)bus->blank();
            std::this_thread::sleep_for(milliseconds(14));
        }else {
            // Sparse pages need a ceiling too. A short frame would otherwise
            // concentrate the same LED pulses in a much shorter time.
            const auto start=Clock::now();
            const auto deadline=start+milliseconds(11);
            ScanFault fault;
            const bool waiting=pwm && pwm->waiting();
            const auto result=pwm?pwm->refresh(*front,safety,fault):
                                  safety.refresh(*bus,*front,quitting,fault,start);
            if(result==Result::displayed)++stats.scans;
            if(result==Result::pending && !waiting){
                std::fputs("HUB75 PWM reply delayed, holding new frames\n",stderr);
            }else if(result==Result::dropped || result==Result::locked){
                fault.report();
                std::fprintf(stderr,"HUB75 %s, errors=%llu\n",
                    safety.locked?"locked blank":"scan discarded",safety.errors);
            }else if(result==Result::displayed && waiting){
                std::fputs("HUB75 delayed scan confirmed, resuming\n",stderr);
            }
            if((result==Result::pending)!=waiting || result==Result::locked || result==Result::dropped){
                std::lock_guard<std::mutex> lock(app.guard);
                app.stats.scan_errors=safety.errors;
                app.stats.panel_fault=safety.locked;
                app.stats.panel_waiting=result==Result::pending;
            }
            if(Clock::now()<deadline)std::this_thread::sleep_until(deadline);
        }
        const auto now=Clock::now();
        if(now-mark>=seconds(1)){
            const double dt=duration<double>(now-mark).count();
            {
                std::lock_guard<std::mutex> lock(app.guard);
                auto &s=app.stats;
                const bool blocked=safety.locked||s.panel_waiting;
                s.fps=blocked?0:stats.frames/dt;
                s.scan_hz=blocked?0:stats.scans/dt;
                s.peak_channels=blocked?0:stats.peak;
                s.render_ms=total_ms/std::max(1u,stats.frames);
                if(!blocked)s.frames+=stats.frames;
                s.skipped+=stats.repeats;
            }
            if(++reports%60==1 && !safety.locked)
                std::printf("render %.1f fps, scan %.1f Hz, peak %u, repeats %u\n",
                    stats.frames/dt,stats.scans/dt,stats.peak,stats.repeats);
            mark=now;stats=Counters{};total_ms=0;
        }
    }
    if(bus)bus->blank();
    if(pwm)pwm->finish();
    q.finish();render.join();
    if(bus && bus->level()!=OE){
        std::fprintf(stderr,"HUB75 output not idle after shutdown.\n");
        return 9;
    }
    return 0;
}

int panel_loop(App &app) {
    std::signal(SIGINT,interrupted);
    std::signal(SIGTERM,interrupted);
    std::signal(SIGHUP,interrupted);
    if(app.simulate)return play(app,nullptr);
    char model[96]={};
    int mf=open("/proc/device-tree/model",O_RDONLY);
    if(mf<0)return 3;
    auto n=read(mf,model,sizeof(model)-1);close(mf);
    if(n<=0 || !std::strstr(model,"Raspberry Pi Zero 2 W"))return 3;
    if(app.hardware_pwm){
        PwmClient pwm;
        return play(app,nullptr,&pwm);
    }
    int fd=open("/dev/gpiomem",O_RDWR|O_SYNC);
    if(fd<0){std::perror("gpiomem");return 4;}
    void *base=mmap(nullptr,4096,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    close(fd);
    if(base==MAP_FAILED){std::perror("mmap");return 5;}
    Bus bus{static_cast<volatile Word *>(base)};
    int result=6;
    if(bus.ready()) result=play(app,&bus);
    else std::fprintf(stderr,"Check Bonnet pin modes. No writes.\n");
    munmap(base,4096);
    return result;
}
} // namespace cp
