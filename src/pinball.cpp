#include "light.hpp"

namespace cp {
namespace {
using namespace fx;

struct Point {
    float x,y;
    Point operator+(Point b)const{return {x+b.x,y+b.y};}
    Point operator-(Point b)const{return {x-b.x,y-b.y};}
    Point operator*(float s)const{return {x*s,y*s};}
    float product(Point b)const{return x*b.x+y*b.y;}
};
constexpr Point bumpers[]={{17,18},{41,18},{29,31}};
constexpr Point pivots[]={{13,51},{45,51}};
struct Segment {Point a,b;};
constexpr Segment rails[]={
    {{3,14},{3,43}},{{3,43},{13,51}},{{3,14},{11,7}},
    {{11,7},{47,7}},{{47,7},{55,14}},{{55,14},{55,43}},{{55,43},{45,51}}
};
constexpr Segment kickers[]={{{9,34},{15,43}},{{49,34},{43,43}}};

Point paddle(int side,float raised){
    float angle=.45f-raised*1.08f;
    return pivots[side]+Point{(side?-14.f:14.f)*std::cos(angle),14*std::sin(angle)};
}

struct Sample {
    Point ball{};
    float flip[2]{};
    unsigned hits=0,score=0;
};
struct Physics {
    Point p{},velocity{};
    int cooldown[2]{},launch=0,kicks=0;
    unsigned score=0,contacts=0;

    // Project the centre onto the closest point of a rail or paddle.
    // The correction removes penetration before applying the normal impulse.
    bool impact(Segment line,float radius,float spring){
        Point span=line.b-line.a;
        float len=span.product(span);
        Point q=line.a+span*(len?unit((p-line.a).product(span)/len):0);
        Point d=p-q;
        float r2=d.product(d);
        if(r2>=radius*radius || r2<.00001f)return false;
        Point normal=d*(1/std::sqrt(r2));
        p=q+normal*radius;
        float speed=velocity.product(normal);
        if(speed>=0)return false;
        velocity=velocity+normal*(spring-1.86f*speed);
        return true;
    }

    Sample step(bool drain){
        Sample s;
        if(launch<70){
            // The spring plunger shoots the ball up the right-hand lane,
            // then a one-way gate lets it enter under the top bank.
            float a=launch/70.f;
            p={60-16*smooth((a-.72f)/.28f),55-45*std::sin(a*tau*.25f)};
            velocity={-52-12*std::sin(15.f*kicks),10};
            ++launch;
        }else{
            velocity.y+=.86f;
            p=p+velocity*.01f;
            for(auto rail:rails)impact(rail,1.8f,0);
            for(int i=0;i<3;i++){
                auto b=bumpers[i];
                if(impact({b,b},5.65f,32)){
                    s.hits|=1u<<i;
                    score+=100;
                    velocity.x+=6*std::sin(1.7f*++contacts);
                }
            }
            for(int i=0;i<2;i++){
                if(impact(kickers[i],2.65f,22)){
                    s.hits|=8u<<i;
                    score+=25;
                }
                if(cooldown[i]>0)--cooldown[i];
                if(!drain && !cooldown[i] && p.y>45 && p.y<55 && velocity.y>0 &&
                   (i==0?p.x<29:p.x>=29))cooldown[i]=38;
                float age=38-cooldown[i];
                s.flip[i]=smooth(age/9)*smooth((33-age)/16);
                if(impact({pivots[i],paddle(i,s.flip[i])},3.05f,0) && age<=13){
                    // The tip travels faster and launches a steeper shot.
                    float swing=std::abs(p.x-pivots[i].x)/14;
                    velocity.y=-66-23*swing;
                    velocity.x=(i?-1:1)*(18+25*std::sin(++kicks*2.35f));
                    s.hits|=32u<<i;
                    score+=10;
                }
            }
            float v=velocity.product(velocity);
            if(v>9801)velocity=velocity*(99/std::sqrt(v));
            if(p.y>66)launch=0;
        }
        s.ball=p;
        s.score=score;
        return s;
    }
};

// A small immutable replay keeps the 10 ms physics clock independent of
// the render rate. A pause, a thumbnail and an effect all sample the same run.
struct Replay {
    std::array<Sample,3600> frames{};
    int count=0;
    Replay(){
        Physics table;
        do {
            frames[count]=table.step(count>2600);
            ++count;
        }while(count<int(frames.size()) && (count<2600 || table.launch));
    }
    const Sample& at(int k)const{return frames[(k%count+count)%count];}
};

void scoreBoard(Frame& f,unsigned points,Color color){
    static constexpr int rows[10][5]={{7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},
        {5,5,7,1,1},{7,4,7,1,7},{7,4,7,5,7},{7,1,1,1,1},{7,5,7,5,7},{7,5,7,1,7}};
    for(int digit=0;digit<4;digit++,points/=10)
        for(int y=0;y<5;y++)for(int x=0;x<3;x++)
            if(rows[points%10][y]&(4>>x))f.set(34-digit*4+x,y+1,color);
}

void playfield(Frame& f,float t,float jackpot,const float* hits){
    const Color cyan(12,214,254),pink(255,17,115),violet(130,24,239);
    f.clear({4,2,18});
    glow(f,28,30,26,{54,10,106},.8f);
    for(int k=0;k<54;k++)
        dot(f,5+random(k+50)*48,9+random(k+101)*38,{70,125,236},.6f+.42f*std::sin(3*t+k));

    for(auto line:rails){
        stroke(f,line.a.x,line.a.y,line.b.x,line.b.y,violet,1.36f);
        stroke(f,line.a.x,line.a.y+1,line.b.x,line.b.y+1,cyan,.67f);
    }
    for(int i=0;i<2;i++){
        int x=i?54:4;
        for(int k=0;k<8;k++){
            float v=phase((k+t*6)/8);
            f.rect(x,16+k*3,1,2,mix(pink,cyan,v));
            f.rect(x+(i?-1:1),16+k*3,1,2,scale(cyan,.27f+.71f*jackpot));
        }
        auto l=kickers[i];
        stroke(f,l.a.x,l.a.y,l.b.x,l.b.y,pink,1.7f);
        stroke(f,l.a.x,l.a.y+1,l.a.x,l.b.y-2,violet);
        stroke(f,l.a.x,l.b.y-2,l.b.x,l.b.y,pink);
        glow(f,l.a.x,l.a.y+6,10,pink,hits[3+i]);
        for(int j=0;j<3;j++){
            int u=(i?36:20),v=37+j*3;
            Color c=scale({246,102,17},.54f+.44f*std::cos(j*1.5f+t*6));
            f.line(u-1,v+1,u,v,c);f.set(u+1,v+1,c);
        }
    }
    // Outer orbit and plunger.
    f.line(48,4,54,4,violet);
    f.line(54,4,62,12,cyan);
    f.line(62,12,62,59,violet);
    f.line(56,15,56,59,cyan);
    f.rect(56,59,7,2,pink);
    for(int i=0;i<4;i++)f.rect(58,54-2*i,3,1,mix({251,61,24},{255,245,80},phase(t+i*.25f)));
    for(int j=0;j<3;j++){
        Point b=bumpers[j];
        float a=t*3+j*tau/3;
        float hit=hits[j];
        Color lamp=hsv(32+j*147+jackpot*(t*89+122),.91f,1);
        glow(f,b.x,b.y,10,lamp,.34f+.64f*hit);
        f.disc(int(b.x),int(b.y),5,{9,1,37});
        ring(f,b.x,b.y,4.6f,4.6f,lamp,1.52f);
        ring(f,b.x,b.y,3,3,scale(lamp,.62f));
        f.disc(int(b.x),int(b.y),2,mix(lamp,{255,246,201},hit));
        f.set(int(b.x)-1,int(b.y)-1,{255,236,230});
        for(int k:{-1,1})
            dot(f,b.x+4.5f*k*std::cos(a),b.y+4.5f*k*std::sin(a),{255,242,179},1.53f);
        if(hit>0){
            float r=5+7*(1-hit);
            ring(f,b.x,b.y,r,r,lamp,hit*1.4f);
            for(int k=0;k<7;k++){
                float angle=k*tau/7+j;
                dot(f,b.x+1.3f*r*std::cos(angle),b.y+1.3f*r*std::sin(angle),lamp,hit*1.3f);
            }
        }
    }
    for(int k=0;k<3;k++){
        int x=24+k*5;
        auto light=scale({255,199,28},.55f+.45f*std::cos(k*2+t*7));
        f.rect(x-1,13,3,1,light);f.rect(x,12,1,3,light);
    }
    for(int k=0;k<12;k++){
        float p=phase(t*1.77f-k/12.f);
        f.rect(6+4*k,61,3,1,mix(violet,{251,57,51},p));
    }
}

void flipper(Frame& f,int side,float raised,float hit){
    auto p=pivots[side],q=paddle(side,raised);
    const Color c=mix({255,26,91},{255,208,42},hit);
    glow(f,p.x,p.y,8,c,.5f+hit);
    f.disc(int(p.x),int(p.y),3,c);
    for(int i=-1;i<=1;i++)stroke(f,p.x,p.y+i,q.x,q.y+i,c,1.3f);
    stroke(f,p.x,p.y-1,q.x,q.y-1,{254,211,148});
    f.disc(int(p.x),int(p.y),1,{60,8,105});
    f.set(int(p.x),int(p.y),{206,251,255});
}
} // namespace

void pinball(Frame& f,const Input& in){
    static const Replay replay;
    float t=(in.ms%3600000)*.001f,action=in.boost_ms*.001f;
    const float jackpot=envelope(action);
    // Bonus balls replay earlier paths from this table, each with its own
    // colour and trail. The main ball never teleports when the bonus expires.
    const int tick=int((in.ms/10)%replay.count);
    const int balls=jackpot>0?4:1;
    const Color trails[]={{12,209,255},{255,24,94},{62,254,92},{255,147,23}};
    float hits[7]{},raised[2]{};
    unsigned score=replay.at(tick).score;
    for(int b=0;b<balls;b++){
        float light=b?jackpot:1;
        int k=tick-b*299;
        for(int j=0;j<2;j++)raised[j]=std::max(raised[j],replay.at(k).flip[j]*light);
        for(int i=0;i<32;i++){
            const auto& sample=replay.at(k-i);
            if(!sample.hits)continue;
            for(int j=0;j<7;j++)if(sample.hits&(1u<<j))
                hits[j]=std::max(hits[j],light*(1-i/32.f));
        }
    }
    playfield(f,t,jackpot,hits);
    for(int side=0;side<2;side++)flipper(f,side,raised[side],hits[5+side]);
    scoreBoard(f,score,mix({255,215,59},{249,97,212},jackpot));
    for(int b=balls-1;b>=0;b--){
        int k=tick-299*b;
        float light=b?jackpot:1;
        auto p=replay.at(k).ball;
        Color c=trails[b];
        for(int i=15;i>=1;i--){
            auto q=replay.at(k-i).ball;
            if(std::abs(q.x-p.x)>20)continue;
            dot(f,q.x,q.y,c,light*(1-i/16.f)*1.48f);
        }
        glow(f,p.x,p.y,6,c,light*.94f);
        glow(f,p.x,p.y,2.7f,{255,255,255},light*1.8f);
    }
    neon(f);
}
} // namespace cp
