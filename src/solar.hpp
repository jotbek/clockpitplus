#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace cp::tour {
constexpr int overview=4200, flight=3600, visit=6200, leg=flight+visit;
constexpr int home=overview+8*leg, cycle=home+4400;
constexpr int landing(int planet){return overview+flight+leg*planet;}

// The button advances the route, not the clock that measures an effect.
// Retain the new phase on arrival, including across Neptune -> Mercury.
struct Route {
    static constexpr int jump=2200;
    double start=-jump,from=0,to=0;
    double position(double elapsed)const{
        double age=elapsed-start;
        if(age>=jump)return to+age-jump;
        double u=std::clamp(age/jump,0.,1.);
        return from+(to-from)*u*u*(3-2*u);
    }
    void advance(double elapsed){
        double current=position(elapsed);
        double next=std::max(current,to);
        const double base=std::floor(next/cycle)*cycle;
        to=base+cycle+landing(0);
        for(int p=0;p<8;p++)if(base+landing(p)>next){
            to=base+landing(p);
            break;
        }
        from=current;
        start=elapsed;
    }
    std::int64_t sample(double elapsed)const{
        return std::int64_t(std::fmod(position(elapsed),double(cycle)));
    }
};
} // namespace cp::tour
