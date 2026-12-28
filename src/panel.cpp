// Pi Zero 2 W + single Adafruit RGB Matrix Bonnet, 64x64 HUB75E.
// The renderer and scan loop own separate frames. Publish at scan boundaries.
#include "app.hpp"
#include "hub75_frame.hpp"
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
    void produce(App& app) {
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
            if (ms!=last) { pixels=renderer.render(Clock::now()); last=ms; }
            encoder.encode(pixels.data,ms,*target);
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
    unsigned long long pulses=0,clocks=0;
    unsigned frames=0,scans=0,peak=0,repeats=0;
};

// Keep OE inactive throughout shifting and latching. Never sleep while lit.
// All DATA, address and clock levels checked before enabling a row.
bool scan(Bus &b, const hub75::Frame &f, int ns, Counters &counts) {
    for (int y=0;y<ROWS && !quitting;++y) {
        const Word addr=address(y);
        b.set(OE);
        b.clear(ADDR|CLK|LAT|DATA);
        b.set(addr);
        delay_ns(1000);
        for (int p=0;p<PLANES;++p) {
            const Row &row=f.rows[p][y];
            for (int k=0;k<row.parts();++k) {
                for (Word data:row.mask[k]) {
                    b.clear(DATA&~data);
                    if (data) b.set(data);
                    delay_ns(500);
                    b.set(CLK);
                    delay_ns(450);
                    if (b.level()!=(addr|OE|CLK|data)) return false;
                    b.clear(CLK);
                    delay_ns(250);
                }
                b.clear(DATA);
                b.set(LAT);
                delay_ns(1000);
                if (b.level()!=(addr|OE|LAT)) return false;
                b.clear(LAT);
                delay_ns(1200);
                if (b.level()!=(addr|OE)) return false;
                if (ns && !quitting) {
                    b.clear(OE);
                    delay_ns(ns<<p);
                    b.set(OE);
                }
                ++counts.pulses;
                counts.clocks+=SIDE;
            }
        }
    }
    return true;
}

static int play(App& app,Bus *bus) {
    if(bus) {bus->blank();pin_thread(2);}
    Exchange q;
    std::thread render(&Exchange::produce,&q,std::ref(app));
    hub75::Frame *front=&q.frames[0];
    Counters stats;
    int last=-1, reports=0;
    auto mark=q.start,sim_deadline=q.start;
    bool ok=true;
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
        if(!bus){
            sim_deadline+=milliseconds(10);
            if(sim_deadline<Clock::now())sim_deadline=Clock::now();
            std::this_thread::sleep_until(sim_deadline);
        }else if(!front->pulses) {
            bus->blank();
            std::this_thread::sleep_for(milliseconds(14));
        }else {
            // Sparse pages need a ceiling too. A short frame would otherwise
            // concentrate the same LED pulses in a much shorter time.
            const auto deadline=Clock::now()+milliseconds(11);
            if(front->peak>PEAK || !scan(*bus,*front,2000,stats)){ok=false;break;}
            ++stats.scans;
            if(Clock::now()<deadline)std::this_thread::sleep_until(deadline);
        }
        const auto now=Clock::now();
        if(now-mark>=seconds(1)){
            const double dt=duration<double>(now-mark).count();
            {
                std::lock_guard<std::mutex> lock(app.guard);
                auto &s=app.stats;
                s.fps=stats.frames/dt;
                s.scan_hz=stats.scans/dt;
                s.peak_channels=stats.peak;
                s.render_ms=total_ms/std::max(1u,stats.frames);
                s.frames+=stats.frames;
                s.skipped+=stats.repeats;
            }
            if(++reports%60==1)
                std::printf("render %.1f fps, scan %.1f Hz, peak %u, repeats %u\n",
                    stats.frames/dt,stats.scans/dt,stats.peak,stats.repeats);
            mark=now;stats=Counters{};total_ms=0;
        }
    }
    if(bus)bus->blank();
    q.finish();render.join();
    if(!ok || (bus && bus->level()!=OE)){
        std::fprintf(stderr,"GPIO readback mismatch or frame error. Blanked output.\n");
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
