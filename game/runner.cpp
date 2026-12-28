// Optional, out-of-process libretro frontend. No game logic or assets.
#include "game_wire.hpp"
#include <libretro.h>
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <sys/socket.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace {
using namespace cp::game;
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;
namespace fs=std::filesystem;
Packet packet;
Pad pad;
const char *base=nullptr,*save=nullptr;
bool done=false,gotVideo=false;
int phase=0,sumLeft=0,sumRight=0;
double fps=35;
std::uint16_t active=0;
int mouseX=0;
std::array<std::int16_t,65536> colorIndex;

void logMessage(retro_log_level level,const char *format,...){
    if(level<RETRO_LOG_WARN && !std::getenv("CLOCKPIT_GAME_DEBUG"))return;
    std::va_list ap;
    va_start(ap,format);
    std::vfprintf(stderr,format,ap);
    va_end(ap);
}
void timing(const retro_system_av_info& av){
    // Refuse excessive refresh rates before they can exhaust a Pi's CPU.
    if(!(av.timing.fps>=30 && av.timing.fps<=70) || av.timing.sample_rate!=32000){
        std::fprintf(stderr,"Unsupported core timing %.2f / %.0f\n",av.timing.fps,av.timing.sample_rate);
        done=true;
        return;
    }
    fps=av.timing.fps;
}
bool environment(unsigned cmd,void *data){
    switch(cmd){
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        static_cast<retro_log_callback*>(data)->log=logMessage;return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        *static_cast<const char**>(data)=base;return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *static_cast<const char**>(data)=save;return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        *static_cast<bool*>(data)=true;return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *static_cast<bool*>(data)=false;return true;
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
    case RETRO_ENVIRONMENT_SET_VARIABLES:
    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE:{
        auto& v=*static_cast<retro_variable*>(data);
        static const retro_variable options[]={
            {"prboom-resolution","320x200"},{"prboom-render_threads","OFF"},
            {"prboom-renderer","software"},{"prboom-color_format","16bits"},
            {"prboom-find_recursive_on","disabled"},{"prboom-mouse_on","enabled"},
            {"prboom-mmap_wads","enabled"},{"prboom-sound_samplerate","32000"},
            {"prboom-rumble","disabled"},{"prboom-complevel","-1"}
        };
        for(auto& o:options)if(!std::strcmp(v.key,o.key)){v.value=o.value;return true;}
        v.value=nullptr;return false;
    }
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        return *static_cast<const retro_pixel_format*>(data)==RETRO_PIXEL_FORMAT_RGB565;
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
        timing(*static_cast<const retro_system_av_info*>(data));return !done;
    case RETRO_ENVIRONMENT_SHUTDOWN:
        done=true;return true;
    default:return false;
    }
}
std::int16_t input(unsigned port,unsigned device,unsigned index,unsigned id){
    if(!port && !index && device==RETRO_DEVICE_MOUSE && id==RETRO_DEVICE_ID_MOUSE_X)
        return std::int16_t(mouseX);
    if(port || index || device!=RETRO_DEVICE_JOYPAD)return 0;
    if(id==RETRO_DEVICE_ID_JOYPAD_MASK)return std::int16_t(active);
    return id<16 && (active&(1u<<id));
}

// The source runs at 32 kHz. Average each pair, retaining independent
// left and right channels for directional cues on headphones.
void audio(std::int16_t l,std::int16_t r){
    sumLeft+=l;sumRight+=r;
    if(!phase){phase=1;return;}
    if(packet.samples<maxSamples){
        packet.pcm[2*packet.samples]=std::int16_t(sumLeft/2);
        packet.pcm[2*packet.samples+1]=std::int16_t(sumRight/2);
        ++packet.samples;
    }else done=true;
    sumLeft=sumRight=phase=0;
}
std::size_t audioBatch(const std::int16_t *samples,std::size_t count){
    for(std::size_t i=0;i<count;++i)audio(samples[2*i],samples[2*i+1]);
    return count;
}
void video(const void *src,unsigned w,unsigned h,std::size_t pitch){
    if(!src)return;
    if(w!=width || h!=height || pitch<width*2 || src==RETRO_HW_FRAME_BUFFER_VALID){
        std::fprintf(stderr,"Unexpected video geometry %ux%u / %zu\n",w,h,pitch);
        done=true;return;
    }
    gotVideo=true;
    colorIndex.fill(-1);
    packet.palette.fill(0);
    int n=0;
    // Share one native indexed image. Both displays can rescale from the
    // original when the user changes framing during a pause.
    for(int y=0;y<height;y++){
        const auto *line=reinterpret_cast<const std::uint16_t*>(
                static_cast<const std::uint8_t*>(src)+y*pitch);
        for(int x=0;x<width;x++){
            const auto c=line[x];
            auto& index=colorIndex[c];
            if(index<0){
                if(n<256){index=std::int16_t(n);packet.palette[n++]=c;}
                else index=0;
            }
            packet.pixels[y*width+x]=std::uint8_t(index);
        }
    }
}
template<class T>T load(void *lib,const char *name){
    auto p=reinterpret_cast<T>(dlsym(lib,name));
    if(!p)throw std::runtime_error(std::string("Missing core function ")+name);
    return p;
}
void run(const fs::path& wad){
    fs::create_directories(fs::path(save)/wad.stem());
    const auto cfg=fs::path(save)/wad.stem()/"prboom.cfg";
    if(!fs::exists(cfg)){
        std::ofstream out(cfg);
        out<<"uncapped_framerate 0\nmusic_volume 0\nalways_run 0\n";
        if(!out)throw std::runtime_error("Cannot initialize the private save folder");
    }
    void *lib=dlopen((fs::path(base)/"clockpit-prboom.so").c_str(),RTLD_NOW|RTLD_LOCAL);
    if(!lib)throw std::runtime_error(dlerror());
#define CORE(symbol) const auto symbol=load<decltype(&::symbol)>(lib,#symbol)
    CORE(retro_api_version); CORE(retro_init); CORE(retro_deinit);
    CORE(retro_set_environment); CORE(retro_set_input_state); CORE(retro_set_input_poll);
    CORE(retro_set_audio_sample); CORE(retro_set_audio_sample_batch); CORE(retro_set_video_refresh);
    CORE(retro_load_game); CORE(retro_unload_game); CORE(retro_set_controller_port_device);
    CORE(retro_get_system_av_info); CORE(retro_run);
#undef CORE
    const auto onlySfx=load<unsigned(*)()>(lib,"retro_clockpit_sfx");
    // Older private installations can still play until the core is rebuilt.
    const auto status=reinterpret_cast<unsigned(*)(int*)>(dlsym(lib,"retro_clockpit_status"));
    if(!status)std::fputs("Rebuild the optional core to enable numeric status\n",stderr);
    if(retro_api_version()!=RETRO_API_VERSION)throw std::runtime_error("Incompatible core API");
    retro_set_environment(environment);
    retro_set_input_state(input);
    retro_set_input_poll([](){});
    retro_set_audio_sample(audio);
    retro_set_audio_sample_batch(audioBatch);
    retro_set_video_refresh(video);
    retro_init();
    const retro_game_info info{wad.c_str(),nullptr,0,nullptr};
    if(!retro_load_game(&info))throw std::runtime_error("Could not load private game data");
    if(onlySfx()!=1)throw std::runtime_error("Core did not enter effects-only mode");
    retro_set_controller_port_device(0,RETRO_DEVICE_JOYPAD);
    retro_system_av_info av{};
    retro_get_system_av_info(&av);
    timing(av);
    std::fprintf(stderr,"Clockpit+ player ready at %.2f fps, stereo effects only\n",fps);
    auto next=Clock::now(),lastPad=next;
    const bool extended=std::getenv("CLOCKPIT_DIRECT_PAD")!=nullptr;
    int turn=0;
    unsigned aim=0;
    while(!done){
        const auto now=Clock::now();
        int travel=0;
        for(;;){
            Controller command{};
            const auto size=recv(socketFd,&command,sizeof(command),MSG_DONTWAIT|MSG_TRUNC);
            if(size<0 && (errno==EAGAIN || errno==EWOULDBLOCK))break;
            if(size<0 && errno==EINTR)continue;
            if(size!=sizeof(Pad) && size!=sizeof(Controller)){done=true;break;}
            const auto& incoming=command.pad;
            // A missed HTTP update is recovered by the next absolute reading.
            if(!pad.paused && !incoming.paused && now-lastPad<=350ms)
                travel+=int((command.aim-aim+32768u)&65535u)-32768;
            aim=command.aim;
            turn=command.turn;
            lastPad=now;
            pad.pressed|=incoming.pressed | (incoming.held & ~pad.held);
            pad.held=incoming.held;pad.paused=incoming.paused;
            pad.input=incoming.input;
        }
        if(done || now-lastPad>12s)break;
        if(now-lastPad>350ms)pad.held=pad.pressed=0;
        if(pad.paused || now-lastPad>800ms){
            pad.held=pad.pressed=0;
            std::this_thread::sleep_for(15ms);
            next=Clock::now();continue;
        }
        active=pad.held|pad.pressed;pad.pressed=0;
        // A reversal between two ticks must not cancel both directions.
        for(unsigned pair:{0x30u,0xc0u,0xc00u})
            if((active&pair)==pair)active=(active&~pair)|(pad.held&pair);
        mouseX=0;
        if(packet.status.visible()){
            // The core ramps up digital turns for six tics. Its native mouse
            // input applies a proportional turn on the very next tic instead.
            // Retain the normal direction keys in menus.
            const int direction=int(bool(active&128))-int(bool(active&64));
            const int speed=turn?std::clamp(std::abs(turn)*54/100,4,54):40;
            const int step=(active&2)?std::min(speed*2,80):speed;
            mouseX=std::clamp(direction*step+travel,-1024,1024);
            active&=~0xc0u;
        }
        packet.samples=0;
        retro_run();
        if(gotVideo && !done){
            int values[3]{};
            packet.status={};
            packet.status.input=pad.input;
            const auto rows=status?status(values):0;
            // Earlier cores return 1 when the default 32-row strip is present.
            packet.viewHeight=(rows==1 || rows==168)?168:height;
            if(extended)packet.viewHeight|=motionFlag;
            if(rows){
                packet.status.health=std::int16_t(std::clamp(values[0],0,999));
                packet.status.armor=std::int16_t(std::clamp(values[1],0,999));
                packet.status.ammo=std::int16_t(std::clamp(values[2],-1,999));
            }
            ++packet.seq;
            // Congestion may drop one stale picture. Never block the engine
            // on a web browser or retain an unbounded queue of old sounds.
            const auto sent=send(socketFd,&packet,sizeof(packet),MSG_NOSIGNAL|MSG_DONTWAIT);
            if(sent<0 && errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR)break;
        }
        const auto tick=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1./fps));
        next+=tick;
        if(Clock::now()-next>tick*2)next=Clock::now();
        std::this_thread::sleep_until(next);
    }
    retro_unload_game();retro_deinit();
    dlclose(lib);
}
} // namespace

int main(int argc,char **argv){
    umask(0077);
    if(argc!=4 || (std::strcmp(argv[3],"doom2.wad") && std::strcmp(argv[3],"freedoom2.wad")))return 2;
    base=argv[1];save=argv[2];
    try{
        run(fs::path(base)/argv[3]);
        return 0;
    }catch(const std::exception& e){
        std::fprintf(stderr,"Clockpit+ player: %s\n",e.what());return 1;
    }
}
