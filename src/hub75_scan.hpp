#pragma once
#include "hub75_frame.hpp"
#include <csignal>
#include <cstdio>

namespace hub75 {
struct ScanFault {
    const char *phase="";
    int row=0,plane=0,part=0,column=0;
    Word expected=0,actual=0;
    void report() const {
        std::fprintf(stderr,
            "HUB75 %s row=%d plane=%d part=%d x=%d expected=%08x actual=%08x xor=%08x\n",
            phase,row,plane,part,column,expected,actual,expected^actual);
    }
};

enum class ShiftClock { timed, readback };

// Only the dedicated Zero 2 W worker uses the readback clock. The first
// volatile GPLEV read drains the peripheral write. Check the settled pins
// on the next read, both before the rising edge and during its high phase.
// The final read separates the falling edge from the next data change.
template<ShiftClock timing,class Port>
inline bool shift(Port &b,const Word *words,Word addr,int y,int p,int k,ScanFault &fault) {
    for (int x=0;x<SIDE;++x) {
        const Word data=words[x];
        b.clear(DATA&~data);
        if (data) b.set(data);
        if constexpr(timing==ShiftClock::readback) {
            (void)b.level();
            if (Word actual=b.level();actual!=(addr|OE|data)) {
                b.blank();
                fault={"setup",y,p,k,x,addr|OE|data,actual};
                return false;
            }
        }else delay_ns(500);
        b.set(CLK);
        (void)b.level();
        if constexpr(timing==ShiftClock::timed)delay_ns(650);
        if (Word actual=b.level();actual!=(addr|OE|CLK|data)) {
            b.blank();
            fault={"shift",y,p,k,x,addr|OE|CLK|data,actual};
            return false;
        }
        b.clear(CLK);
        if constexpr(timing==ShiftClock::readback)(void)b.level();
        else delay_ns(250);
    }
    return true;
}

// Keep OE inactive throughout shifting and latching. Never sleep while lit.
// All DATA, address and clock levels checked before enabling a row.
template<ShiftClock timing=ShiftClock::timed,class Port>
bool scan(Port &b, const Frame &f, const volatile std::sig_atomic_t &quitting, ScanFault &fault) {
    for (int y=0;y<ROWS && !quitting;++y) {
        const Word addr=address(y);
        b.set(OE);
        b.clear(ADDR|CLK|LAT|DATA);
        b.set(addr);
        delay_ns(1000);
        for (int p=0;p<PLANES;++p) {
            const Row &row=f.rows[p][y];
            for (int k=0;k<row.parts();++k) {
                if(!shift<timing>(b,row.mask[k],addr,y,p,k,fault))return false;
                b.clear(DATA);
                b.set(LAT);
                // Drain the write before measuring the latch pulse, as for CLK.
                (void)b.level();
                delay_ns(1000);
                if (Word actual=b.level();actual!=(addr|OE|LAT)) {
                    b.blank();
                    fault={"latch",y,p,k,-1,addr|OE|LAT,actual};
                    return false;
                }
                b.clear(LAT);
                // Drain the falling edge too. The full low interval starts
                // after this read. Only the settled sample can permit OE.
                (void)b.level();
                delay_ns(1200);
                if (Word actual=b.level();actual!=(addr|OE)) {
                    b.blank();
                    fault={"enable-check",y,p,k,-1,addr|OE,actual};
                    return false;
                }
                if (!quitting && !b.pulse(p)) {
                    Word actual=b.level();
                    b.blank();
                    fault={"pulse",y,p,k,-1,addr|OE,actual};
                    return false;
                }
            }
        }
    }
    return true;
}

enum class Result { displayed, dropped, locked, pending };

// A missed shift or latch edge can corrupt the whole row. Abandon the
// scan with OE inactive. A new complete shift can replace a suspect latch.
struct ScanGuard {
    bool locked=false;
    unsigned long long errors=0;
    Clock::time_point last{};

    template<ShiftClock timing=ShiftClock::timed,class Port>
    Result refresh(Port &bus,const Frame &frame,const volatile std::sig_atomic_t &stop,
                   ScanFault &fault,Clock::time_point now) {
        if(locked)return Result::locked;
        if(!valid(frame)){
            bus.blank();
            ++errors;
            locked=true;
            fault={"invalid-frame"};
            return Result::locked;
        }
        if(scan<timing>(bus,frame,stop,fault))return Result::displayed;
        delay_ns(2000);
        const bool idle=bus.level()==OE && bus.ready();
        delay_ns(2000);
        const bool settled=idle && bus.level()==OE;
        const bool clock_only=fault.column>=0 && (fault.expected&CLK) &&
                              (fault.expected^fault.actual)==CLK;
        const bool latch_only=fault.column<0 && (fault.expected&LAT) &&
                              (fault.expected^fault.actual)==LAT;
        // A second fault in five seconds, any other signal error, or a bus
        // that cannot be blanked reliably requires operator intervention.
        locked=!(clock_only || latch_only) || !settled || (errors && now-last<std::chrono::seconds(5));
        last=now;
        ++errors;
        return locked ? Result::locked : Result::dropped;
    }
};
} // namespace hub75
