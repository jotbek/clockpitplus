#include "light.hpp"

namespace cp {
namespace {

float sq(float v) { return v*v; }
float sat(float v) { return std::clamp(v, 0.f, 1.f); }

// Distribute a drifting speck over neighbouring LEDs so it never blinks
// out while crossing a pixel boundary.
void spark(Frame& f, float x, float y, Color c) {
    int i = int(std::floor(x)), j = int(std::floor(y));
    float u = x-i, v = y-j;
    f.add(i,j,scale(c,(1-u)*(1-v)));
    f.add(i+1,j,scale(c,u*(1-v)));
    f.add(i,j+1,scale(c,(1-u)*v));
    f.add(i+1,j+1,scale(c,u*v));
}

void water(Frame& f, double t, float cx, float cy) {
    // Broad shafts of blue light drift through the water behind the bell.
    float light = 14 + 9*std::sin(.34*t);
    for (int x = 0; x < 64; ++x) {
        float u = sq(x-cx);
        for (int y = 0; y < 64; ++y) {
            float d = x - .46f*y - light;
            float shaft = (1/(1+.012f*d*d) + .62f/(1+.068f*sq(d-20)))*sq(1-y/64.f);
            float halo = 1/(1+.003f*(u+sq(y-cy+8)));
            f.set(x,y,Color(17*halo*halo, 29*shaft + 6*halo, 53*shaft + 40*halo));
        }
    }
    std::uint32_t seed = 937;
    for (int i = 1; i <= 72; ++i) {
        seed = 1664525u*seed + 1013904223u;
        float x = (seed>>26) + 1.8*std::sin(t*.44+i);
        float y = 65-std::fmod((seed & 65535)*.001 + t*(.9 + (i%7)*.38), 68.);
        float b = (.28f+.11f*(i%6))*(.74 + .26*std::sin(1.63*t+i*3));
        spark(f,x,y,scale(i%5 ? Color(47,179,255) : Color(188,108,255), b));
    }
}

// Small, distant swimmers are softened and shifted towards blue.
void distant(Frame& f, double t, float cx, float cy, float strength) {
    float w = 5 + .66*std::sin(t*2.7);
    float h = 8.6f - w;
    Color c = scale(Color(24,118,184), strength);
    for (int x = int(cx)-6; x <= int(cx)+6; ++x) {
        float dx = (x-cx)/w;
        if (std::abs(dx) >= 1) continue;
        float arc = std::sqrt(1-dx*dx);
        for (int y = int(cy)-5; y <= int(cy)+1; ++y) {
            float d = y-cy + h*arc;
            float e = cy-y + arc;
            float glow = .27f + .62f/(1+3*d*d) + .55f/(1+4*e*e);
            f.add(x,y,scale(c,sat(d+.7f)*sat(e+.7f)*glow));
        }
    }
    for (int j = -2; j <= 2; ++j) {
        for (int i = 1; i < 10; ++i) {
            float x = cx + j*w*.32f + i*.12*std::sin(.62*i - 1.5*t + j);
            spark(f,x,cy+i,scale(c,.51f-.05f*i));
        }
    }
}

struct Swimmer {
    float cx, cy, radius, height, tilt;

    void tendrils(Frame& f, double t) const {
        // Long fine tentacles behind four ruffled oral arms. A pulse from
        // the bell travels down each strand with a different phase lag.
        for (int i = 0; i < 13; ++i) {
            bool arm = i >= 9;
            float root = arm ? (i-10.5f)*.225f : (i-4)*.224f;
            float offset = root*radius;
            float y0 = cy + tilt*offset - 1;
            float length = (arm ? 24 : 30) + 5*std::sin(i*4.18 + .52*t) - 6*std::abs(root);
            // Repeat after ten turns so both the 1.7x and 2.2x harmonics
            // meet continuously at the wrap.
            float phase = std::fmod(i*2.4 - t*(1.67+.12*(i%3)), 62.8318530718);
            float flow = std::fmod(.94*t, 6.28318530718);
            Color start = arm ? Color(255,131,45) : i%2 ? Color(242,42,162) : Color(9,201,255);
            Color end = arm ? Color(246,28,187) : i%2 ? Color(100,50,255) : Color(28,160,255);
            for (int y = int(y0)+1; y < 64 && y < y0+length; ++y) {
                float v = (y-y0)/length;
                float a = phase + v*(arm ? 12 : 8);
                float curl = std::sin(a) + .28f*std::sin(2.2f*a + i);
                float drift = 5*std::sin(3*v-flow) - .84f*tilt*length;
                float x = cx + offset*(1-.18f*v) + v*drift + (1+2*v)*curl;
                float wave = std::sin(a*1.7f);
                float width = arm ? .79f+(1-v)*(.73f+.6f*wave) : .76f;
                float brightness = (.89f+.21f*wave)*(1-.29f*v)*sat((1-v)*12);
                Color c = mix(start,end,v);
                if (arm) c = mix(c,Color(255,243,156),sat(wave)*(1-v));
                else c = mix(c,Color(168,252,255),sat((wave-.82f)*4));
                for (int j = int(x)-2; j <= int(x)+2; ++j) {
                    float d = (x-j)/width;
                    f.add(j,y,scale(c,brightness/(1+1.6f*d*d)));
                }
            }
        }
    }

    void bell(Frame& f, double t) const {
        float bend = .17*std::sin(.86*t);
        for (int x = int(cx-radius); x <= int(cx+radius); ++x) {
            float u = (x-cx)/radius;
            if (std::abs(u) > 1) continue;
            float arc = std::sqrt(1-u*u);
            float axis = cy + tilt*(x-cx);
            float top = axis - height*arc;
            float lobe = (u+1)*3.5f;
            float s = lobe - std::floor(lobe);
            float scallop = 4*s*(1-s);
            float rim = axis + arc*(1+2.6f*scallop);
            for (int y = int(top)-1; y <= int(rim)+2; ++y) {
                float crown = y-top, edge = rim-y;
                float depth = sat((y-axis+height)/height);
                // Project the curved meridians from the crown to the seven
                // lobes. Their spacing shrinks towards the top of the dome.
                float span = std::sqrt(std::max(.03f,depth*(2-depth)));
                float meridian = ((u/span + bend*(1-depth)) + 1)*3.5f;
                float distance = (meridian-std::round(meridian))*span*radius/3.5f;
                float rib = 1/(1+3.1f*distance*distance);
                float lip = 1/(1+2.6f*edge*edge);
                float shine = 1/(1+.82f*crown*crown);
                float core = 1/(1+6*u*u+18*sq(depth-.68f));
                Color shell = mix(Color(247,43,89), Color(28,3,121), depth);
                Color filament = mix(Color(255,185,69), Color(32,242,255), depth);
                float opacity = sat(crown+1)*sat(edge+1);
                f.set(x,y,mix(f.get(x,y),shell,opacity*.9f));
                f.add(x,y,scale(Color(241,68,16),core*opacity*.68f));
                f.add(x,y,scale(filament,(.28f+.72f*depth)*rib*opacity));
                f.add(x,y,scale(Color(255,190,92),shine*(1-.5f*depth)));
                float glint = 1/(1+38*sq(u+.38f)+.72f*sq(crown-2));
                f.add(x,y,scale(Color(255,209,94),glint*opacity));
                f.add(x,y,scale(Color(59,255,255),lip));
            }
        }
        for (int i = 0; i <= 7; ++i) {
            float dx = radius*(i/3.5f-1);
            float y = cy + tilt*dx + std::sqrt(std::max(0.f,1-sq(dx/radius)));
            spark(f,cx+dx,y,Color(255,244,171));
        }
    }
};

void school(Frame& f, float t, float cx, float cy, bool front) {
    // Two depths swim in opposite directions and bend around the bell.
    const float direction = front ? 1.f : -1.f;
    for (int i=0; i<15; ++i) {
        float p = (t-.104f*i-.05f*fx::random(i+30))*(front?.32f:.3f);
        if (p<0 || p>1) continue;
        const float x = 31.5f+direction*(p-.5f)*87;
        float arc = fx::unit(1-(x-cx)*(x-cx)/1240);
        float y = cy+direction*(4+16*arc)+3.3f*std::sin(5*p+i*.52f);
        y += (fx::random(i+8)-.5f)*15;
        const float tail = std::sin(i+13*t), s = front?1.12f:.77f;
        const float alpha = fx::envelope(t)*(front?1:.73f);
        const Color skin = front ? Color(255,131,18) : Color(33,221,255);
        const Color tip = front ? Color(255,236,133) : Color(156,255,255);
        const float dx = direction*s, bend = tail*s;
        for (int wing:{-1,1})
            fx::stroke(f,x-2*dx,y,x-4.1f*dx,y+bend+wing*1.35f*s,skin,alpha);
        fx::glow(f,x,y,2.4f*s,skin,alpha*1.85f);
        fx::stroke(f,x-1.6f*dx,y-.53f*s,x+1.6f*dx,y-.53f*s,tip,alpha*1.1f);
        fx::dot(f,x+1.9f*dx,y,tip,alpha*1.65f);
        if (front) {
            int u=int(std::round(x+.75f*dx)),v=int(std::round(y));
            f.set(u,v,mix(f.get(u,v),{52,20,19},alpha));
        }
    }
}

} // namespace

void reef(Frame& f, const Input& in) {
    double t = in.ms*.001;
    double stroke = 2.64*t + .24*std::sin(1.32*t);
    float squeeze = std::sin(stroke);
    Swimmer hero;
    hero.cx = 31.5 + 5.4*std::sin(.54*t) + 1.7*std::sin(.97*t);
    hero.cy = 27.1 + 2.6*std::cos(.78*t) + 1.46*std::cos(stroke+.64);
    hero.radius = 18.5f - 2.4f*squeeze;
    hero.height = 16.4f + 2.2f*squeeze;
    hero.tilt = .16*std::cos(.54*t) + .08*std::cos(.97*t);
    water(f,t,hero.cx,hero.cy);
    distant(f,t,8 + 2*std::sin(.47*t),20 + 7*std::cos(.41*t),.78f);
    distant(f,t+3,55 + 2*std::cos(.67*t),42 + 7*std::sin(.49*t),.62f);
    if (in.boost_ms>=0) school(f,in.boost_ms*.001f,hero.cx,hero.cy,false);
    hero.tendrils(f,t);
    hero.bell(f,t);
    if (in.boost_ms>=0) school(f,in.boost_ms*.001f,hero.cx,hero.cy,true);
}
} // namespace cp
