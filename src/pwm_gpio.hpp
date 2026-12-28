#pragma once
#include "hub75_frame.hpp"
#include <cstdio>

// BCM2837 only. A 4--18 link on the single RGB Matrix Bonnet is required.
// PWM0 generates active-low OE. GPIO4 remains an input for readback.
// PLLD / 50 gives 10 ticks per microsecond. The local service fixes the
// ceiling. Frames may only request brightness levels within that envelope.
namespace hub75 {
constexpr Word pwmTicks(const char *us){
    if(!us)return 20;
    if(us[0]=='1' && us[1]=='6' && !us[2])return EXTENDED_TICKS;
    if(!us[0] || us[1])return 0;
    switch(us[0]){
    case '2': case '3': case '4': case '6': case '8': return (us[0]-'0')*10u;
    default: return 0;
    }
}
struct PwmBus : Bus {
    volatile Word *pwm, *clock;
    static constexpr unsigned CTL=0, STA=1, DMAC=2, RANGE=4, FIFO=6;
    static constexpr unsigned CLKCTL=0xa0/4, CLKDIV=0xa4/4;
    static constexpr Word KEY=0x5a000000, SOURCE=6, DIV=50u<<12;
    static constexpr Word ENABLE=bit(4), BUSY=bit(7);
    static constexpr Word INVERT=bit(4), USE_FIFO=bit(5), FLUSH=bit(6);
    static constexpr Word IDLE=INVERT|USE_FIFO, RUN=IDLE|bit(0);
    static constexpr Word EMPTY=bit(1), FAULTS=bit(2)|bit(3)|bit(8);
    static constexpr Word FEEDBACK=bit(18);
    const Word ceiling;
    Word period;
    Word oldClock=0,oldDivider=0,oldRange=0;
    bool clockOwned=false,pinsOwned=false;
    PwmBus(volatile Word *g,volatile Word *p,volatile Word *c,Word ticks)
        :Bus{g},pwm(p),clock(c),ceiling(ticks),period(ticks){}
    PwmBus(const PwmBus&)=delete;
    ~PwmBus(){shutdown();}

    unsigned mode(unsigned n)const{return (gpio[n/10]>>(3*(n%10)))&7;}
    void mode(unsigned n,unsigned fn){
        const unsigned shift=3*(n%10);
        gpio[n/10]=(gpio[n/10]&~(7u<<shift))|(fn<<shift);
        (void)gpio[n/10];
        delay_ns(2000);
    }
    bool bothHigh() const {return (gpio[0x34/4]&(OE|FEEDBACK))==(OE|FEEDBACK);}
    bool ready() const {
        if(mode(4)!=0 || mode(18)!=2 || !bothHigh()) return false;
        for(unsigned n=0;n<28;++n)if((bit(n)&(BUS&~OE)) && mode(n)!=1)return false;
        return level()==OE && (clock[CLKCTL]&(BUSY|ENABLE|15))==(BUSY|ENABLE|SOURCE)
               && clock[CLKDIV]==DIV && pwm[RANGE]==period;
    }
    bool clockBusy(bool busy){
        auto deadline=Clock::now()+std::chrono::milliseconds(2);
        do{if(bool(clock[CLKCTL]&BUSY)==busy)return true;}while(Clock::now()<deadline);
        return false;
    }
    bool dim(int brightness){
        if(brightness<0 || brightness>brightnessLimit(ceiling) || !ready())return false;
        const Word next=exposureTicks(brightness,ceiling);
        if(next==period)return true;
        if(next<20 || next>ceiling || (pwm[CTL]&1) || (pwm[STA]&(EMPTY|FAULTS))!=EMPTY)
            return false;
        // Change range only between complete scans, with OE inactive.
        period=next;
        pwm[RANGE]=next;
        delay_ns(10000);
        return ready();
    }
    static bool error(const char *msg){
        std::fprintf(stderr,"PWM: %s\n",msg);
        return false;
    }
    bool clearAndCheckLink(){
        // Empty the shift register and latch black before testing the jumper.
        // Never drive GPIO18 against GPIO4, including during mode changes.
        Bus::blank();
        delay_ns(2000);
        if(!bothHigh() || level()!=OE)return false;
        for(int i=0;i<64;++i){
            set(CLK); delay_ns(1000);
            if(level()!=(CLK|OE))return false;
            clear(CLK); delay_ns(1000);
        }
        set(LAT); delay_ns(2000);
        if(level()!=(LAT|OE))return false;
        clear(LAT); delay_ns(2000);
        if(level()!=OE)return false;
        for(int i=0;i<8;++i){
            clear(OE);delay_ns(2000);
            const Word low=gpio[0x34/4];
            set(OE);delay_ns(2000);
            if((low&(OE|FEEDBACK)) || !bothHigh())return false;
        }
        return true;
    }
    bool start(){
        if(period<20 || (period>80 && period!=EXTENDED_TICKS))return error("invalid PWM range");
        if(!Bus::ready())return error("unexpected pin modes");
        if((clock[CLKCTL]&(BUSY|ENABLE)) || pwm[CTL] || (pwm[DMAC]&bit(31)))
            return error("PWM already occupied");
        if(!clearAndCheckLink()){Bus::blank();return error("GPIO4 to GPIO18 link check failed");}
        oldClock=clock[CLKCTL]&0x00ffffff;
        oldDivider=clock[CLKDIV]&0x00ffffff;
        oldRange=pwm[RANGE];
        clockOwned=true;
        clock[CLKCTL]=KEY|SOURCE;
        delay_ns(10000);
        clock[CLKDIV]=KEY|DIV;
        delay_ns(10000);
        clock[CLKCTL]=KEY|SOURCE|ENABLE;
        if(!clockBusy(true))return error("PWM clock did not start");
        pwm[CTL]=IDLE|FLUSH;
        delay_ns(10000);
        pwm[STA]=FAULTS|bit(4);
        pwm[RANGE]=period;
        delay_ns(10000);
        if(!(pwm[STA]&EMPTY) || pwm[RANGE]!=period || clock[CLKDIV]!=DIV)
            return error("timer preflight failed");
        pinsOwned=true;
        mode(4,0);
        if(mode(4)!=0)return error("GPIO4 is not an input");
        mode(18,2); // ALT5 = PWM0
        if(!ready())return error("PWM output not idle");
        return true;
    }
    void blank(){
        if((pwm[CTL]&1) || !(pwm[STA]&EMPTY))pwm[CTL]=IDLE|FLUSH;
        (void)pwm[STA];
        Bus::blank();
    }
    bool pulseError(const char *phase,Word status,Word levels){
        blank();
        std::fprintf(stderr,"PWM %s status=%x levels=%x ctl=%x clk=%x div=%x\n",
                     phase,status,levels,pwm[CTL],clock[CLKCTL],clock[CLKDIV]);
        return false;
    }
    bool pulse(unsigned plane){
        Word status=pwm[STA];
        if(plane>1 || (status&(EMPTY|FAULTS))!=EMPTY || !bothHigh())
            return pulseError("before",status,gpio[0x34/4]);
        // Arm only after queuing the complete pulse and two inactive periods.
        // Pausing the Linux task cannot prolong a pulse or repeat the active word.
        pwm[FIFO]=period;
        if(plane)pwm[FIFO]=period;
        pwm[FIFO]=0;
        pwm[FIFO]=0;
        status=pwm[STA];
        if(status&(EMPTY|FAULTS))return pulseError("queued",status,gpio[0x34/4]);
        pwm[CTL]=RUN;
        const auto limit=Clock::now()+std::chrono::microseconds(80);
        while(!((status=pwm[STA])&EMPTY)){
            if(Clock::now()>=limit && !(pwm[STA]&EMPTY)){
                pwm[CTL]=IDLE|FLUSH;
                return pulseError("timeout",status,gpio[0x34/4]);
            }
        }
        const Word levels=gpio[0x34/4];
        pwm[CTL]=IDLE|FLUSH;
        (void)pwm[STA];
        if((status&FAULTS) || (levels&(OE|FEEDBACK))!=(OE|FEEDBACK))
            return pulseError("end",status,levels);
        if(!bothHigh())return pulseError("reset",pwm[STA],gpio[0x34/4]);
        return true;
    }
    void shutdown(){
        if(!clockOwned)return;
        blank();
        delay_ns(3000);
        if(pinsOwned){
            mode(18,0);
            if(mode(18)==0){set(OE);mode(4,1);set(OE);}
            pinsOwned=false;
        }
        pwm[CTL]=FLUSH;
        delay_ns(3000);
        pwm[CTL]=0;
        pwm[RANGE]=oldRange;
        pwm[STA]=FAULTS|bit(4);
        clock[CLKCTL]=KEY|SOURCE;
        if(clockBusy(false)){
            clock[CLKDIV]=KEY|oldDivider;
            clock[CLKCTL]=KEY|oldClock;
        }else error("clock did not stop");
        clockOwned=false;
    }
};
} // namespace hub75
