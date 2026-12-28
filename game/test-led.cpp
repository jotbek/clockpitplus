// Standalone check with no engine, game media or GPIO access.
#include "game_led.hpp"
#include "hub75_frame.hpp"
#include <cassert>
#include <cstdio>
#include <set>

// A 72 x 60 source rectangle appears square on an aspect-correct display.
// Thin, shifting edge tests are generated here without engine assets.
static void framing(){
    using namespace cp::game;
    Packet frame;
    Picture out{};
    frame.palette[1]=0xffff;
    frame.status.health=100;
    for(int lines:{168,200}){
        frame.viewHeight=lines;
        for(auto mode:{Framing::Square,Framing::Classic,Framing::Focus}){
            frame.pixels.fill(1);
            const auto view=resample(frame,mode,out);
            assert(view.top>=0 && view.end()<=sceneRows && view.width<=width);
            for(int y=0;y<64;y++)for(int x=0;x<64;x++){
                const auto light=out[3*(x*64+y)];
                assert(light==(y>=view.top && y<view.end()?255:0));
            }
            frame.pixels.fill(0);
            for(int y=lines/2-30;y<lines/2+30;y++)
                for(int x=124;x<196;x++)frame.pixels[y*width+x]=1;
            resample(frame,mode,out);
            double horizontal=0,vertical=0;
            for(int i=0;i<64;i++){
                horizontal+=out[3*(i*64+view.top+view.rows/2)]/255.;
                vertical+=out[3*(32*64+i)]/255.;
            }
            std::printf("Area %dx%d to 64x%d, square %.2f x %.2f LEDs\n",
                        view.width,view.height,view.rows,horizontal,vertical);
            if(mode!=Framing::Square)assert(std::abs(horizontal-vertical)<.2);
            // Every one-pixel vertical line contributes the same energy
            // as it moves through five phases, including between LEDs.
            for(int shift=0;shift<5;shift++){
                frame.pixels.fill(0);
                for(int y=0;y<lines;y++)frame.pixels[y*width+149+shift]=1;
                resample(frame,mode,out);
                int sum=0;
                for(int i=0;i<64;i++)sum+=out[3*(i*64+20)];
                assert(std::abs(sum*view.width/255.-64)<1.5);
            }
            counters(out,frame.status,view.end());
            for(int i=0;i<64;i++)assert(!out[3*(64*i+view.end())]);
        }
    }
    // A wide menu must be readable at either edge even after zooming.
    frame.pixels.fill(0);frame.status={};
    for(int y=0;y<height;y++)frame.pixels[y*width]=frame.pixels[(y+1)*width-1]=1;
    auto menu=resample(frame,Framing::Focus,out);
    assert(menu.width==320 && menu.rows==48 && out[3*16]>0 && out[3*(63*64+16)]>0);
}

// Flat stone, adjacent light walls and a dark recess after actual PWM
// quantization. All three channels share the hardware's spatial rank.
static void surfaces(){
    using namespace cp::game;
    Picture picture{};
    const unsigned shades[]={0,16,36,64,96,132,174,255};
    for(int x=0;x<64;x++)for(int y=6;y<46;y++){
        auto* rgb=&picture[3*(x*64+y)];
        const unsigned value=shades[x/8];
        rgb[0]=rgb[2]=value;
        rgb[1]=value && value<255?value+4:value;
    }
    Contrast filter;
    filter.apply(picture,defaultContrast,true,6,46);
    hub75::Encoder encoder;
    hub75::Frame frame;
    encoder.encode(picture,0,frame,280,160);
    assert(hub75::valid(frame));
    int energy[8]{};
    for(int x=0;x<64;x++)for(int y=0;y<64;y++){
        const auto* rgb=&picture[3*(x*64+y)];
        assert(rgb[0]==rgb[1] && rgb[0]==rgb[2]);
        if(y<6 || y>=46)assert(!rgb[0]);
        else energy[x/8]+=(encoder.weighted[rgb[0]]+encoder.rank[(y%16)*16+x%16])>>8;
    }
    assert(energy[0]==0 && energy[1]>75 && energy[7]==8*40*3);
    for(int i=1;i<8;i++)assert(energy[i]>energy[i-1]+24);
    // Pausing, changing the slider and returning must not alter exposure.
    Picture again{};
    again.fill(220);
    const auto frozen=again;
    filter.apply(again,38,false);
    auto other=frozen;
    filter.apply(other,100,false);
    assert(again!=other);
    other=frozen;
    filter.apply(other,38,false);
    assert(again==other);
}

int main(){
    using namespace cp::game;
    framing();
    surfaces();
    Contrast curve;
    Picture ramp{};
    for(int x=0;x<64;x++)for(int y=0;y<64;y++)
        for(int c=0;c<3;c++)ramp[3*(x*64+y)+c]=std::min(255,4*x+x/16);
    auto at=[&](int slider){
        auto out=ramp;
        curve.apply(out,slider,false);
        return out;
    };
    const auto soft=at(0),medium=at(defaultContrast),hard=at(100);
    assert(soft[0]==0 && medium[0]==0 && hard[0]==0);
    assert(soft.back()==255 && medium.back()==255 && hard.back()==255);
    assert(soft[3*64*2]>medium[3*64*2] && medium[3*64*2]>hard[3*64*2]);
    assert(soft[3*64*35]<medium[3*64*35] && medium[3*64*35]<hard[3*64*35]);
    assert(medium==at(defaultContrast));
    std::set<std::pair<int,int>> steps;
    for(int s=0;s<=100;s++){
        auto rgb=at(s);
        steps.emplace(rgb[3*64*2],rgb[3*64*35]);
        for(int i=0;i<4096;i++){
            assert(rgb[i*3]==rgb[i*3+1] && rgb[i*3]==rgb[i*3+2]);
            if(i>=64)assert(rgb[i*3]+2>=rgb[(i-64)*3]);
        }
    }
    assert(steps.size()>50);
    Picture neutral{};
    neutral.fill(0);
    neutral[3*7]=127;
    curve.apply(neutral,100);
    assert(neutral[3*7] && !neutral[3*7+1] && !neutral[3*7+2]);
    auto base=medium;
    counters(base,{});
    assert(base==medium);
    hub75::Encoder encoder;
    hub75::Frame frame;
    for(int value:{0,1,6,9,10,25,60,99,100,200,600,999}){
        auto a=soft,b=hard;
        const Status status{std::int16_t(value),std::int16_t(value),std::int16_t(value?value:-1)};
        counters(a,status);counters(b,status);
        for(int x=0;x<64;x++)for(int y=0;y<64;y++)for(int c=0;c<3;c++){
            const int pos=(64*x+y)*3+c;
            if(y>=sceneRows)assert(a[pos]==b[pos]);
            else assert(a[pos]==soft[pos]);
            if(y==sceneRows || y==63)assert(!a[pos]);
        }
        for(int level:{1,39,128,255,280,510}){
            encoder.encode(a,1,frame,level,160);
            assert(hub75::valid(frame) && frame.peak<=hub75::PEAK);
        }
    }
    std::printf("PASS  %zu contrast pairs, neutral ramp, status isolation and peak channel limit\n",steps.size());
}
