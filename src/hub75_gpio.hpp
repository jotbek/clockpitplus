#pragma once
#include <chrono>
#include <cstdint>

namespace hub75 {
using Word = std::uint32_t;
using Clock = std::chrono::steady_clock;
constexpr Word bit(unsigned n) { return Word(1) << n; }
// BCM pin numbers from Adafruit's single Bonnet schematic.
constexpr Word RED=bit(5)|bit(12), GREEN=bit(13)|bit(16), BLUE=bit(6)|bit(23);
constexpr Word DATA=RED|GREEN|BLUE, OE=bit(4), CLK=bit(17), LAT=bit(21);
constexpr Word ADDR=bit(22)|bit(26)|bit(27)|bit(20)|bit(24);
constexpr Word BUS=DATA|OE|CLK|LAT|ADDR;
constexpr unsigned lines[]={5,13,6,12,16,23};
inline Word address(int row) {
    return ((row&1)?bit(22):0) | ((row&2)?bit(26):0) | ((row&4)?bit(27):0)
         | ((row&8)?bit(20):0) | ((row&16)?bit(24):0);
}
inline void delay_ns(int ns) {
    const auto t=Clock::now();
    while (Clock::now()-t < std::chrono::nanoseconds(ns)) {}
}
struct Bus {
    volatile Word *gpio;
    void set(Word v) { gpio[0x1c/4]=v; }
    void clear(Word v) { gpio[0x28/4]=v; }
    Word level() const { return gpio[0x34/4]&BUS; }
    bool ready() const {
        for (unsigned pin=0; pin<28; ++pin) {
            unsigned fn=(gpio[pin/10] >> (3*(pin%10))) & 7;
            if ((BUS&bit(pin)) && fn!=1) return false;
            if (pin==18 && fn!=0) return false; // possible OE jumper
        }
        return (level()&(OE|CLK|LAT))==OE;
    }
    void blank() { set(OE); clear(CLK|LAT|DATA|ADDR); }
    bool pulse(unsigned plane) {
        clear(OE);
        delay_ns(2000<<plane);
        set(OE);
        return true;
    }
};
} // namespace hub75
