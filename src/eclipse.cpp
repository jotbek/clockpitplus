#include "graphics.hpp"

namespace cp {
namespace {

constexpr float tau = 6.28318530718f;
constexpr float horizon = 11.6f;
constexpr float inclination = .235f, roll = .315f, bend = 154;

float smooth(float x) {
    x = std::clamp(x, 0.f, 1.f);
    return x*x*(3-2*x);
}

float random01(std::uint32_t i) {
    i = (i ^ (i >> 16))*0x7feb352du;
    i = (i ^ (i >> 15))*0x846ca68bu;
    return (i >> 8)*(1.f/16777216);
}

struct Stream {
    float angle = 0, radius = 0, gain = 0;
    int tint = 0;

    void set(float a, float r, float weight) {
        if (r <= 12 || r >= 42 || weight <= 0) return;
        angle = a;
        radius = r;
        // The approaching limb is brighter and shifts from amber to blue.
        float approach = -std::cos(a);
        float hot = smooth((36-r)/22);
        float edge = smooth((r-12)/3.3f) * smooth((42-r)/15);
        gain = edge * weight * (.57f+.49f*hot) * (1+.13f*approach);
        tint = int(15*smooth(-.11f+.83f*approach+.26f*hot));
    }
};

struct Ray {
    Stream disk[2], echo;
    float angle, ring;
};

struct Lens {
    Frame sky;
    Ray rays[64][64];
    Color palette[16][256];
    float waves[1024];

    Lens() {
        for (int i = 0; i < 1024; ++i) waves[i] = std::sin(i*tau/1024);
        const Color warm[] = {{0,0,0},{130,21,31},{252,84,21},{255,173,68},{255,248,203}};
        const Color cold[] = {{0,0,0},{54,33,145},{60,133,255},{96,223,255},{219,250,255}};
        for (int j = 0; j < 16; ++j) {
            for (int i = 0; i < 256; ++i) {
                int k = i/64;
                float t = (i%64)/63.f;
                palette[j][i] = mix(mix(warm[k],warm[k+1],t),mix(cold[k],cold[k+1],t),j/15.f);
            }
        }
        // Trace the fixed view once. u runs along the disk, v across it.
        const float c = std::cos(roll), s = std::sin(roll);
        for (int x = 0; x < 64; ++x) {
            for (int y = 0; y < 64; ++y) {
                float dx = x-31.5f, dy = y-31.5f;
                float u = dx*c - dy*s, v = dy*c + dx*s;
                float d2 = u*u + v*v, d = std::sqrt(d2);
                float h = d-horizon;
                Ray& ray = rays[x][y];
                ray.angle = std::atan2(v,u);
                ray.ring = std::exp(-2.2f*h*h);
                float halo = smooth((h+1.6f)/1.8f)/(1+.58f*h*h);
                float dust = smooth(h/5)/(1+.013f*v*v);
                sky.set(x,y,Color(106*halo + 23*dust,31*halo + 5*dust,53*halo + 32*dust));

                // Front half traverses the shadow. The far side is displaced
                // above it by inverting a thin lens along each line of sight.
                // Two samples across the foreshortened disk keep strands smooth.
                for (int i = 0; i < 2; ++i) {
                    float w = v + (i ? .24f : -.24f);
                    float z = w/inclination;
                    float radius = std::sqrt(u*u + z*z);
                    float a = std::atan2(z,u);
                    if (w < 0) {
                        float lens = bend*z*z/(radius*radius);
                        ray.disk[i].set(a, radius*(1-lens/(u*u+w*w)), smooth(h/1.5f));
                    } else {
                        ray.disk[i].set(a, radius, 1.17f-.22f*std::abs(u/radius));
                    }
                }
                // A second, compressed image of the far disk below the ring.
                if (v > 0) {
                    ray.echo.set(-ray.angle, 13+(h-1.1f)*6.8f, .87f*smooth(v/d));
                }
            }
        }
    }

    float wave(float angle) const {
        return waves[int(std::floor(angle*(1024/tau))) & 1023];
    }

    Color emission(const Stream& stream, float t) const {
        if (!stream.gain) return {};
        // Orbital speeds decrease outwards. Overlap the two rotating layers
        // instead of shearing a texture indefinitely on a long-running panel.
        float r = stream.radius, a = stream.angle;
        float inner = smooth((34-r)/17);
        float fast = a - 7*t, slow = a - 3*t;
        float knot = wave(3*fast+.31f*r) + .55f*wave(7*fast-.56f*r);
        float eddy = wave(4*slow-.28f*r) + .6f*wave(9*slow+.45f*r);
        float flow = eddy + (knot-eddy)*inner;
        float filament = wave(.69f*r + .95f*flow + .45f*wave(5*a-24*t));
        float light = .69f + .28f*flow + .15f*filament;
        int index = std::clamp(int(245*stream.gain*light),0,255);
        return palette[stream.tint][index];
    }

    static void point(Frame& f, float px, float py, Color color, float strength) {
        int ix = int(std::floor(px)), iy = int(std::floor(py));
        float tx = px-ix, ty = py-iy;
        f.add(ix,iy,scale(color,strength*(1-tx)*(1-ty)));
        f.add(ix+1,iy,scale(color,strength*tx*(1-ty)));
        f.add(ix,iy+1,scale(color,strength*(1-tx)*ty));
        f.add(ix+1,iy+1,scale(color,strength*tx*ty));
    }

    void flares(Frame& f, float t) const {
        // Project luminous knots forward through the same lens. Their trails
        // follow the orbit and are compressed as they pass behind the shadow.
        const float c = std::cos(roll), s = std::sin(roll);
        const int speed[] = {9,8,6,5,4,3,3,2};
        for (int i = 0; i < 8; ++i) {
            float r = 15.5f + 2.45f*i;
            float head = speed[i]*t + i*2.39f;
            float gain = .91f-.045f*i;
            for (int j = 0; j < 17; ++j) {
                float a = head - j*.033f;
                float h = wave(a), u = r*wave(a+tau/4), v = r*inclination*h;
                if (v < 0) {
                    float scale = .5f*(1+std::sqrt(1+4*bend*h*h/(u*u+v*v)));
                    u *= scale;
                    v *= scale;
                }
                float x = 31.5f+u*c+v*s, y = 31.5f+v*c-u*s;
                Color light = mix(Color(255,154,54), Color(89,210,255), smooth(.35f-u/20));
                float fade = 1-j/17.f;
                point(f,x,y,light,gain*fade*fade*(j ? .35f : .91f));
            }
        }
    }

    void stars(Frame& f, float t) const {
        for (int i = 1; i <= 155; ++i) {
            float a = random01(5*i)*tau;
            float depth = random01(5*i+1);
            float u = 67*random01(5*i+2)-33.5f + (1+depth*2)*wave(a+t);
            float v = 67*random01(5*i+3)-33.5f + 2*wave(2*a-t);
            float r = std::sqrt(u*u+v*v);
            if (r < .1f) continue;
            // Thin-lens projection. Stars near alignment stretch tangentially.
            float d = .5f*(r + std::sqrt(r*r+4*15*15));
            u /= r;
            v /= r;
            float x = 31.5f + u*d, y = 31.5f + v*d;
            if (x < -2 || y < -2 || x > 65 || y > 65) continue;
            float light = (.33f+1.55f*depth*depth)*(.82f+.18f*wave(a+9*t));
            Color color = i%6 ? Color(145,188,255) : Color(255,215,164);
            point(f,x,y,color,light);
            if (r < 10) {
                float weight = light*.72f*(1-r/10);
                point(f,x-v,y+u,color,weight);
                point(f,x+v,y-u,color,weight);
            } else if (depth > .965f) {
                for (int step : {-1,1}) {
                    point(f,x+step,y,color,.21f*light);
                    point(f,x,y+step,color,.21f*light);
                }
            }
        }
    }

    void render(Frame& f, float t) const {
        f = sky;
        stars(f,t);
        for (int x = 0; x < 64; ++x) {
            for (int y = 0; y < 64; ++y) {
                const Ray& ray = rays[x][y];
                if (ray.echo.gain) f.add(x,y,emission(ray.echo,t));
                if (ray.ring > .002f) {
                    float pulse = 1.f + .22f*wave(2*ray.angle - 11*t);
                    f.add(x,y,scale(Color(255,224,169),pulse*ray.ring));
                }
                if (ray.disk[0].gain || ray.disk[1].gain)
                    f.add(x,y,mix(emission(ray.disk[0],t),emission(ray.disk[1],t),.5f));
            }
        }
        flares(f,t);
    }
};

} // namespace

void eclipse(Frame& f, const Input& in) {
    static const Lens lens;
    lens.render(f, (in.ms % 28000)*tau/28000);
}

} // namespace cp
