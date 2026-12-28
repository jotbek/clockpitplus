#include "app.hpp"
#include <httplib.h>
#include <nlohmann/json.hpp>

namespace cp {
using namespace std::chrono;

// Open-Meteo's WMO interpretation table. Reject unknown codes instead of
// turning a missing or unrecognised reading into a sunny day.
Sky sky(int code){
    switch(code){
    case 0: return Sky::Clear;
    case 1:case 2: return Sky::Partly;
    case 3: return Sky::Cloud;
    case 45:case 48: return Sky::Fog;
    case 51:case 53:case 55:case 56:case 57: return Sky::Drizzle;
    case 61:case 63:case 65:case 66:case 67:case 80:case 81:case 82: return Sky::Rain;
    case 71:case 73:case 75:case 77:case 85:case 86: return Sky::Snow;
    case 95:case 96:case 99: return Sky::Storm;
    default: return Sky::Missing;
    }
}

Weather parseWeather(const std::string& body,std::int64_t now){
    using J=nlohmann::json;
    try{
        const auto json=J::parse(body,[](int depth,J::parse_event_t,J&){
            if(depth>6)throw std::invalid_argument("Weather response is too deep");
            return true;
        });
        const auto& c=json.at("current");
        const auto& code=c.at("weather_code");
        const auto& temp=c.at("temperature_2m");
        const auto& day=c.at("is_day");
        const auto& stamp=c.at("time");
        if(!code.is_number_integer()||code<0||code>99||sky(code.get<int>())==Sky::Missing||
           !day.is_number_integer()||day<0||day>1||!temp.is_number()||temp< -100||temp>70||
           !stamp.is_number_integer()||stamp<now-3600||stamp>now+300)return {};
        return {code.get<int>(),temp.get<double>(),day==1,false,stamp.get<std::int64_t>()};
    }catch(const std::exception&){return {};}
}

namespace {
Weather fetch(const Place& p){
    // A fixed HTTPS destination and numeric parameters only. No account
    // credentials, search text or device identifiers leave the clock.
    try{
        httplib::SSLClient client("api.open-meteo.com");
        client.set_ca_cert_path("/etc/ssl/certs/ca-certificates.crt");
        client.enable_server_certificate_verification(true);
        client.set_connection_timeout(2);
        client.set_read_timeout(3);
        client.set_write_timeout(2);
        std::string data;
        auto result=client.Get("/v1/forecast?latitude="+std::to_string(p.lat/100.)+
            "&longitude="+std::to_string(p.lon/100.)+
            "&current=temperature_2m,weather_code,is_day&timeformat=unixtime",
            [&](const char* chunk,std::size_t n){
                if(n>8192-data.size())return false;
                data.append(chunk,n);
                return true;
            });
        if(result && result->status==200)return parseWeather(data,std::time(nullptr));
    }catch(const std::exception&){}
    return {};
}
}

void weatherLoop(App& app){
    // Wait with the mutex released. Never do DNS, TLS or JSON work on the
    // display thread or while holding the settings lock.
    std::unique_lock<std::mutex> lock(app.guard);
    auto& changed=app.weatherChanged;
    int failures=0;
    while(!app.stop){
        changed.wait(lock,[&]{return app.stop||app.settings.wantsWeather();});
        if(app.stop)break;
        const auto version=app.weatherVersion;
        const auto place=app.settings.place;
        lock.unlock();
        Weather sample=fetch(place);
        lock.lock();
        if(app.stop)break;
        if(version!=app.weatherVersion){failures=0;continue;}
        app.weatherError=!sample.available();
        if(!app.weatherError){
            app.weather=sample;
            failures=0;
        }else{
            failures=std::min(failures+1,5);
            if(app.weather.available())app.weather.stale=true;
        }
        // A brief outage keeps the last reading with a stale marker.
        // Old observations expire independently of the retry schedule.
        int delay=failures?std::min(900,60<<(failures-1)):900;
        changed.wait_for(lock,seconds(delay),[&]{return app.stop||version!=app.weatherVersion;});
        if(version!=app.weatherVersion)failures=0;
    }
}
} // namespace cp
