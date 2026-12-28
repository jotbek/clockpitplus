#include "light.hpp"

namespace cp {
namespace {

// Stable scenery at a given location, including across module changes.
float noise(int x, std::int64_t z = 0) {
    std::uint32_t h = std::uint32_t(x)*0x9e3779b9u + std::uint32_t(z)*0x85ebca6bu;
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    return (h & 65535) / 65535.f;
}

void stars(Frame& f, double t, int count, int height) {
    for (int i = 1; i <= count; ++i) {
        int x = int(noise(i, 1)*63.99f), y = int(noise(i, 2)*height);
        float glow = (.18f + .72f*noise(i, 3))*(.74f + .26f*std::sin(t*(1 + noise(i,4)) + i));
        Color light = scale(i%3 ? Color(140,193,255) : Color(255,230,197), glow);
        f.add(x, y, light);
        if (i%13 == 0) {
            Color ray = scale(light, .29f);
            f.add(x-1,y,ray);
            f.add(x+1,y,ray);
            f.add(x,y-1,ray);
            f.add(x,y+1,ray);
        }
    }
}

constexpr float horizon = 30.f;
constexpr float focal = 34.f;

void sunset(Frame& f, double t, float sunX) {
    for (int y = 0; y <= 30; ++y) {
        Color sky = mix(Color(13,3,39), Color(157,9,97), y*y/980.f);
        for (int x = 0; x < 64; ++x) {
            float dx = x-sunX, dy = y-18;
            float r2 = dx*dx + dy*dy;
            f.set(x, y, sky);
            f.add(x, y, scale(Color(223,55,66), 1/(1+.012f*r2)));
        }
    }
    stars(f, t*.6f, 30, 12);
    for (int y = 5; y <= 30; ++y) {
        if (y==17 || y==20 || y==23 || y==24 || y==27 || y==28) continue;
        Color sun = mix(Color(255,250,104), Color(255,26,101), (y-6)/21.f);
        for (int x = 0; x < 64; ++x) {
            float r2 = (x-sunX)*(x-sunX) + (y-18)*(y-18);
            if (r2 < 169) f.set(x, y, mix(f.get(x,y), sun, (169-r2)/14));
        }
    }
    for (int x = 0; x < 64; ++x) {
        float dx = x-sunX;
        float ridge = .5f + .31f*std::sin(.33f*dx) + .19f*std::cos(.72f*dx);
        int y = int(30 - ridge*std::abs(dx)*.32f - noise(x,42)*2);
        f.rect(x, y, 1, 64-y, Color(78,9,100));
    }
}

struct Vertex { float x, y; };

// Each projected triangle has two visible grid edges, one across the valley
// and one along it. Distance to the edges gives sub-pixel neon line widths.
void facet(Frame& f, Vertex a, Vertex b, Vertex c, Color face, Color grid, Color rail) {
    float bx = b.x-a.x, by = b.y-a.y, cx = c.x-a.x, cy = c.y-a.y;
    float area = bx*cy - by*cx;
    if (area >= -.001f) return;
    int x0 = std::max(0, int(std::ceil(std::min({a.x,b.x,c.x}))));
    int x1 = std::min(63, int(std::max({a.x,b.x,c.x})));
    int y0 = std::max(0, int(std::ceil(std::min({a.y,b.y,c.y}))));
    int y1 = std::min(63, int(std::max({a.y,b.y,c.y})));
    if (x1 < x0 || y1 < y0) return;
    float across = 1/std::sqrt(bx*bx + by*by);
    float along = 1/std::sqrt(cx*cx + cy*cy);
    for (int x = x0; x <= x1; ++x) {
        for (int y = y0; y <= y1; ++y) {
            float u = cx*(y-a.y) - cy*(x-a.x);
            float v = by*(x-a.x) - bx*(y-a.y);
            if (u < -.001f || v < -.001f || u+v > .001f-area) continue;
            float dx = u*along, dy = v*across;
            float glow = 1/(1 + 4*std::min(dx*dx, dy*dy));
            f.set(x, y, mix(face, dx < dy ? rail : grid, glow));
        }
    }
}

float path(double z) {
    return 2.6*std::sin(.103*z) + 1.4*std::sin(.064*z + 1.5);
}

float elevation(int x, std::int64_t z) {
    float side = std::abs(x) - 2.f;
    if (side <= 0) return 0;
    float wave = std::sin(.49*z + x*.71) + .6*std::sin(.76*z - x*.46);
    return std::min(side*1.29f, 9.5f)*(.75f + .24f*wave + .26f*noise(x,z));
}

void gates(Frame& f, double camera, float center, float eye, float t) {
    // Keep the feet on the projected road edges as the viewer flies through.
    const float fade = fx::envelope(t);
    const double start = camera-3.8*t;
    const float points[][2]={{-2,0},{-2,4.35f},{-1.08f,5.4f},{1.08f,5.4f},{2,4.35f},{2,0}};
    for (int i=8; i>=0; --i) {
        const double z=start+4.9+3.68*i;
        float d=float(z-camera);
        if (d<1.6f || d>25) continue;
        float k = focal/d;
        float cx = center+(path(z)-path(camera))*k;
        float light = fade*fx::unit((25-d)*.09f);
        Color c=hsv(47+i*66+12*t,.9f,1);
        for (int j=0; j<5; ++j) {
            float x=cx+k*points[j][0],y=horizon+(eye-points[j][1])*k;
            float u=cx+k*points[j+1][0],v=horizon+(eye-points[j+1][1])*k;
            fx::stroke(f,x,y,u,v,c,light*2.f);
            if (d<8) {
                fx::stroke(f,x+1,y+1,u+1,v+1,c,light*.63f);
                fx::glow(f,x,y,3.8f,c,light*.7f);
            }
            if (j==2 || j==0 || j==4) {
                float p=fx::phase(1.38f*t+.21f*i);
                if (j==4) p=1-p;
                fx::dot(f,x+(u-x)*p,y+(v-y)*p,{255,246,227},light*1.9f);
            }
        }
    }
}

void terrain(Frame& f, double t, int age) {
    double camera = 3.8*t;
    float center = 31.5f - .54f*focal*(path(camera+1)-path(camera));
    sunset(f, t, center);

    // Project successive rows from the far ridge towards the viewer. Grid
    // positions are fixed in the world as the camera travels down the pass.
    constexpr int half = 35;
    using Row = std::array<Vertex, 2*half+1>;
    Row far{}, near{};
    auto start = std::int64_t(camera);
    float origin = path(camera);
    float eye = 3.15f + .12f*std::sin(t*.72f);
    for (auto z = start+30; z >= start+1; --z) {
        float depth = z-camera;
        float projection = focal/std::max(.8f, depth);
        float mid = center + (path(z)-origin)*projection;
        for (int x = -half; x <= half; ++x) {
            near[half+x] = {mid + x*projection,
                            horizon + (eye-elevation(x,z))*projection};
        }
        if (z < start+30) {
            float light = std::clamp((30-depth)*.061f, .05f, 1.f);
            Color line = scale(mix(Color(43,226,255), Color(244,24,201), (depth-4)/13), light);
            Color edge = scale(Color(255,51,169), light);
            Color floor = scale(Color(37,114,252), light);
            for (int x = -half; x < half; ++x) {
                int i = x+half;
                bool road = x >= -2 && x < 2;
                Color grid = road ? floor : line;
                Color face = road ? Color(16,6,47) : Color(28,5,68);
                facet(f, near[i], near[i+1], far[i], face, grid, std::abs(x)==2 ? edge : grid);
                facet(f, far[i+1], far[i], near[i+1], face, grid, std::abs(x+1)==2 ? edge : grid);
            }
        }
        far.swap(near);
    }
    if (age>=0) gates(f,camera,center,eye,age*.001f);
}

} // namespace

void showcase(Frame& f, const Input& in) {
    double seconds = in.ms*.001;
    if (in.id == "terrain") terrain(f, seconds, in.boost_ms);
}
} // namespace cp
