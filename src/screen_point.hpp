#pragma once

namespace cp {
struct ScreenPoint {
    float x=31.5f,y=31.5f;

    // Undo the installed panel's rotation to recover scene coordinates.
    static constexpr ScreenPoint fromScreen(int x,int y,int rotation){
        for(int i=0;i<rotation;i+=90){
            int next=63-x;
            x=y;y=next;
        }
        return {float(x),float(y)};
    }
};
} // namespace cp
