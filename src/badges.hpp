#pragma once
#include "clock_face.hpp"

namespace cp::badges {
const char* day(const std::tm&);
const char* month(const std::tm&);
std::string date(const std::tm&,const Details&);
int temperatureWidth(const Weather&,const Details&);
void temperature(Frame&,int x,int y,const Weather&,const Details&,Color tint);
void icon(Frame&,int x,int y,const Weather&,int millis);
int weatherWidth(const Weather&,const Details&);
void conditions(Frame&,int x,int y,const Weather&,const Details&,int millis,Color tint);

using Obstacles=std::array<ClockBounds,3>;
ClockBounds paint(Frame&,const std::tm&,int millis,const Details&,const Weather&,
                  Obstacles,bool alone,const ClockStyle&,Layer edit);
} // namespace cp::badges
