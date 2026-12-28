#pragma once
#include <array>
#include <cstdint>

namespace cp::tank {
enum class Event { Shark, Pearl, Feed, Jellies, Turtles, Dragonfly, Frog, Fry, Moonlight };
inline constexpr std::array events{Event::Shark,Event::Pearl,Event::Feed,Event::Jellies,Event::Turtles};
inline constexpr std::array pondEvents{Event::Feed,Event::Dragonfly,Event::Frog,Event::Fry,Event::Moonlight};
constexpr const char* name(Event event){
    switch(event){
    case Event::Shark:return "shark";
    case Event::Pearl:return "pearl";
    case Event::Feed:return "feed";
    case Event::Jellies:return "jellies";
    case Event::Turtles:return "turtles";
    case Event::Dragonfly:return "dragonfly";
    case Event::Frog:return "frog";
    case Event::Fry:return "fry";
    case Event::Moonlight:return "moonlight";
    }
    return "";
}
constexpr int duration=8000;

struct Bait {
    float x=31.5f,y=31.5f;
    // The preview has already been rotated for the installed panel.
    static constexpr Bait fromScreen(int x,int y,int rotation){
        for(int i=0;i<rotation;i+=90){
            int next=63-x;
            x=y;y=next;
        }
        return {float(x),float(y)};
    }
};

struct Pose {
    Bait p;
    float angle=0,turn=0,kick=0;
};
struct Meal {
    Bait to;
    std::array<Pose,2> from{};
    bool interrupted=false;
    void redirect(Bait next,std::int64_t ms,Event previous,int age);
};

// The real-time effect timer belongs to the renderer. The reef has its
// own quiet stretches in scene time, so a pause freezes every resident.
struct Director {
    Event playing=Event::Shark;
    double next=1750;
    double ambient=-1;
    unsigned turn=0,rest=0;

    void start(double now,Event requested,bool rotate){
        static constexpr std::array visits{Event::Pearl,Event::Feed,Event::Jellies,
            Event::Shark,Event::Turtles,Event::Pearl,Event::Jellies,Event::Turtles,
            Event::Feed,Event::Shark};
        if(rotate){
            if(visits[turn%visits.size()]==playing)++turn;
            playing=visits[turn++%visits.size()];
        }else playing=requested;
        ambient=-1;
        next=now+duration+4100;
    }

    // A natural encounter may fill a long gap, but never start one if a
    // scheduled visit is imminent. Off still leaves the habitat alive.
    int idle(double now,double room){
        if(ambient>=0 && now-ambient>=duration){
            ambient=-1;
        }
        if(now>=next && room>=duration+500){
            static constexpr std::array animals{Event::Pearl,Event::Jellies,Event::Feed,Event::Turtles,
                Event::Jellies,Event::Pearl,Event::Turtles,Event::Feed};
            if(animals[rest%animals.size()]==playing)++rest;
            playing=animals[rest++%animals.size()];
            ambient=now;
            next=now+duration+6500+(rest*3299u)%7500;
        }
        return ambient<0?-1:int(now-ambient);
    }
};
}
