#pragma once
#include <cstdint>
#include <string>

namespace cp {
struct Place {
    std::string name;
    int lat=0,lon=0; // Hundredths of a degree. An empty name means no location.
    bool operator==(const Place& p)const{return name==p.name&&lat==p.lat&&lon==p.lon;}
};

struct Weather {
    int code=-1;
    double celsius=0;
    bool day=true,stale=false;
    std::int64_t observed=0;
    bool available()const{return code>=0;}
};

enum class Sky { Missing, Clear, Partly, Cloud, Fog, Drizzle, Rain, Snow, Storm };
Sky sky(int code);
Weather parseWeather(const std::string& json,std::int64_t now);
struct App;
void weatherLoop(App& app);
} // namespace cp
