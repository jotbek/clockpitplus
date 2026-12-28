#pragma once
#include "app.hpp"
#include <openssl/rand.h>
#include <stdexcept>
#include <string_view>

namespace cp {
inline std::string transferId(){
    unsigned char bytes[16];
    if(RAND_bytes(bytes,sizeof bytes)!=1)throw std::runtime_error("Transfer ID unavailable");
    constexpr char hex[]="0123456789abcdef";
    std::string id;
    for(unsigned b:bytes){id+=hex[b>>4];id+=hex[b&15];}
    return id;
}
// One incomplete upload lives in RAM, separate from the immutable playing clip.
// The HTTP write mutex guards all methods. No filenames or codecs reach the Pi.
struct MediaUpload {
    static constexpr int limit=300, chunk=8, frameSize=64*64*3, header=34;
    static constexpr auto lifetime=std::chrono::seconds(60);
    std::shared_ptr<Clip> clip;
    std::string id;
    int total=0;
    Time::time_point deadline{};

    void start(int count,int rate,int seconds,Time::time_point now){
        if(count<1 || count>limit || rate<1 || rate>30 || count>rate*30 ||
           seconds<5 || seconds>600)throw std::invalid_argument("Invalid clip dimensions");
        auto nextId=transferId();
        auto next=std::make_shared<Clip>();
        next->frames.reserve(count);
        next->fps=rate;
        next->duration=seconds;
        clip=std::move(next);
        id=std::move(nextId);
        total=count;
        deadline=now+lifetime;
    }
    void clear(){clip.reset();id.clear();total=0;}
    void expire(Time::time_point now){if(clip && now>=deadline)clear();}
    bool matches(std::string_view key,Time::time_point now){
        expire(now);
        return clip && key==id;
    }
    int received()const{return clip?int(clip->frames.size()):0;}
    bool complete()const{return clip && received()==total;}
    bool append(std::string_view packet,Time::time_point now){
        if(packet.size()<=header || packet.size()>header+chunk*frameSize ||
           (packet.size()-header)%frameSize || !matches(packet.substr(0,32),now))return false;
        auto p=reinterpret_cast<const unsigned char*>(packet.data());
        const int offset=p[32]*256+p[33],count=int(packet.size()-header)/frameSize;
        if(offset!=received() || offset+count>total)return false;
        p+=header;
        for(int i=0;i<count;++i){
            auto &dst=clip->frames.emplace_back().data;
            for(int y=0;y<64;++y)for(int x=0;x<64;++x){
                const int k=Frame::offset(x,y);
                dst[k]=*p++;dst[k+1]=*p++;dst[k+2]=*p++;
            }
        }
        deadline=now+lifetime;
        return true;
    }
};
}
