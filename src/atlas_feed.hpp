#pragma once
#include "graphics.hpp"
#include <chrono>
#include <memory>
#include <string_view>

namespace cp {
// Guarded by App::guard. Only the current browser can replace the display.
// A previously pinned view survives a dropped connection. No addresses,
// coordinates or map tiles cross this boundary.
struct AtlasFeed {
    using Clock=std::chrono::steady_clock;
    using Picture=std::shared_ptr<const Frame>;
    static constexpr int header=36,bytes=64*64*3;
    static constexpr auto lifetime=std::chrono::seconds(8);
    Picture pinned,latest;
    std::string id;
    Clock::time_point deadline{};
    std::uint32_t sequence=0;
    bool live()const{return !id.empty();}
    bool engaged()const{return live()||pinned;}
    Picture picture()const{return latest?latest:pinned;}
    void cancel(){
        latest.reset();sequence=0;id.clear();
    }
    void clear(){cancel();pinned.reset();}
    void expire(Clock::time_point now){if(live() && now>=deadline)cancel();}
    bool start(const std::string& key,Clock::time_point now){
        expire(now);
        if(live()||key.size()!=32)return false;
        id=key;deadline=now+lifetime;return true;
    }
    bool owns(std::string_view key,Clock::time_point now){
        expire(now);
        return live()&&id==key;
    }
    bool keep(std::string_view key,Clock::time_point now){
        if(!owns(key,now))return false;
        deadline=now+lifetime;return true;
    }
    bool finish(std::string_view key,Clock::time_point now,bool pin){
        if(!owns(key,now)||(pin&&!latest))return false;
        if(pin)pinned=latest;
        cancel();return true;
    }
    bool receive(std::string_view packet,Clock::time_point now){
        if(packet.size()!=header+bytes||!owns(packet.substr(0,32),now))return false;
        const auto* p=reinterpret_cast<const unsigned char*>(packet.data()+32);
        std::uint32_t serial=0;
        for(int i=0;i<4;i++)serial=serial*256+*p++;
        if(serial<=sequence)return false;
        auto frame=std::make_shared<Frame>();
        for(int y=0;y<64;y++)for(int x=0;x<64;x++){
            int i=Frame::offset(x,y);
            frame->data[i]=*p++;frame->data[i+1]=*p++;frame->data[i+2]=*p++;
        }
        latest=std::move(frame);sequence=serial;
        deadline=now+lifetime;
        return true;
    }
};
}
