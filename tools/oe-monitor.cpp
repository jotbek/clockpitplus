// Sample the output-enable line on another CPU without changing any pins.
// The elapsed time between first and last low samples is an estimate, not
// a calibrated edge measurement. Reject observations with large sampling gaps.
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include "hub75_gpio.hpp"

int main(int argc,char **argv){
    using namespace std::chrono;
    using namespace hub75;
    int secondsToRun=20;
    if(argc==2){
        const auto end=argv[1]+std::strlen(argv[1]);
        auto read=std::from_chars(argv[1],end,secondsToRun);
        if(read.ec!=std::errc{} || read.ptr!=end)secondsToRun=0;
    }
    if(argc>2 || secondsToRun<1 || secondsToRun>90){
        std::fputs("oe-monitor [seconds: 1..90]\n",stderr);
        return 2;
    }
    const int fd=open("/dev/gpiomem",O_RDONLY|O_SYNC|O_CLOEXEC);
    if(fd<0){std::perror("gpiomem");return 2;}
    void *base=mmap(nullptr,4096,PROT_READ,MAP_SHARED,fd,0);
    close(fd);
    if(base==MAP_FAILED){std::perror("mmap");return 2;}
    auto g=static_cast<volatile const Word *>(base);
    constexpr Word sense=bit(18);
    auto previous=Clock::now(),first=previous;
    const auto end=previous+seconds(secondsToRun);
    bool active=false,continuous=false,seenHigh=false;
    long long mx=0,count=0,discarded=0,over8=0,over16=0,over50=0;
    long long lowSamples=0,bothLow=0,highSamples=0,bothHigh=0;
    while(true){
        const Word level=g[0x34/4];
        const auto now=Clock::now();
        if(now>=end)break;
        if(active && now-previous>nanoseconds(1500))continuous=false;
        if(!(level&OE)){
            if(!active){first=now;active=true;continuous=seenHigh;}
            if(level&(CLK|LAT))continuous=false;
            if(now-first>nanoseconds(600)){
                ++lowSamples;
                if(!(level&sense))++bothLow;
            }
        }else{
            seenHigh=true;
            if(active){
                const long long ns=duration_cast<nanoseconds>(previous-first).count();
                if(!continuous || ns<=500)++discarded;
                else{
                    ++count;
                    mx=std::max(mx,ns);
                    if(ns>8000)++over8;
                    if(ns>16000)++over16;
                    if(ns>50000)++over50;
                }
                active=false;
            }
            if(level&CLK){
                ++highSamples;
                if(level&sense)++bothHigh;
            }
        }
        previous=now;
    }
    munmap(base,4096);
    std::printf("OE seconds=%d count=%lld discarded=%lld max_ns=%lld "
                ">8us=%lld >16us=%lld >50us=%lld "
                "GPIO18_follows_low=%lld/%lld high=%lld/%lld\n",
                secondsToRun,count,discarded,mx,over8,over16,over50,
                bothLow,lowSamples,bothHigh,highSamples);
    return count?0:1;
}
