#pragma once
#include "game_wire.hpp"
#include <chrono>
#include <memory>
#include <string>
#include <vector>

namespace cp::game {
using Clock=std::chrono::steady_clock;

// The HTTP handler copies immutable frames under App::guard, then packs and
// compresses them after releasing the lock. A phone can never stall GPIO.
struct Batch {
    std::uint32_t cursor=0;
    bool reset=false;
    std::vector<std::shared_ptr<const Packet>> frames;
    std::string encode(int quality,bool sound)const;
};

class Player {
public:
    Player()=default;
    Player(const Player&)=delete;
    Player& operator=(const Player&)=delete;
    ~Player();
    void configure(bool simulate);
    bool available()const{return !file.empty();}
    std::string title()const;
    bool active()const{return fd>=0;}
    bool owns(const std::string& id)const{return active() && id==session;}
    bool paused()const{return pad.paused;}
    double rate()const{return measured;}
    const Packet* latest()const{return count?history[serial%capacity].get():nullptr;}
    std::string start();
    void control(unsigned sequence,std::uint16_t held,std::uint16_t pressed,bool pause,int tone);
    Batch since(std::uint32_t after)const;
    void tick(Clock::time_point now);
    void stop();
private:
    static constexpr unsigned capacity=14;
    std::string root,saves,file,session;
    int fd=-1,pid=-1;
    unsigned serial=0,count=0,inputId=0,rateCount=0;
    double measured=0;
    Clock::time_point lastInput{},lastFrame{},lastRate{},closing{};
    Pad pad{};
    std::array<std::shared_ptr<const Packet>,capacity> history{};
    std::shared_ptr<Packet> pending;
    void reap();
};
} // namespace cp::game
