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

constexpr int lake = 43;

void auroraBand(Frame& f, double t, bool near) {
    // Sample folded curtains along their lower edge. The rays fan out from
    // the horizon, so each sky pixel sees a different part of the curve.
    struct Ray { float edge, power, height, hue; };
    std::array<Ray, 84> rays;
    for (int i = 0; i < int(rays.size()); ++i) {
        float x = i - 10.f;
        double phase = .105*x + .45*t + (near ? -.8 : 1.4);
        float fold = std::sin(.24f*x - .63f*t + .9f*std::sin(phase));
        float ripple = std::sin(.48f*x + 1.2f*fold + .83f*t);
        float edge = (near ? 24 : 14) + 6.4f*std::sin(phase) + 2.8f*fold + 1.2f*ripple;
        float ray = std::sin(1.69f*x + 2.1f*fold + .9f*t);
        float power = (.78f + .18f*ripple + .16f*ray)*(.9f + .21f*std::cos(phase*2));
        rays[i] = {edge, power, (near ? 8.f : 5.f) + 2.5f*fold + 1.8f*ray,
                   float(.5 + .5*std::sin(.075*x + .54*t))};
    }
    for (int x = 0; x < 64; ++x) {
        for (int y = 0; y < lake; ++y) {
            float u = x + 10 + (y-24)*(.008f*(x-32) + .11f);
            int i = int(u);
            float k = u-i;
            const auto &a = rays[i], &b = rays[i+1];
            float dy = a.edge + k*(b.edge-a.edge) - y;
            if (dy < -7) continue;
            float height = a.height + k*(b.height-a.height);
            float power = a.power + k*(b.power-a.power);
            float hue = a.hue + k*(b.hue-a.hue);
            float d = dy > 0 ? dy/height : -.88f*dy;
            float brightness = power/(1+d*d*1.7f);
            Color base = near ? mix(Color(15,240,245), Color(73,255,124), hue)
                              : mix(Color(255,46,170), Color(75,97,255), hue);
            Color fringe = near ? Color(8,110,255) : Color(73,10,188);
            f.add(x, y, scale(mix(base, fringe, dy/height), brightness*(near ? 1.f : .76f)));
        }
    }
}

void mountains(Frame& f) {
    // A distant ridge, a nearer pass and two pine-covered shores.
    constexpr int ridge[][9] = {
        {28, 23, 33, 30, 36, 31, 26, 32, 24},
        {30, 35, 29, 37, 39, 36, 33, 28, 34},
        {34, 38, 40, 42, 43, 42, 40, 37, 35}
    };
    const Color rock[] = {Color(31,35,91), Color(11,17,54), Color(1,3,14)};
    for (int row = 0; row < 3; ++row) {
        for (int x = 0; x < 64; ++x) {
            int i = x/8, a = ridge[row][i], b = ridge[row][i+1];
            int top = int(a + (b-a)*((x%8)/8.f) + noise(x, row+7)*2 - .45f);
            Color face = scale(rock[row], b > a ? 1.21f : .76f);
            for (int y = top; y < lake; ++y)
                f.set(x, y, scale(face, 1.f - .032f*(y-top)));
            if (row == 0)
                f.add(x, top, scale(Color(39,70,113), noise(x,24)*.67f));
            if (row == 2 && (x < 19 || x > 43) && noise(x,13) > .67f) {
                int height = int(2 + std::abs(x-32)*noise(x,20)*.31f);
                for (int j = 0; j < height; ++j) {
                    int radius = j/4;
                    f.rect(x-radius, top-height+j, 2*radius+1, 1, rock[2]);
                }
            }
        }
    }
}

void meteors(Frame& f, float t) {
    float fade = fx::envelope(t);
    for (int i=0; i<20; ++i) {
        float age = t-i*.214f;
        if (age<0 || age>1.3f) continue;
        const float vx = -31-19*fx::random(i+28);
        const float vy = 35+20*fx::random(i+11);
        const float cx = 18+66*fx::random(i+17)+vx*age;
        const float cy = -3+vy*age;
        Color c = i%3==0 ? Color(255,154,58) : Color(119,205,255);
        for (int j=0; j<32; ++j) {
            const float p = j/31.f, k = fade*(1-p)*(1-p);
            fx::dot(f,cx-vx*p*.49f,cy-vy*p*.49f,c,k*1.65f);
            if (j%3==1) {
                float scatter = p*6*(fx::random(j+i)-.5f);
                fx::dot(f,cx-vx*p*.38f+scatter,cy-vy*p*.38f+scatter,c,k);
            }
        }
        fx::glint(f,cx,cy,c,fade);
    }
}

void aurora(Frame& f, double t, int age) {
    for (int y = 0; y < lake; ++y)
        f.rect(0, y, 64, 1, mix(Color(3,3,27), Color(10,80,123), (y*y)/1550.f));
    stars(f, t, 64, 29);
    auroraBand(f, t*.73f + 2.2f, false);
    auroraBand(f, t, true);
    if (age>=0) meteors(f,age*.001f);
    mountains(f);

    // Reflect the finished upper scene. A different wave phase on each
    // scanline breaks the light into glints without random pixel flicker.
    for (int y = lake; y < 64; ++y) {
        float depth = (y-lake)/20.f;
        double wave = 2.3*t + 1.13*y + 4*noise(y, 33);
        float shift = (.7f + depth*3)*std::sin(wave);
        float sheen = .53f + .21f*std::sin(wave*.71f);
        for (int x = 0; x < 64; ++x) {
            float ripple = std::sin(.19f*x + wave);
            float u = std::clamp(x + shift + depth*ripple, 0.f, 63.f);
            float v = std::min(lake-1.f, lake-2.f - (y-lake)*1.41f + 1.7f*ripple);
            int ix = int(u), iy = int(v);
            auto sample = [&](int row) {
                return mix(f.get(ix,row), f.get(std::min(63,ix+1),row), u-ix);
            };
            Color reflection = mix(sample(iy), sample(std::min(lake-1,iy+1)), v-iy);
            f.set(x, y, scale(reflection, sheen + .10f*ripple));
            f.add(x, y, scale(Color(6,23,58), .42f + .22f*ripple));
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
    if (in.id == "aurora") aurora(f, seconds, in.boost_ms);
    else if (in.id == "terrain") terrain(f, seconds, in.boost_ms);
}
} // namespace cp
