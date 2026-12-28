// Standalone check with no engine, game media or GPIO access.
#include "game_led.hpp"
#include "hub75_frame.hpp"
#include <cassert>
#include <cstdio>

int main(){
    const cp::game::LedTone curve;
    hub75::Pixels image{};
    for(int x=0;x<256;x++)for(int c=0;c<3;c++)image[3*x+c]=x;
    image[900]=25;image[901]=20;image[902]=11;
    image[903]=25;
    curve.apply(image);
    assert(image[0]==0 && image[765]==255);
    for(int i=1;i<256;i++){
        assert(image[3*i]>=image[3*i-3]);
        assert(image[3*i]==image[3*i+1] && image[3*i]==image[3*i+2]);
    }
    assert(image[900]>=hub75::stableChannel(280,160));
    assert(image[900]>image[901] && image[901]>image[902]);
    assert(image[903]==image[900] && !image[904] && !image[905]);
    cp::game::Contrast detail;
    hub75::Pixels gray{};
    for(int value:{0,25,48,100,255}){
        gray.fill(value);
        auto out=gray;
        detail.apply(out);
        for(int i=1;i<64;i++){out=gray;detail.apply(out);}
        for(auto c:out)assert(c==out[0]);
        if(value==0 || value==255)assert(out[0]==value);
        else assert(out[0]>=128 && out[0]<=223);
        const auto settled=out;
        out=gray;detail.apply(out);assert(out==settled);
    }
    hub75::Encoder encoder;
    hub75::Frame frame;
    for(int level:{1,39,128,255,280,510}){
        encoder.encode(image,1,frame,level,160);
        assert(hub75::valid(frame) && frame.peak<=hub75::PEAK);
    }
    std::puts("PASS  game shadows, neutral ramp, channel isolation and active channel limit");
}
