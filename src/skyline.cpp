#include "light.hpp"

namespace cp {
namespace {
constexpr float tau = 6.283185307f;
constexpr int quay = 47;

float variation(int seed, int n) {
    std::uint32_t h = 0x9e3779b9u * std::uint32_t(seed) + 0x51d7348du * std::uint32_t(n);
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    return (h & 65535) / 65536.f;
}

// Four-pixel footprint keeps the small, fast-moving embers continuous.
void spark(Frame& f, float x, float y, Color c, float intensity) {
    if (x <= -1 || x >= 64 || y <= -1 || y >= quay || intensity <= 0) return;
    int u = int(x+1)-1, v = int(y+1)-1;
    float dx = x-u, dy = y-v;
    auto add = [&](int a, int b, float weight) {
        if (!Frame::inside(a,b) || weight < .02f) return;
        auto p = f.data.data() + Frame::offset(a,b);
        float s = weight*intensity;
        p[0] = std::min(255, p[0] + int(c.r*s));
        p[1] = std::min(255, p[1] + int(c.g*s));
        p[2] = std::min(255, p[2] + int(c.b*s));
    };
    add(u,v,(1-dx)*(1-dy)); add(u+1,v,dx*(1-dy));
    add(u,v+1,(1-dx)*dy);   add(u+1,v+1,dx*dy);
}

Frame dusk() {
    Frame f;
    for (int y=0;y<quay;++y) {
        float h = y*y/1450.f;
        f.rect(0,y,64,1,mix({4,6,26},{65,23,105},h));
        if (y < 20) continue;
        for (int x=0;x<64;++x) {
            float d = x-31.f;
            f.add(x,y,scale({138,48,13},std::min(1.f,(y-20)*.048f)/(1+.0028f*d*d)));
        }
    }
    return f;
}

void stars(Frame& f, float t) {
    for (int i=0;i<41;++i) {
        int x=int(64*variation(i,7)), y=int(30*variation(i,9));
        float shimmer=.36f+.18f*std::sin(t*(1+variation(i,8))+i);
        f.add(x,y,scale({121,167,248},shimmer));
    }
}

enum Shape { peony, palm, ring, willow };
struct Shell { int x,y,radius,hue; Shape shape; };
constexpr Shell shells[] = {
    {17,14,15,334,peony}, {47,16,13,181,ring}, {29,12,16,38,willow},
    {51,13,12,323,palm}, {13,18,12,195,peony}, {36,11,15,279,ring},
    {54,21,10,21,peony}, {21,13,16,155,palm}, {45,12,16,37,willow},
    {11,18,10,344,ring}, {32,13,15,194,peony}, {50,18,12,289,palm}
};

void burst(Frame& f, const Shell& s, int seed, float age, float offset) {
    float drift = (variation(seed,13)-.5f)*8;
    float hue = s.hue + offset;
    Color flame = hsv(hue,.91f,1);
    const Color white(255,236,163);
    if (age < 0) {
        // A climbing shell loses vertical speed on its way to the apex.
        for (int i=0;i<14;++i) {
            float u = -(age-i*.015f)/.92f;
            float y = s.y + (quay-s.y)*u*(.48f+.52f*u);
            float x = s.x - u*drift + .3f*std::sin(12*u+seed);
            spark(f,x,y,i<2 ? white : flame,i ? .82f-i*.058f : 1.65f);
        }
        return;
    }
    // The local bloom decays quickly, leaving the rest of the sky dark.
    float flash = 1.f/(1+age*age*17);
    for (int y=-7;y<=7;++y) for (int x=-7;x<=7;++x)
        f.add(s.x+x,s.y+y,scale(flame,flash*1.1f/(1+.18f*(x*x+y*y))));
    if (age<.2f) spark(f,s.x,s.y,white,1-age*5);

    int count = s.shape==palm ? 14 : s.shape==willow ? 28 : 34;
    float turn = variation(seed,6)*tau;
    float tail = s.shape==willow ? 1.13f : s.shape==ring ? .23f : .78f;
    int steps = s.shape==willow ? 19 : s.shape==ring ? 6 : 14;
    // Sample the trajectory once for the whole shell. Radial velocity
    // decays exponentially while the vertical fall accelerates.
    struct Point { float extent, fall, energy; };
    std::array<Point,19> path;
    for (int j=0;j<steps;++j) {
        float q = float(j)/steps, t = age-q*tail;
        if (t<=0) {steps=j;break;}
        path[j]={1-std::exp(-2.01f*t), t*t, (1-q*q)*std::min(1.f,t*4)};
    }
    for (int i=0;i<count;++i) {
        int k = seed*61+i;
        bool inner = s.shape==peony ? i%3==0 : s.shape==ring && i>=24;
        int spokes = s.shape==ring ? (inner?10:24) : count;
        float a = turn+tau*(i+(s.shape==ring ? 0 : .46f*variation(k,11)))/spokes;
        float life = (s.shape==willow ? 2.58f : 2.12f)*(.77f+.32f*variation(k,4));
        if (age>=life) continue;
        float radius = s.radius*(inner ? .48f : 1.f);
        if (s.shape!=ring) radius *= .76f+.34f*variation(k,5);
        float vx = radius*std::cos(a), vy = radius*std::sin(a);
        float gravity = (s.shape==willow ? 4.65f : 3.05f)+variation(k,8);
        float fade = std::min(1.f,(life-age)*1.85f);
        float color = hue + (inner ? 65 : 0) + (variation(k,2)-.5f)*35;
        Color glow = hsv(color,.94f,1);
        Color tip = mix(hsv(color,.5f,1),white,.2f);
        for (int j=0;j<steps;++j) {
            const auto& pt=path[j];
            float x = s.x+vx*pt.extent+.6f*pt.fall;
            float y = s.y+vy*pt.extent+gravity*pt.fall;
            float pulse = .65f+.35f*variation(k,j+50);
            float energy = j==0 ? 2.f : pt.energy*pulse;
            if (s.shape==willow && j>0 && pulse<.71f) continue;
            spark(f,x,y,j==0?tip:glow,energy*fade);
            if (j==0 && s.shape!=ring) {
                // A dim fringe around each hot tip, narrower than the trail.
                spark(f,x+.74f,y,glow,.43f*fade);
                spark(f,x-.74f,y,glow,.43f*fade);
            }
        }
    }
}

void buildings(Frame& f, float t) {
    const Color stone(4,4,19), shade(20,15,51), gold(255,167,67), aqua(76,207,255);
    // Distant blocks behind a staggered row of waterfront towers.
    for (int x=0;x<64;x+=3) {
        int y = 33+int(variation(x,3)*9);
        f.rect(x,y,3,quay-y,Color(48,26,70));
        for (int j=y+1;j<quay;j+=2)
            if (variation(x,j)>.56f) f.set(x+1,j,{145,63,89});
    }
    struct Tower { int x,y,w; bool cold; };
    constexpr Tower towers[] = {
        {-2,36,7,false}, {4,40,5,true}, {8,31,7,false}, {14,36,6,true},
        {19,40,5,false}, {24,34,5,true}, {28,37,6,false}, {34,41,6,false},
        {40,35,6,true}, {45,29,7,true}, {52,37,6,false}, {58,33,7,false}
    };
    for (auto b:towers) {
        f.rect(b.x,b.y,b.w,quay-b.y,stone);
        f.rect(b.x,b.y,1,quay-b.y,shade);
        for (int x=b.x+1;x<b.x+b.w-1;x+=2) for (int y=b.y+1;y<quay-1;y+=2) {
            float level = variation(x,y+91);
            if (level>.36f) {
                Color light = b.cold ? aqua : gold;
                if (level>.86f) light=mix(light,{255,246,208},.4f);
                f.set(x,y,scale(light,level*(1.02f+.15f*std::sin(t*.72f+x+y))));
            }
        }
    }
    // Tiered spire at the left, a glass crown and radio mast at the right.
    f.rect(9,29,5,2,stone); f.rect(10,27,3,2,stone);
    f.line(11,24,11,27,stone); f.line(10,29,12,29,gold);
    f.line(46,27,50,27,stone); f.line(46,28,50,28,stone);
    f.line(48,24,48,28,stone); f.line(46,29,50,29,aqua);
    f.line(45,30,45,43,{30,78,143});
    f.line(25,33,27,33,{168,37,106});
    f.line(59,33,62,33,{197,96,44});
    for (int x:{11,48}) f.set(x,24,scale({255,28,46},.62f+.37f*std::sin(3*t+x)));
    f.rect(0,quay-2,64,2,{3,4,13});
    for (int x=0;x<64;x+=3) {
        Color lamp=x%4==0 ? aqua : gold;
        f.set(x,quay-2,scale(lamp,.64f+.31f*variation(x,25)));
    }
}

void river(Frame& f, float t) {
    // Compress the reflection in perspective, then disturb it horizontally
    // in narrow bands. The phase is continuous so highlights travel in waves.
    // Read the three channels directly, as the source image is already clamped.
    auto lamp = [&](int x, int y) { return f.data.data()+Frame::offset(x,y); };
    std::array<std::array<int,3>,64> waterfront{};
    for (int x=0;x<64;++x) {
        for (int y=30;y<=quay-2;++y)
            for (int k=0;k<3;++k)
                waterfront[x][k]=std::max(waterfront[x][k],int(lamp(x,y)[k]));
    }
    struct Wave {
        float sine,cosine,ds,dc;
        Wave(float phase,float step):sine(std::sin(phase)),cosine(std::cos(phase)),
            ds(std::sin(step)),dc(std::cos(step)){}
        float next() {
            float s=sine;
            sine=cosine*ds+s*dc;
            cosine=cosine*dc-s*ds;
            return s;
        }
    };
    for (int y=quay;y<64;++y) {
        float depth = (y-quay)/16.f;
        float phase = 2.75f*t + 1.63f*y + 4*variation(y,72);
        Wave small(phase,.48f),longer(-1.6f*phase,.22f);
        float shift = (.7f+1.6f*depth)*small.sine;
        float afterglow[3]={};
        for (int x=0;x<64;++x) {
            float ripple = small.next(), glint = longer.next();
            int sx = std::clamp(int(x+shift+1.6f*ripple+.5f),0,63);
            int sy = std::clamp(int(quay-2-(y-quay)*2.46f+1.65f*glint),1,quay-2);
            const auto* src=lamp(sx,sy);
            auto* dst=lamp(x,y);
            float strength = .38f+.25f*ripple+.18f*glint;
            float glimmer=std::max(0.f,ripple+.25f*glint);
            float highlight=(.36f-.31f*depth)*glimmer*glimmer;
            for (int k=0;k<3;++k) {
                constexpr float blue[]={9,22,55};
                float reflection=std::max(float(src[k]),.66f*std::max(src[k-3],src[k+3]));
                float light=reflection*strength + waterfront[sx][k]*highlight;
                // Propagate glints along a wave for thin horizontal highlights.
                afterglow[k]=std::max(light,afterglow[k]*(.45f+.21f*depth));
                dst[k]=Color::channel(afterglow[k]+blue[k]*(.46f+.22f*glint));
            }
            f.add(x,y,scale({9,22,55},.46f+.22f*glint));
        }
    }
}
void finale(Frame& f,float t) {
    float fade=fx::envelope(t);
    fx::dim(f,1-.66f*fade);
    for (int i=0;i<5;++i) {
        float age=t-.93f-.18f*std::abs(i-2);
        if (age>=-.92f && age<2.8f)
            burst(f,{5+i*13,12+std::abs(i-2)*5,10,39+61*i,palm},42+i,age,0);
    }
    // The heart is a shell of individual sparks, with drag and gravity
    // applied to the entire formation. Draw it before the river mirror.
    const float age=t-1.6f;
    if (age>=-.92f && age<0) burst(f,{32,14,18,330,peony},90,age,0);
    if (age>0) {
        for (int i=0;i<80;i++) {
            const float a=i*tau/80, s=std::sin(a);
            float vx=17*s*s*s;
            float vy=-13*std::cos(a)+5*std::cos(2*a)+2*std::cos(3*a)+std::cos(4*a);
            for (int tail=0;tail<5;tail++) {
                float v=age-tail*.032f;
                if (v<=0) break;
                float size=1.12f*(1-std::exp(-2.6f*v));
                float x=31.5f+vx*size,y=14+vy*size+1.86f*v*v;
                float light=fx::unit(2.6f-v)*(.78f+.22f*std::cos(i*4+v*11));
                auto c=tail ? Color(236,19,88) : Color(255,151,134);
                fx::dot(f,x,y,c,(tail?.43f-tail*.07f:1.55f)*light);
            }
        }
    }
    for (int i=0;i<4;i++) {
        float age=t-3.19f-.17f*(i%2);
        if (age>=-.92f)
            burst(f,{7+16*i,14+(i%2)*4,13,i%2?186:42,willow},77+i,age,0);
    }
}
} // namespace

void skyline(Frame& f, const Input& in) {
    // Each burst is reconstructed from its own clock, including those already
    // in flight when the scene starts or the user changes playback speed.
    constexpr int spacing=920;
    auto elapsed = std::max<std::int64_t>(0,in.ms);
    auto clock = elapsed%(spacing*60)+610;
    float t = float(elapsed%3600000)*.001f;
    static const Frame background=dusk();
    f=background;
    stars(f,t);
    for (int i=-3;i<=1;++i) {
        int index = (int(clock/spacing)+i+60)%60;
        float age = (int(clock%spacing)-spacing*i)*.001f;
        if (age<-.92f || age>=2.9f) continue;
        const auto& shell=shells[index%12];
        burst(f,shell,index+1,age,22.f*(index/12));
        // A smaller delayed shell follows selected launches in the same volley.
        if (index%4==2 && age>=-.43f && age<2.7f) {
            int x = shell.x<=30 ? shell.x+19 : shell.x-20;
            burst(f,{x,19,8,shell.hue+122,palm},index+71,age-.48f,0);
        }
    }
    if (in.boost_ms>=0) finale(f,in.boost_ms*.001f);
    buildings(f,t);
    river(f,t);
}
} // namespace cp
