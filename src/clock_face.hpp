#pragma once
#include "graphics.hpp"

namespace cp {
struct ClockStyle {
    std::string layout="auto",font="pixel";
    int size=0;                  // 0 selects the scene's default, 1..4 are fixed.
    int opacity=100,backdrop=100;
    int x=50,y=50;               // Percentage of free space around the clock.
    std::string face="horizon";  // Only the standalone clock uses this field.
};

struct ClockBounds { int x,y,w,h; };
void standalone(Frame&,const std::tm&,int millis,const std::string& face,int action);
ClockBounds drawClock(Frame&,const std::tm&,const std::string& id,const ClockStyle&,
                      bool keepBackground=false,int millis=0,int action=-1);
}
