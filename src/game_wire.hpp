#pragma once
#include <array>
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
struct Status {
    std::int16_t health=-1,armor=-1,ammo=-1;
    std::uint16_t input=0;
    bool visible()const{return health>=0;}
};
struct Packet {
    std::uint32_t seq=0, samples=0;
    std::array<std::uint8_t,64*64*3> led{}; // Column-major RGB, as in Frame.
    std::array<std::uint16_t,256> palette{};
    std::array<std::uint8_t,width*height> pixels{};
    std::array<std::int16_t,2*maxSamples> pcm{};
    Status status{};
};
static_assert(std::is_trivially_copyable_v<Packet> && sizeof(Packet)<81920);
} // namespace cp::game
