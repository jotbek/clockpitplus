#pragma once
#include "graphics.hpp"
#include "weather.hpp"

namespace cp {
struct ClockStyle {
    std::string layout="auto",font="pixel";
    int size=0;                  // 0 selects the scene's default, 1..4 are fixed.
    int opacity=100,backdrop=100;
    int x=50,y=50;               // Percentage of free space around the clock.
    std::string face="horizon";  // Only the standalone clock uses this field.
};

struct Badge {
    bool enabled=false,face=false,automatic=true;
    int x=100,y=0,size=1,opacity=100,backdrop=78;
};
struct Details {
    Badge date{false,true,true,0,100},weather;
    std::string format="dmy",units="C";
};
struct ClockBounds { int x,y,w,h; };
enum class Layer { Time, Date, Weather };
void standalone(Frame&,const std::tm&,int millis,const std::string& face,int action,
                const Details&,const Weather&);
ClockBounds drawClock(Frame&,const std::tm&,const std::string& id,const ClockStyle&,
                      bool keepBackground=false,int millis=0,int action=-1,
                      const Details& details={},const Weather& weather={},bool showTime=true,
                      Layer edit=Layer::Time);
} // namespace cp
