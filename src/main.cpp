#include "app.hpp"
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <sys/stat.h>

int main(int argc,char **argv){
    using namespace cp;
    std::setvbuf(stdout,nullptr,_IOLBF,0);
    umask(0077);
    if(!std::getenv("TZ"))setenv("TZ","Europe/Warsaw",0);
    tzset();
    App app;
    int port=8080;
    std::string file;
    bool selected=false;
    for(int i=1;i<argc;++i){
        const std::string arg=argv[i];
        if(arg=="--test")return self_test();
        if(arg=="--simulate" || arg=="--display"){
            if(selected)return 2;
            selected=true;
            app.simulate=arg=="--simulate";
        }else if(arg=="--port" && i+1<argc){
            const char *s=argv[++i],*end=s+std::strlen(s);
            auto result=std::from_chars(s,end,port);
            if(result.ec!=std::errc{} || result.ptr!=end || port<1024 || port>65535)return 2;
        }else if(arg=="--state" && i+1<argc)file=argv[++i];
        else return 2;
    }
    if(!selected){
        std::puts("clockpitplus --test | --simulate | --display [--port N] [--state FILE]");
        return 2;
    }
    const auto pwm=std::getenv("CLOCKPIT_PWM");
    app.hardware_pwm=!app.simulate && pwm && std::strcmp(pwm,"1")==0;
    if(auto origin=std::getenv("CLOCKPIT_ORIGIN"))
        app.url=std::string(origin)+"/plus/";
    else app.url="http://127.0.0.1:"+std::to_string(port);
    app.metrics=sample_metrics();
    load_settings(app,file);
    app.player.configure(app.simulate);
    app.plan();
    make_thumbs(app);
    std::atomic<bool> failed=false;
    std::thread api([&]{
        try{serve(app,port,file);}
        catch(const std::exception& e){
            std::fprintf(stderr,"Panel: %s\n",e.what());failed=true;app.stop=true;
        }
    });
    std::thread forecast([&]{weatherLoop(app);});
    std::thread sampler([&]{
        while(!app.stop){
            for(int i=0;i<20 && !app.stop;++i)
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            if(app.stop)break;
            auto metrics=sample_metrics();
            std::lock_guard<std::mutex> g(app.guard);
            app.metrics=std::move(metrics);
        }
    });
    std::printf("Clockpit+ %s | 64x64 | %zu modules | 127.0.0.1:%d\n",
                app.simulate?"simulator":"HUB75E",std::size(modules),port);
    const int result=panel_loop(app);
    app.stop=true;
    {
        std::lock_guard<std::mutex> g(app.guard);
        app.weatherChanged.notify_one();
    }
    api.join();sampler.join();forecast.join();
    return failed?10:result;
}
