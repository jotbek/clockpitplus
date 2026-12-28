#include "game.hpp"
#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <openssl/rand.h>
#include <poll.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

namespace cp::game {
using namespace std::chrono;
namespace {
constexpr char helper[]="build/clockpitplus-game";
bool iwad(const std::string& path){
    std::ifstream in(path,std::ios::binary);
    char id[4];
    return in.read(id,4) && std::string(id,4)=="IWAD";
}
std::string ticket(){
    unsigned char buffer[16];
    if(RAND_bytes(buffer,sizeof buffer)!=1)return {};
    constexpr char digits[]="0123456789abcdef";
    std::string id;
    for(auto byte:buffer){id.push_back(digits[byte>>4]);id.push_back(digits[byte&15]);}
    return id;
}
}

void Player::configure(bool simulate){
    const auto *dir=std::getenv("CLOCKPIT_GAME_DIR"),*home=std::getenv("HOME");
    if(dir)root=dir;
    else if(!simulate && home)root=std::string(home)+"/.local/share/clockpitplus/game";
    if(root.empty() || root.front()!='/' || access(helper,X_OK) ||
       access((root+"/clockpit-prboom.so").c_str(),R_OK))return;
    const auto *state=std::getenv("STATE_DIRECTORY");
    saves=state ? std::string(state)+"/game" : root+"/saves";
    if(iwad(root+"/doom2.wad"))file="doom2.wad";
    else if(iwad(root+"/freedoom2.wad"))file="freedoom2.wad";
}
std::string Player::title()const{
    if(!available())return {};
    return file=="doom2.wad"?"DOOM II":"Freedoom: Phase 2";
}
void Player::reap(){
    if(pid<=0)return;
    const auto result=waitpid(pid,nullptr,WNOHANG);
    if(result==pid || (result<0 && errno==ECHILD))pid=-1;
    else if(!active() && Clock::now()-closing>1500ms)kill(pid,SIGKILL);
}
Player::~Player(){
    stop();reap();
    if(pid>0){
        kill(pid,SIGTERM);
        while(waitpid(pid,nullptr,0)<0 && errno==EINTR){}
    }
}
std::string Player::start(){
    reap();
    if(active() || !available() || pid>0)return {};
    session=ticket();
    if(session.empty())return {};
    int pair[2];
    if(socketpair(AF_UNIX,SOCK_SEQPACKET|SOCK_NONBLOCK|SOCK_CLOEXEC,0,pair))return {};
    const int size=4*sizeof(Packet);
    setsockopt(pair[1],SOL_SOCKET,SO_SNDBUF,&size,sizeof size);

    posix_spawn_file_actions_t actions;
    const auto init=posix_spawn_file_actions_init(&actions);
    char name[]="clockpitplus-game";
    char *args[]={name,root.data(),saves.data(),file.data(),nullptr};
    // Keep HTTP credentials, listening sockets and the panel connection out
    // of the player. Only the local message socket is shared beyond stdio.
    char locale[]="LC_ALL=C";
    char capability[]="CLOCKPIT_DIRECT_PAD=1";
    char *env[]={locale,capability,nullptr};
    const bool ok=!init &&
        !posix_spawn_file_actions_adddup2(&actions,pair[1],socketFd) &&
        !posix_spawn_file_actions_addclosefrom_np(&actions,socketFd+1) &&
        !posix_spawn(&pid,helper,&actions,nullptr,args,env);
    if(!init)posix_spawn_file_actions_destroy(&actions);
    close(pair[1]);
    if(!ok){close(pair[0]);pid=-1;return {};}
    fd=pair[0];serial=count=inputId=rateCount=0;measured=0;pad={};
    direct=false;lag=-1;
    displayed=0;setting=defaultContrast;previous=-2;filter.reset();
    framing=Framing::Square;
    lastFrame=lastRate=lastInput=Clock::now();
    return session;
}
void Player::stop(){
    if(active()){
        close(fd);fd=-1;closing=Clock::now();
        count=serial=0;measured=0;session.clear();pending.reset();
        for(auto& image:history)image.reset();
        ++stream;
    }
    reap();
}
void Player::control(unsigned sequence,Controller command,int contrast,Framing view,int received){
    if(!active() || sequence<=inputId)return;
    inputId=sequence;
    const auto now=Clock::now();
    if(pad.paused && !command.pad.paused)lastFrame=now;
    lastInput=now;
    lag=received<0 || unsigned(received)>serial ? -1 : int(serial-unsigned(received));
    pad.paused=command.pad.paused;
    pad.held=pad.paused?0:command.pad.held;
    pad.pressed=pad.paused?0:std::uint16_t(pad.pressed|command.pad.pressed);
    pad.input=std::uint16_t(sequence);
    setting=contrast;
    framing=view;
    command.pad=pad;
    const auto size=direct?sizeof(command):sizeof(pad);
    if(send(fd,&command,size,MSG_NOSIGNAL|MSG_DONTWAIT)==ssize_t(size))pad.pressed=0;
}
void Player::waitFrame(std::unique_lock<std::mutex>& lock){
    // Let the phone see a new tick without waiting for a matrix scan. The
    // duplicate pins the socket while another request can end the session.
    const auto token=stream;
    pollfd event{fcntl(fd,F_DUPFD_CLOEXEC,0),POLLIN,0};
    lock.unlock();
    const int ready=poll(&event,1,30);
    if(event.fd>=0)close(event.fd);
    lock.lock();
    if(ready>0 && stream==token)tick(Clock::now());
}
void Player::tick(Clock::time_point now){
    reap();
    if(!active())return;
    // The helper releases all buttons at 350 ms and freezes at 800 ms.
    // End the session if its owner goes away, even if the core is stuck.
    if(pid<=0 || now-lastInput>10s || (!paused() && now-lastFrame>6s && now-lastInput<800ms)){
        stop();return;
    }
    for(int i=0;i<4;i++){
        if(!pending)pending=std::make_shared<Packet>();
        auto size=recv(fd,pending.get(),sizeof(Packet),MSG_DONTWAIT|MSG_TRUNC);
        if(size<0 && (errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR))break;
        if(size!=sizeof(Packet) || pending->samples>maxSamples || !pending->seq){
            stop();return;
        }
        direct=pending->viewHeight&motionFlag;
        pending->viewHeight&=~motionFlag;
        if(pending->seq!=serial+1)count=0;
        serial=pending->seq;count=std::min(capacity,count+1);
        history[serial%capacity]=std::move(pending);
        ++rateCount;lastFrame=now;
    }
    if(now-lastRate>=1s){
        measured=rateCount/duration<double>(now-lastRate).count();
        rateCount=0;lastRate=now;
    }
}
const Picture& Player::display(){
    // Retain the source throughout a pause. A slider move can recolor it
    // immediately without advancing the engine, audio or adaptation.
    const auto* frame=latest();
    if(!frame || (displayed==serial && previous==setting && previousView==framing))return output;
    const Region area=resample(*frame,framing,output);
    if(setting>=0)filter.apply(output,setting,displayed!=serial,area.top,area.end());
    counters(output,frame->status,area.end());
    previous=setting;displayed=serial;previousView=framing;
    return output;
}
Batch Player::since(std::uint32_t after)const{
    const bool reset=!after || after>serial || serial-after>count;
    Batch out{serial,reset,{}};
    const auto n=reset?std::min(1u,count):serial-after;
    for(unsigned i=n;i>0;--i)out.frames.push_back(history[(serial+1-i)%capacity]);
    return out;
}

// HTTP wire format, little-endian. A 16-byte header precedes interleaved
// stereo PCM and zero or more independent 8-bit pictures with RGB565 palettes.
// Mode 1 favors motion. Mode 2 preserves the native menu text. In mode 0
// only the physical display shows the game.
std::string Batch::encode(int quality,bool sound,bool latestOnly)const{
    std::string bytes;
    // Mode 3 is an internal stream downshift for a congested phone link.
    const unsigned w=quality==3?96:quality==2?width:width/2;
    const unsigned h=quality==3?60:quality==2?height:height/2;
    const unsigned images=std::min<std::size_t>(quality==0?0:quality==2 || latestOnly?1:4,frames.size());
    unsigned samples=0;
    if(sound)for(auto& f:frames)samples+=f->samples;
    bytes.reserve(16+4*samples+images*(512+w*h));
    auto word=[&](unsigned v){bytes+=char(v&255);bytes+=char((v>>8)&255);};
    word(0x5043);word(reset?1:0);word(cursor);word(cursor>>16);
    word(samples);word(images);word(w);word(h);
    static_assert(__BYTE_ORDER__==__ORDER_LITTLE_ENDIAN__,"This PCM frontend needs a little-endian host");
    if(sound)for(auto& f:frames)
        bytes.append(reinterpret_cast<const char*>(f->pcm.data()),4*f->samples);
    for(auto i=frames.size()-images;i<frames.size();++i){
        auto& f=*frames[i];
        bytes.append(reinterpret_cast<const char*>(f.palette.data()),512);
        if(quality==2)bytes.append(reinterpret_cast<const char*>(f.pixels.data()),width*height);
        else if(quality==3){
            for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++)
                bytes+=char(f.pixels[((2*y+1)*height/(2*h))*width+(2*x+1)*width/(2*w)]);
        }else {
            auto pos=bytes.size();bytes.resize(pos+w*h);
            for(int y=0;y<height;y+=2)for(int x=0;x<width;x+=2)
                bytes[pos++]=char(f.pixels[y*width+x]);
        }
    }
    return bytes;
}
} // namespace cp::game
