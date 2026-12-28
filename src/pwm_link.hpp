#pragma once
#include "hub75_scan.hpp"
#include <cerrno>
#include <cstring>
#include <sys/socket.h>
#include <sys/un.h>
#include <type_traits>
#include <unistd.h>

namespace hub75 {
// A local, fixed-size exchange. Only a validated set of masks crosses to
// the scanner. No addresses, register values, timings or FDs are accepted.
static_assert(std::is_trivially_copyable_v<Frame>);
static_assert(sizeof(Frame)==82192);
// The versioned greeting advertises the worker's ceiling in 100 ns units.
enum class Ack:std::uint32_t { shown=0x43500201, dropped, locked, closed };
inline Ack greeting(unsigned ceiling){return Ack(0x43500300u+ceiling);}
inline int readCeiling(Ack ack){
    for(int ticks:{20,30,40,60,80,EXTENDED_TICKS})if(ack==greeting(ticks))return ticks;
    return 0;
}
inline bool sendPacket(int fd,const void *data,std::size_t length){
    ssize_t n;
    do {n=send(fd,data,length,MSG_NOSIGNAL);} while(n<0 && errno==EINTR);
    return n==ssize_t(length);
}
inline bool reply(int fd,Ack ack){
    return sendPacket(fd,&ack,sizeof ack);
}

class PwmClient {
    int fd=-1;
    int ceiling=0;
    bool connected=false,awaiting=false;
    Ack readAck(bool *timeout=nullptr){
        Ack ack{};
        // SIGTERM may interrupt the last in-flight frame during a normal
        // service restart. Finish that packet before asking the scanner to quit.
        ssize_t n;
        const int flags=MSG_TRUNC | (timeout && awaiting?MSG_DONTWAIT:0);
        do {n=recv(fd,&ack,sizeof ack,flags);} while(n<0 && errno==EINTR);
        if(timeout)*timeout=n<0 && (errno==EAGAIN || errno==EWOULDBLOCK);
        return n==ssize_t(sizeof ack)?ack:Ack::closed;
    }
public:
    PwmClient()=default;
    PwmClient(const PwmClient&)=delete;
    ~PwmClient(){finish();}
    int maxTicks() const { return ceiling; }
    bool waiting() const { return awaiting; }
    bool openSocket(){
        const int sock=socket(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0);
        if(sock<0)return false;
        sockaddr_un addr{};
        addr.sun_family=AF_UNIX;
        std::strcpy(addr.sun_path,"/run/clockpitplus-pwm.sock");
        return handshake(sock,&addr);
    }
    // Take ownership of a local socket. Unit tests use an already connected pair.
    bool handshake(int sock,const sockaddr_un *addr=nullptr){
        finish();
        fd=sock;
        timeval timeout{2,0};
        if(setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout) ||
           setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof timeout) ||
           (addr && connect(fd,reinterpret_cast<const sockaddr*>(addr),sizeof *addr))){
            finish();
            return false;
        }
        ceiling=readCeiling(readAck());
        connected=ceiling!=0;
        if(!connected)finish();
        return connected;
    }
    void finish(){
        if(fd<0)return;
        if(connected){shutdown(fd,SHUT_WR);readAck();}
        close(fd);
        fd=-1;connected=false;awaiting=false;
    }
    Result refresh(const Frame &frame,ScanGuard &guard,ScanFault &fault){
        if(guard.locked)return Result::locked;
        Ack ack=Ack::closed;
        bool timeout=false;
        // There can be only one unacknowledged scan. A read timeout tells
        // us nothing about the GPIO result. Poll that same packet while the
        // preview stays live. Never send another frame or reopen the socket
        // until we know the outcome of the outstanding scan.
        if(connected && (awaiting || sendPacket(fd,&frame,sizeof frame)))
            ack=readAck(&timeout);
        if(timeout){
            if(!awaiting)++guard.errors;
            awaiting=true;
            fault={"pwm-ack-timeout"};
            return Result::pending;
        }
        awaiting=false;
        if(ack==Ack::shown)return Result::displayed;
        ++guard.errors;
        if(ack==Ack::dropped){
            fault={"pwm-scan-discarded"};
            return Result::dropped;
        }
        guard.locked=true;
        fault={ack==Ack::locked?"pwm-locked":"pwm-disconnected"};
        if(ack!=Ack::locked)connected=false;
        finish();
        return Result::locked;
    }
};
} // namespace hub75
