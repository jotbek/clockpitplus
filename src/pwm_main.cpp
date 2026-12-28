// Dedicated clock and GPIO worker for the Pi Zero 2 W. No network listener.
// Before taking any commands it discards all elevated IDs and closes device fds.
#include "pwm_gpio.hpp"
#include "pwm_link.hpp"
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <grp.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

namespace {
using namespace hub75;
volatile std::sig_atomic_t stopping=0;
void interrupt(int){stopping=1;}

bool matches(const char *file, const char *prefix){
    char buf[128]={};
    int fd=open(file,O_RDONLY|O_CLOEXEC);
    if(fd<0)return false;
    const auto n=read(fd,buf,sizeof buf);
    close(fd);
    return n>=ssize_t(std::strlen(prefix)) && std::strncmp(buf,prefix,std::strlen(prefix))==0;
}
volatile Word *mapPage(int fd,off_t offset){
    void *base=mmap(nullptr,4096,PROT_READ|PROT_WRITE,MAP_SHARED,fd,offset);
    return base==MAP_FAILED?nullptr:static_cast<volatile Word *>(base);
}
bool relinquish(){
    return !setgroups(0,nullptr) && !setresgid(65534,65534,65534) &&
           !setresuid(65534,65534,65534) && !prctl(PR_SET_DUMPABLE,0) &&
           !prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0) && geteuid()==65534 && getegid()==65534;
}
int probe(PwmBus &bus){
    // No RGB data is latched during the test. The complete display stays black.
    for(unsigned i=0;i<24000 && !stopping;++i){
        if(!bus.pulse((i/6000)%2) || !bus.ready()){
            std::fprintf(stderr,"PWM test failed at %u, ctl=%x status=%x clk=%x div=%x bus=%x\n",
                         i,bus.pwm[0],bus.pwm[1],bus.clock[40],bus.clock[41],bus.level());
            return 7;
        }
        delay_ns(145000);
    }
    std::puts("PWM idle verified during 24000 black pulses");
    return stopping?1:0;
}
template<ShiftClock timing>
int run(PwmBus &bus){
    constexpr int fd=STDIN_FILENO;
    ScanGuard guard;
    Frame frame;
    if(!reply(fd,greeting(bus.ceiling)))return 9;
    std::fprintf(stderr,"HUB75 hardware PWM active, GPIO18 drives OE, GPIO4 monitors OE, max pulses %u/%u us, %s shift clock\n",
                 bus.ceiling/10,bus.ceiling/5,timing==ShiftClock::readback?"readback":"timed");
    auto next=Clock::now();
    while(!stopping){
        const auto n=recv(fd,&frame,sizeof frame,MSG_TRUNC);
        if(!n || stopping || (n<0 && errno==ECONNRESET))break;
        if(n!=ssize_t(sizeof frame)){
            bus.blank();
            reply(fd,Ack::locked);
            return 10;
        }
        // The helper independently enforces the minimum interval even if
        // a client sends faster than the normal animation loop.
        if(Clock::now()<next)std::this_thread::sleep_until(next);
        if(stopping)break;
        if(!bus.dim(frame.brightness)){
            bus.blank();
            reply(fd,Ack::locked);
            std::fputs("PWM failed idle check before scan\n",stderr);
            break;
        }
        const auto now=Clock::now();
        next=now+std::chrono::milliseconds(11);
        ScanFault fault;
        const Result result=guard.refresh<timing>(bus,frame,stopping,fault,now);
        bus.blank();
        if(result!=Result::displayed)fault.report();
        if(result==Result::locked){reply(fd,Ack::locked);break;}
        if(!reply(fd,result==Result::displayed?Ack::shown:Ack::dropped))break;
    }
    return 0;
}
}
int main(int argc,char **argv){
    const auto *shift=std::getenv("CLOCKPIT_PWM_SHIFT");
    const bool timed=shift && !std::strcmp(shift,"timed");
    if(shift && !timed && std::strcmp(shift,"readback")){
        std::fputs("Invalid CLOCKPIT_PWM_SHIFT. Use readback or timed.\n",stderr);
        return 2;
    }
    const auto period=pwmTicks(std::getenv("CLOCKPIT_PWM_BASE_US"));
    if(!period){
        std::fputs("Invalid CLOCKPIT_PWM_BASE_US. Use 2, 3, 4, 6, 8 or 16.\n",stderr);
        return 2;
    }
    const bool test=argc==2 && !std::strcmp(argv[1],"--probe");
    if(!test){
        int type=0;
        socklen_t len=sizeof type;
        if(argc!=1 || getsockopt(STDIN_FILENO,SOL_SOCKET,SO_TYPE,&type,&len) ||
           type!=SOCK_SEQPACKET)return 2;
    }
    if(geteuid()!=0 || sysconf(_SC_PAGESIZE)!=4096 ||
       !matches("/proc/device-tree/compatible","raspberrypi,model-zero-2-w") ||
       !matches("/proc/device-tree/soc/pwm@7e20c000/status","disabled") ||
       access("/sys/module/snd_bcm2835",F_OK)==0){
        std::fputs("PWM needs a dedicated Zero 2 W, unused PWM and no snd_bcm2835\n",stderr);
        return 3;
    }
    struct sigaction action{};
    action.sa_handler=interrupt;
    sigaction(SIGTERM,&action,nullptr);
    sigaction(SIGINT,&action,nullptr);
    sigaction(SIGHUP,&action,nullptr);
    int mem=open("/dev/mem",O_RDWR|O_SYNC|O_CLOEXEC);
    int gpio=open("/dev/gpiomem",O_RDWR|O_SYNC|O_CLOEXEC);
    if(mem<0 || gpio<0){std::perror("PWM device");return 4;}
    auto g=mapPage(gpio,0),p=mapPage(mem,0x3f20c000),c=mapPage(mem,0x3f101000);
    close(gpio);close(mem);
    if(!g || !p || !c || !relinquish()){std::perror("PWM setup");return 5;}
    PwmBus bus(g,p,c,period);
    if(stopping || !bus.start())return 6;
    int result=test?probe(bus):timed?run<ShiftClock::timed>(bus):run<ShiftClock::readback>(bus);
    bus.shutdown();
    if(!bus.Bus::ready() || bus.level()!=OE || (bus.clock[40]&bit(7)))return 8;
    if(!test)reply(STDIN_FILENO,Ack::closed);
    return result;
}
