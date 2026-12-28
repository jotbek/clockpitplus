#pragma once
#include "graphics.hpp"
#include <chrono>
#include <vector>

namespace cp {
// A single short history for all viewers, guarded by App::guard. It never
// holds up the scan loop waiting for network traffic or a slow browser.
struct PreviewBuffer {
    static constexpr int hz=25;
    static constexpr std::size_t capacity=8;
    struct Batch {
        std::uint64_t cursor;
        bool reset;
        std::vector<Frame> frames;
    };

    // Leave a gap in the sequence so clients drop buffered frames on cuts.
    void clear(){if(count)++serial;count=0;}
    void push(const Frame& frame,std::chrono::steady_clock::time_point now){
        using namespace std::chrono;
        const auto tick=duration_cast<milliseconds>(now.time_since_epoch()).count()/(1000/hz);
        if(count && tick==slot)return;
        if(tick>slot+1 || tick<slot)clear();
        slot=tick;
        data[++serial%capacity]=frame;
        count=std::min(capacity,count+1);
    }
    Batch since(std::uint64_t after)const{
        // A late viewer starts from the newest frame. Never send an old
        // scene or build up seconds of latency on a congested connection.
        const bool reset=!after || after>serial || serial-after>count;
        const auto n=reset?std::min<std::size_t>(1,count):std::size_t(serial-after);
        Batch out{serial,reset,{}};
        out.frames.reserve(n);
        for(auto i=n;i>0;--i)out.frames.push_back(data[(serial+1-i)%capacity]);
        return out;
    }
private:
    std::array<Frame,capacity> data{};
    std::int64_t slot=0;
    std::uint64_t serial=0;
    std::size_t count=0;
};
} // namespace cp
