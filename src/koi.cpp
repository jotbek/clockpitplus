#include "light.hpp"

namespace cp {
namespace {
using namespace fx;
using tank::Event;

using Point=tank::Bait;
using tank::Pose;

Point toward(Point a,Point b,float k){
    return {a.x+(b.x-a.x)*k,a.y+(b.y-a.y)*k};
}
float window(float a,float begin,float end,float fade){
    return smooth((a-begin)/fade)*smooth((end-a)/fade);
}

struct Visit {
    Event kind=Event::Feed;
    float age=-1,light=0,rate=1,start=0;
    float strength(Event e) const {return kind==e?light:0;}
};

struct Pond {
    float time,wind;
    Visit wild,call;
    tank::Meal meal;

    explicit Pond(const Input& in):meal(in.meal){
        // Frequencies are integer multiples of .01 rad/s. Reduce phase
        // before conversion to float to retain detail on long runs.
        constexpr double period=628.3185307179586;
        time=float(std::fmod(in.ms*.001,period));
        wind=(in.ms%46000)*.001f-17.75f;
        if(in.boost_ms>=0 && in.boost_ms<5000){
            const auto e=in.encounter==Event::Shark?Event::Feed:in.encounter;
            float age=in.boost_ms*.001f;
            call={e,age,envelope(age),1,float(std::fmod((in.ms-in.boost_ms)*.001,period))};
            time=call.start+age;
        }
        // A timed feed or tap can cross a natural visit. Keep the two
        // clocks independent so a visitor can carry on after the meal.
        if(in.ms<1450)return;
        constexpr Event order[]={Event::Dragonfly,Event::Frog,Event::Fry,Event::Moonlight,
                                 Event::Frog,Event::Dragonfly,Event::Moonlight,Event::Fry};
        const auto i=(in.ms-1450)/11500;
        const float rate=5.f/(7.25f+.45f*(i%4));
        const float age=(in.ms-1450)%11500*.001f*rate;
        if(age<5)wild={order[i%std::size(order)],age,envelope(age)*(1-call.light),rate};
    }

    float light(Event e) const {return wild.strength(e)+call.strength(e);}
};

// The two dives converge on different fish. Both the bug and the fish
// sample this curve, including the instant the snout breaks the surface.
constexpr float strike(int i){return i?3.32f:1.55f;}
Pose cruise(int i,float t,Visit wild,Visit call){
    float a=t*.65f+i*tau*.5f+.14f*std::sin(.81f*t+i);
    float r=16.2f+1.5f*std::cos(t*1.72f+i),turn=0;
    for(const auto& v:{wild,call}){
        if(!v.light)continue;
        float snap=v.strength(Event::Dragonfly)*window(v.age,strike(i)-.72f,strike(i)+.69f,.56f);
        float dodge=v.strength(Event::Frog)*window(v.age,.67f,3.98f,.7f);
        float brood=v.strength(Event::Fry);
        float night=v.strength(Event::Moonlight);
        r+=-8.6f*snap+4.4f*dodge+3.1f*brood+2.3f*night;
        a+=.26f*snap+.32f*dodge-.23f*brood-.26f*night;
        turn+=1.07f*snap-.18f*dodge;
    }
    return {{31.5f+r*std::cos(a),31.5f+r*std::sin(a)},a,turn,
            .62f*(wild.strength(Event::Fry)+call.strength(Event::Fry))};
}

Point bite(int i,float t,const Visit& v){
    float a=strike(i);
    return cruise(i,t+(a-v.age)/v.rate,{Event::Dragonfly,a,1},{}).p;
}

Pose swim(int i,const Pond& pond){
    const float t=pond.time,age=pond.call.age;
    auto patrol=cruise(i,t,pond.wild,pond.call);
    if(age<0)return patrol;
    const bool feed=pond.call.kind==Event::Feed;
    const bool entering=age<2.5f;
    const bool redirect=pond.meal.interrupted && entering;
    const float base=.65f*(pond.call.start+(entering?0:5))+i*tau*.5f;
    Pose from=redirect?pond.meal.from[i]:patrol;
    Pose goal=patrol;
    float reference=base;
    float k=smooth(age/.56f);
    if(feed){
        const auto bait=pond.meal.to;
        const bool aimed=bait.x!=31.5f||bait.y!=31.5f;
        k=smooth(age/1.26f)*smooth((5-age)/1.44f);
        if(aimed){
            // Approach a tap from inside the pond on two separate courses.
            const float axis=std::atan2(31.5f-bait.y,31.5f-bait.x);
            const float half=.85f-.28f*std::abs(std::sin(2*axis));
            reference=axis+(i?-half:half);
            goal.angle=reference+.08f*std::sin(4*t+i);
        }
        const float r=(aimed?4.65f:3.25f)+1.16f*std::cos(11*t+i);
        goal.p={std::clamp(bait.x,7.f,56.f)+r*std::cos(goal.angle),
                std::clamp(bait.y,7.f,56.f)+r*std::sin(goal.angle)};
        goal.turn=aimed?1.8f:1.52f;
        goal.kick=1.65f;
    }else if(!redirect||k>=1)return patrol;
    if(k>=1)return goal;
    // Unwrap about the middle of the spine, once per approach. Using
    // the moving nose as an angular reference can flip a tail by 180°.
    float start=redirect?from.angle+1.3f*from.turn:base;
    float finish=reference+(feed?1.3f*goal.turn:0);
    goal.angle+=std::round((start-finish)/tau)*tau;
    float steer=k*(2-k);
    return {toward(from.p,goal.p,k),from.angle+(goal.angle-from.angle)*steer,
            from.turn+(goal.turn-from.turn)*steer,from.kick+(goal.kick-from.kick)*k};
}

struct Joint {
    Point p;
    float dx,dy;
    Point offset(float length,float width) const {
        return {p.x+dx*length-dy*width,p.y+dy*length+dx*width};
    }
};

void pad(Frame& f,float cx,float cy,float radius,float heading){
    float co=std::cos(heading),si=std::sin(heading);
    for(int x=std::max(0,int(cx-radius));x<=std::min(63,int(cx+radius));++x){
        for(int y=std::max(0,int(cy-radius));y<=std::min(63,int(cy+radius));++y){
            const float dx=x-cx,dy=y-cy,dist=std::sqrt(dx*dx+dy*dy);
            const float u=dx*co+dy*si,v=dy*co-dx*si;
            if(dist>radius||u*.32f>std::abs(v))continue;
            const float vein=std::abs(std::sin(4*std::atan2(v,u)));
            Color c=mix({0,92,55},{60,211,89},.42f+.04f*(u-v));
            if(vein<.24f)c=mix(c,{116,235,91},.42f);
            if(dist>radius-.8f)c=dy<0?Color(174,240,96):Color(13,100,66);
            f.set(x,y,c);
        }
    }
}

void lotus(Frame& f,float x,float y,float a){
    for(int i=0;i<8;i++){
        const float u=a+i*tau/8;
        float dx=std::cos(u),dy=std::sin(u);
        stroke(f,x+dx,y+dy,x+4.4f*dx,y+4.4f*dy,{252,53,138},1.53f);
        dot(f,x+3.86f*dx,y+3.86f*dy,{255,191,174},1.33f);
    }
    glow(f,x,y,2.4f,{255,163,13},1.7f);
}

// The animated spine is integrated from the snout backwards. Each fin
// inherits its joint's position and tangent, even on a feeding turn.
struct Carp {
    Joint body[26];
    int kind;
    float beat;
    static constexpr float width[]={
        1,2.65f,3.54f,4.14f,4.58f,4.87f,5.08f,5.2f,5.2f,5.16f,
        5.08f,4.91f,4.69f,4.47f,4.17f,3.84f,3.54f,3.19f,2.84f,2.51f,
        2.19f,1.98f,1.75f,1.58f,1.44f,1.2f
    };

    Carp(int i,const Pond& pond):kind(i),beat(pond.time*6.4f+i*2.35f){
        const auto head=swim(i,pond);
        beat+=head.kick;
        Point p=head.p;
        Point shift{0,0};
        for(int j=0;j<=25;j++){
            const float q=j/25.f;
            const float wave=(.068f+.54f*q*q)*std::sin(beat-q*5);
            float dir=head.angle-tau*.25f-1.42f*q+wave;
            dir+=head.turn*(1+.59f*q);
            body[j]={p,std::cos(dir),std::sin(dir)};
            // Leave room for a banked turn. Translate the whole skeleton
            // as a unit so the ribs keep their length and spacing.
            const float edge=width[j]+.61f;
            shift.x=std::clamp(shift.x,edge-p.x,63-edge-p.x);
            shift.y=std::clamp(shift.y,edge-p.y,63-edge-p.y);
            p=body[j].offset(1,0);
        }
        for(auto& joint:body){
            joint.p.x+=shift.x;joint.p.y+=shift.y;
        }
    }

    void fins(Frame& f,int side) const {
        const Color silk=kind?Color(255,154,26):Color(249,194,163);
        const float sweep=.34f*std::sin(beat-.4f);
        for(int i=0;i<=11;i++){
            const float p=i/11.f;
            const auto root=body[8].offset(-.3f,3.f*side);
            float w=8.5f+2*sweep-3*p+2*std::sin(tau*.5f*p);
            const auto tip=body[8].offset(1+7*p+3*sweep,w*side);
            stroke(f,root.x,root.y,tip.x,tip.y,silk,i%3?.29f:.56f);
            dot(f,tip.x,tip.y,silk,.68f);
        }
        // Split caudal fin. A delayed lateral wave moves both lobes together.
        const auto& tail=body[24];
        const float swing=2.6f*std::sin(beat-5.64f);
        for(int i=0;i<=14;i++){
            const float p=i/14.f;
            auto tip=tail.offset(5.1f+5.25f*p,side*5.6f*p+swing*(.35f+.65f*p));
            auto root=tail.offset(0,side*.73f);
            auto knee=tail.offset(3.2f,side*(.4f+1.8f*p));
            stroke(f,root.x,root.y,knee.x,knee.y,silk,.27f);
            stroke(f,knee.x,knee.y,tip.x,tip.y,silk,i%4?.21f:.49f);
            dot(f,tip.x,tip.y,{255,228,175},.61f);
        }
    }

    Color scales(int j,float w,float r2) const {
        // Pigment patches and scale glints travel with the fish.
        float band=std::sin(j*.8f+w*.45f)+.67f*std::cos(w*1.23f-j*.41f);
        Color base;
        if(!kind){
            base=Color(255,244,227);
            if((j>2&&j<7&&std::abs(w)<3.05f)||(j>=8&&band>.12f)||j==19)base={255,66,8};
            if(j>11&&band<-1.02f)base={26,27,51};
        }else{
            base=Color(255,151,15);
            if(j<3||(j>5&&band>.67f))base={255,233,146};
            if(j>6&&band<-.61f)base={31,32,55};
        }
        float light=1-.46f*r2;
        if(j>=7&&(j+int(w+6)*3)%4==0)light+=.14f;
        Color shade=scale(base,light);
        if(std::abs(w+.85f)<.6f&&j>4&&j<20)shade=mix(shade,{255,242,196},.46f);
        return shade;
    }

    void draw(Frame& f) const {
        for(int side:{-1,1})fins(f,side);
        // Keep the closest spine sample at each pixel. This avoids holes
        // between successive ribs and gives the inside of a bend one seam.
        struct Sample {float d2=64;int joint=0;};
        Sample hits[64][64];
        for(int j=0;j<=25;j++){
            const auto& p=body[j].p;
            float radius=width[j]+.9f;
            for(int x=std::max(0,int(p.x-radius));x<=std::min(63,int(p.x+radius));++x){
                for(int y=std::max(0,int(p.y-radius));y<=std::min(63,int(p.y+radius));++y){
                    float dx=x-p.x,dy=y-p.y,d2=dx*dx+dy*dy;
                    if(hits[x][y].d2>d2)hits[x][y]={d2,j};
                }
            }
        }
        for(int x=0;x<64;x++)for(int y=0;y<64;y++){
            auto [d2,j]=hits[x][y];
            if(d2>=64)continue;
            const auto& bone=body[j];
            float w=(y-bone.p.y)*bone.dx-(x-bone.p.x)*bone.dy;
            const float edge=width[j]+.42f-std::sqrt(d2);
            if(edge<=0)continue;
            auto c=scales(j,w,d2/(width[j]*width[j]));
            f.set(x,y,mix(f.get(x,y),c,edge));
        }
        for(int side:{-1,1}){
            auto e=body[4].offset(-.3f,3.54f*side);
            f.disc(int(e.x+.5f),int(e.y+.5f),1,{15,20,34});
            dot(f,e.x-.42f,e.y-.42f,{255,246,217},1.26f);
            auto root=body[1].offset(0,side*1.65f);
            auto tip=body[0].offset(-1.08f,side*3.1f);
            stroke(f,root.x,root.y,tip.x,tip.y,{250,169,96},.69f);
        }
    }
};

void ripples(Frame& f,float t){
    for(int i=0;i<5;i++){
        float p=phase(t*.42f+.2f*i);
        float x=6+52*random(i+109),y=4+55*random(i+69);
        ring(f,x,y,1+p*17,1+p*15,{30,164,217},.85f*(1-p));
        if(p<.19f)glint(f,x,y,{104,226,255},1-p*5);
    }
}

void splash(Frame& f,Point p,float age,float light){
    if(age<0||age>=1||!light)return;
    const float power=(1-age)*light;
    ring(f,p.x,p.y,1+age*17,1+age*14,{43,172,255},1.26f*power);
    if(age>.16f)ring(f,p.x,p.y,(age-.15f)*13,(age-.15f)*11,{56,232,218},power*.75f);
    if(age>.57f)return;
    for(int i=0;i<9;i++){
        const float u=age/.57f,a=i*2.4f,r=1+u*(5+random(i+12)*7);
        float x=p.x+r*std::cos(a),y=p.y+r*std::sin(a)-16*u*(1-u);
        dot(f,x,y,{114,238,255},power*2.3f*smooth((1-u)*3));
    }
}

// Blended disks keep small moving residents opaque over a bright koi.
void spot(Frame& f,Point p,float r,Color color,float light){
    for(int x=std::max(0,int(p.x-r-1));x<=std::min(63,int(p.x+r+1));x++)
        for(int y=std::max(0,int(p.y-r-1));y<=std::min(63,int(p.y+r+1));y++){
            float dx=x-p.x,dy=y-p.y;
            float w=unit(r+.52f-std::sqrt(dx*dx+dy*dy))*light;
            if(w>0)f.set(x,y,mix(f.get(x,y),color,w));
        }
}

void dragonfly(Frame& f,const Visit& v,float t){
    float a=v.age,k=v.light;
    Point red=bite(0,t,v),gold=bite(1,t,v);
    auto path=[&](float age){
        float rise=smooth((age-1.55f)/.46f)*smooth((3.32f-age)/.84f);
        Point p=toward({55,3},red,smooth(age/1.53f));
        p=toward(p,gold,smooth((age-1.55f)/1.77f));
        p=toward(p,{8,58},smooth((age-3.32f)/1.56f));
        p.x+=5*std::sin(7*age)*window(age,0,1.43f,.52f)+12*rise;
        p.y-=18*rise+7*std::sin(6*age)*window(age,3.38f,4.95f,.6f);
        return p;
    };
    splash(f,red,a-strike(0),k);
    splash(f,gold,a-strike(1),k);
    for(int i=1;i<=7;i++){
        Point p=path(a-.037f*i);
        dot(f,p.x,p.y,{39,204,238},k*(8-i)*.19f);
    }
    const Point p=path(a);
    float angle=2.2f+.62f*std::sin(a*4)-2.9f*window(a,1.55f,3.37f,.54f);
    Joint fly{p,std::cos(angle),std::sin(angle)};
    float wing=4.8f+1.6f*std::sin(45*t);
    glow(f,p.x,p.y,6,{5,144,234},k*.33f);
    for(int side:{-1,1}){
        for(int pair:{-1,1}){
            const auto v1=fly.offset(pair*.7f,side*.6f);
            const auto v2=fly.offset(pair*2.83f+.5f,side*(wing+pair*.43f));
            const auto v3=fly.offset(pair*1.1f+.5f,side*wing*.78f);
            stroke(f,v1.x,v1.y,v2.x,v2.y,{113,182,255},k*1.6f);
            stroke(f,v1.x,v1.y,v3.x,v3.y,{51,116,253},k*1.24f);
            stroke(f,v2.x,v2.y,v3.x,v3.y,{169,238,255},k);
        }
    }
    for(int i=-5;i<=2;++i){
        auto q=fly.offset(i,0);
        spot(f,q,i<0?.94f:1.34f,{8,22,67},k);
        dot(f,q.x,q.y,i%2?Color(9,204,245):Color(128,255,194),k*1.5f);
    }
    for(int side:{-1,1}){
        auto eye=fly.offset(2.4f,1.08f*side);
        dot(f,eye.x,eye.y,{255,182,70},k*2.3f);
    }
}

void frog(Frame& f,const Visit& v,float t){
    const float a=v.age,k=v.light;
    const Point bank{10,14},middle{31,31},leaf{53,49};
    float u=unit((a-.55f)/.84f),w=unit((a-3.31f)/.89f);
    const float lift=4*(u*(1-u)+w*(1-w));
    Point shadow=toward(toward(bank,middle,u),leaf,w);
    if(lift>.01f)spot(f,shadow,4.2f,{1,21,29},k*.67f*lift);
    Point p{shadow.x+lift*3,shadow.y-lift*11+std::sin(5*t)*.46f};
    splash(f,bank,a-.55f,k);
    splash(f,middle,a-1.39f,k);
    splash(f,middle,a-3.31f,k);
    splash(f,leaf,a-4.2f,k);
    // A gnat hovers over the pool. The tongue comes back with it.
    float watch=window(a,1.55f,3.29f,.42f);
    float angle=.7f-1.41f*watch;
    Joint face{p,std::cos(angle),std::sin(angle)};
    float tongue=window(a,2.1f,2.76f,.25f);
    Point mouth=face.offset(3.2f,0);
    Point fly{43+3*std::sin(4*a),20+2*std::cos(6*a)};
    if(tongue>0){
        auto tip=toward(mouth,fly,tongue);
        stroke(f,mouth.x,mouth.y,tip.x,tip.y,{255,74,128},k*1.58f);
        dot(f,tip.x,tip.y,{255,187,190},k*2.2f);
    }
    if(a<2.35f)glint(f,fly.x,fly.y,{255,198,62},k*smooth(a*1.3f));
    float size=1+.22f*lift;
    for(int side:{-1,1}){
        auto hip=face.offset(-1,side*1.6f),knee=face.offset(-1.6f-lift*2,side*4.4f);
        auto foot=face.offset(-4.4f-lift*4.4f,side*(3.25f+lift*.75f));
        auto hand=face.offset(.6f+lift*2.43f,side*4.8f);
        spot(f,knee,1.69f,{24,147,55},k);
        stroke(f,knee.x,knee.y,foot.x,foot.y,{64,201,40},k*1.44f);
        stroke(f,hip.x,hip.y,hand.x,hand.y,{85,212,51},k);
        spot(f,hand,1.04f,{255,172,34},k);
        spot(f,foot,1.22f,{255,166,45},k);
    }
    spot(f,face.offset(-1,0),3.7f*size,{7,76,45},k);
    spot(f,face.offset(-1,0),2.72f*size,{56,211,38},k);
    spot(f,face.offset(1.13f,0),3.35f*size,{143,247,40},k);
    const float blink=window(a,1.44f,1.67f,.06f)+window(a,2.79f,3.03f,.06f);
    for(int side:{-1,1}){
        auto eye=face.offset(2.64f*size,side*2.24f*size);
        spot(f,eye,1.94f*size,{17,65,21},k);
        spot(f,eye,1.46f*size,{252,254,157},k*(1-blink));
        spot(f,face.offset(2.96f*size,side*2.22f*size),.86f*size,{4,15,28},k);
        spot(f,face.offset(-1.8f,1.3f*side),.6f,{16,104,72},k);
    }
}

void school(Frame& f,const Visit& v,float t,const Carp& parent){
    Point snout=parent.body[0].p;
    const float course=std::atan2(snout.y-31.5f,snout.x-31.5f);
    const int bank=parent.kind;
    for(int i=2;i>=0;i--){
        const float u=v.age-.24f*i;
        const float k=window(u,0,4.52f,.42f)*v.light;
        if(!k)continue;
        float swim=window(u,0,4.52f,1.14f);
        float a=course+.16f-i*.98f+.15f*std::sin(t*3+i);
        const float wag=std::sin(12*t+i*1.8f+bank);
        float r=9+.83f*wag+1.21f*std::sin(3*t+i+bank);
        Point follow{31.5f+r*std::cos(a),31.5f+r*std::sin(a)};
        Point bank1=bank?Point{60,50}:Point{3,12};
        Point bank2=bank?Point{3,12}:Point{60,50};
        Point p=toward(u<2?bank1:bank2,follow,swim);
        p.y+=std::sin(swim*tau)*5;
        float angle=a+tau*.25f+.18f*wag;
        const auto target=u<2?Point{follow.x-bank1.x,follow.y-bank1.y}:
                               Point{bank2.x-follow.x,bank2.y-follow.y};
        float heading=std::atan2(target.y,target.x);
        angle+=std::remainder(heading-angle,tau)*(1-swim);
        Joint fry{p,std::cos(angle),std::sin(angle)};
        const auto tail=fry.offset(-2.28f,wag*.68f);
        Color c=bank?Color(255,157,24):Color(255,71,35);
        spot(f,p,2.1f,{1,21,32},k*.8f);
        for(int s:{-1,1}){
            const auto tip=fry.offset(-3.87f,1.06f*s+wag);
            stroke(f,tail.x,tail.y,tip.x,tip.y,c,k*1.28f);
        }
        spot(f,tail,1.16f,c,k);
        spot(f,p,1.7f,{255,246,194},k);
        spot(f,fry.offset(-.68f,0),1.01f,c,k);
        spot(f,fry.offset(1,.55f),.57f,{34,27,42},k);
    }
}

void moon(Frame& f,const Visit& v,float t){
    // Break the reflected crescent into horizontal strips of moving water.
    float a=v.age,k=v.light;
    float cy=35-3.1f*smooth(a/2.5f);
    glow(f,31.5f,cy,12,{29,66,182},k*.78f);
    for(int y=-8;y<15;y++){
        float w=std::sin(4*t+2*y)*(.41f+.11f*std::abs(y));
        for(int x=-8;x<=8;x++){
            if(y>7){
                if(y%2 && std::abs(x)<(15-y)*.78f)dot(f,32+x+w*1.7f,cy+y,{133,211,255},k*.76f);
                continue;
            }
            if(x*x+y*y>36||(x-3)*(x-3)+(y+3)*(y+3)<33)continue;
            dot(f,31.5f+x+w,cy+y,{255,219,140},k);
        }
    }
}

void fireflies(Frame& f,const Visit& v,float t){
    float a=v.age,form=window(a,1.02f,4.75f,1.16f);
    Point last{};
    for(int i=0;i<=24;i++){
        float u=tau*i/24.f,s=std::sin(u);
        float r=24+5*std::sin(t*1.66f+i*8);
        Point p{31.5f+r*std::cos(u+.3f*t),31.5f+r*std::sin(u+.3f*t)};
        Point heart{31.5f+11.8f*s*s*s,30.5f-9.62f*std::cos(u)+3.7f*std::cos(2*u)+
                    1.6f*std::cos(3*u)+.7f*std::cos(4*u)};
        if(i>0 && form>.86f)
            stroke(f,last.x,last.y,heart.x,heart.y,{255,42,89},v.light*smooth((form-.86f)/.14f)*.81f);
        if(i==24)break;
        last=heart;
        p=toward(p,heart,form);
        float k=v.light*(.76f+.24f*std::sin(i+5*t));
        Color c=mix({241,255,86},{255,57,101},form);
        glow(f,p.x,p.y,2.43f,c,k*.6f);
        dot(f,p.x,p.y,mix({255,233,94},{255,38,95},form),k*2.7f);
        if(i%6==0 && form<.7f)glint(f,p.x,p.y,c,k*.78f);
    }
}

// Occasionally the wind carries a few loose petals across the current.
// A passing head pushes them to either side of its wake.
void blossom(Frame& f,const Pond& pond,const Carp& red,const Carp& gold){
    float t=pond.time,a=pond.wind;
    if(a<0||a>9.75f)return;
    for(int i=0;i<12;i++){
        const float u=(a-.34f*i)/5.96f;
        const float k=window(u,0,1,.14f)*(1-pond.call.light);
        if(!k)continue;
        float x=72-83*u+5*std::sin(t*1.75f+i),y=4+44*random(i+82)+13*u+4*std::cos(t*2+i);
        for(const auto* fish:{&red,&gold}){
            auto p=fish->body[2].p;
            float dx=x-p.x,dy=y-p.y;
            float push=1.6f*smooth(1-(dx*dx+dy*dy)/129);
            x+=push*dx;y+=push*dy;
        }
        float tilt=i+3.1f*t;
        dot(f,x,y,{255,109,137},k*2.44f);
        dot(f,x+std::cos(tilt),y+std::sin(tilt),{255,185,208},k*1.48f);
    }
}

void pellets(Frame& f,const Pond& pond){
    float age=pond.call.age,fade=pond.call.light;
    const auto drop=pond.meal.to;
    const auto x0=std::clamp(drop.x,7.f,56.f),y0=std::clamp(drop.y,7.f,56.f);
    for(int i=0;i<24;i++){
        float p=(age-i*.145f)/1.24f;
        if(p<0||p>1)continue;
        float a=i*2.39f,dist=(5+14*random(i+7))*(1-p);
        float x=x0+dist*std::cos(a),y=y0+dist*std::sin(a);
        float k=fade*smooth((1-p)*3);
        if(i%3==0)ring(f,x,y,p*12,p*11,{108,235,255},k*(1-p));
        dot(f,x,y,{255,157,24},2.9f*k);dot(f,x,y-1,{255,235,88},k);
    }
    splash(f,{drop.x,drop.y},age,1);
    if(age<1)glint(f,drop.x,drop.y,{255,185,15},1-age);
}
} // namespace

void tank::Meal::redirect(Bait next,std::int64_t ms,Event previous,int age){
    // Snapshot the pose, including the tail wave, before changing course.
    if(age>=0 && age<5000){
        Input before;
        before.ms=ms;before.boost_ms=age;before.encounter=previous;before.meal=*this;
        const Pond pond(before);
        from={swim(0,pond),swim(1,pond)};
        interrupted=true;
    }else interrupted=false;
    to=next;
}

void koi(Frame& f,const Input& input){
    const Pond pond(input);
    const float t=pond.time;
    f.clear();
    // Two reflected ribbons on a black pond. Fixed dark areas stay off
    // between highlights, even on the two-bit panel.
    for(int y=0;y<64;y++){
        float u=4*std::sin(t+y*.41f)+2*std::sin(1.7f*t-.33f*y);
        for(int offset:{6,50}){
            int x=int(offset+u+4*std::cos(.11f*y-t));
            int span=1+int(7*fx::random(y+offset));
            f.rect(x,y,span,1,{0,39,76});
            if(y%5==1)f.rect(x+1,y,span/2+1,1,{0,101,154});
        }
    }
    ripples(f,t);
    for(auto& v:{pond.wild,pond.call})if(v.strength(Event::Moonlight)>0)moon(f,v,t);
    const Carp red(0,pond),gold(1,pond);
    red.draw(f);
    gold.draw(f);
    blossom(f,pond,red,gold);
    const float drift=.7f*std::sin(t*1.42f);
    pad(f,1,16+drift,5.6f,1.3f);
    pad(f,8+drift,6,8.5f,.64f);
    lotus(f,11+drift,8,t*.18f);
    pad(f,58-drift,58,8,3.5f);
    pad(f,48,62-drift,5.8f,3);
    lotus(f,58-drift,53,-t*.16f);
    if(float night=pond.light(Event::Moonlight);night>0)fx::dim(f,1-.29f*night);
    if(pond.call.kind==Event::Feed && pond.call.age>=0)pellets(f,pond);
    for(auto& v:{pond.wild,pond.call}){
        if(v.light<=0)continue;
        switch(v.kind){
        case Event::Dragonfly:dragonfly(f,v,t);break;
        case Event::Frog:frog(f,v,t);break;
        case Event::Fry:school(f,v,t,red);school(f,v,t,gold);break;
        case Event::Moonlight:fireflies(f,v,t);break;
        default:break;
        }
    }
}
} // namespace cp
