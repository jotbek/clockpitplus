#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

// Local SOCK_SEQPACKET messages between the unprivileged processes.
// No paths, commands or game files pass through the browser protocol.
namespace cp::game {
inline constexpr int socketFd=3;
inline constexpr int width=320, height=200, sampleRate=16000;
inline constexpr unsigned maxSamples=1024;
struct Pad {
    std::uint16_t held=0, pressed=0;
    std::uint16_t paused=0,input=0;
};
// A new helper advertises the extended socket message in viewHeight.
// Existing helpers keep receiving the original eight-byte digital pad.
inline constexpr std::uint32_t motionFlag=1u<<16;
struct Controller {
    Pad pad{};
    std::int16_t turn=0;   // Stick deflection, -100 to 100.
    std::uint16_t aim=0;   // Cumulative horizontal travel, modulo 65536.
};
static_assert(sizeof(Controller)==12 && offsetof(Controller,pad)==0);
struct Status {
    std::int16_t health=-1,armor=-1,ammo=-1;
    std::uint16_t input=0;
    bool visible()const{return health>=0;}
};
struct Packet {
    std::uint32_t seq=0, samples=0;
    std::uint32_t viewHeight=height;
    std::array<std::uint16_t,256> palette{};
    std::array<std::uint8_t,width*height> pixels{};
    std::array<std::int16_t,2*maxSamples> pcm{};
    Status status{};
};
static_assert(std::is_trivially_copyable_v<Packet> && sizeof(Packet)<81920);
} // namespace cp::game
