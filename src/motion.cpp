#include "graphics.hpp"

namespace cp {
namespace {

constexpr double pi = 3.14159265358979323846;
constexpr int side = 64;
constexpr float center = (side - 1) * .5f;
constexpr float unit = side / 16.f;
// Clockpit's preview renderer advances the zero-delay scenes at 25 Hz.
constexpr int tickMs = 40;

struct Direction { float x, y; };

template<int N>
const std::array<Direction, N>& circle() {
    static const auto table = [] {
        std::array<Direction, N> values{};
        for (int i = 0; i < N; ++i) {
            double a = i * (2 * pi / N);
            values[i] = {float(std::cos(a)), float(std::sin(a))};
        }
        return values;
    }();
    return table;
}

void donut(Frame& f, std::int64_t ms) {
    // Supersample the projected surface at twice the LED resolution. Densely
    // spaced points keep the near wall closed when the torus turns edge-on.
    constexpr int n = 2 * side;
    std::array<float, n * n> depth;
    depth.fill(10.f);
    std::array<std::uint8_t, n * n> shade{};
    const double t = ms * .001;
    const float sa = std::sin(.6 + t), ca = std::cos(.6 + t);
    const float sb = std::sin(.3 + .65*t), cb = std::cos(.3 + .65*t);
    const float tx = ca*sb, ty = -sa, tz = ca*cb;
    auto light = [](float x, float y, float z) { return -.35f*x + .45f*y - .82f*z; };
    const float tubeLight = light(tx, ty, tz);
    for (Direction ring : circle<640>()) {
        float rx = ring.x*cb + ring.y*sa*sb;
        float ry = ring.y*ca;
        float rz = -ring.x*sb + ring.y*sa*cb;
        float ringLight = light(rx, ry, rz);
        for (Direction tube : circle<160>()) {
            float nz = tube.x*rz + tube.y*tz;
            if (2*tube.x + .6f + 6*nz >= 0) continue;  // back face
            float z = 6 + 2*rz + .6f*nz;
            float projection = (.85f*n) / z;
            float radius = 2 + .6f*tube.x, height = .6f*tube.y;
            int x = int(n/2 + projection*(radius*rx + height*tx));
            int y = int(n/2 - projection*(radius*ry + height*ty));
            if (unsigned(x) >= n || unsigned(y) >= n) continue;
            int p = x*n + y;
            if (z >= depth[p]) continue;
            depth[p] = z;
            float diffuse = tube.x*ringLight + tube.y*tubeLight;
            shade[p] = std::uint8_t(24 + 231*std::clamp(diffuse, 0.f, 1.f));
        }
    }
    for (int x = 0; x < side; ++x) {
        for (int y = 0; y < side; ++y) {
            int p = 2*(x*n+y);
            int g = (shade[p]+shade[p+1]+shade[p+n]+shade[p+n+1]+2)/4;
            f.set(x, y, Color(g, g, g));
        }
    }
}

void spiral(Frame& f, std::int64_t ms) {
    struct Polar { int phase, hue; };
    static const auto polar = [] {
        std::array<Polar, side*side> table{};
        for (int x = 0; x < side; ++x) {
            for (int y = 0; y < side; ++y) {
                double dx = (x-center)/unit, dy = (y-center)/unit;
                double r = std::hypot(dx, dy);
                double a = 1.45*r - std::atan2(dy, dx) + 8;
                table[x*side+y] = {int(a * (128/pi) + .5), r < 7.7 ? int(10*r + .5) : -1};
            }
        }
        return table;
    }();
    constexpr int period = 3142;
    int phase = int((ms % period * 256 + period/2) / period);
    f.clear();
    for (int x = 0; x < side; ++x) {
        for (int y = 0; y < side; ++y) {
            auto [a, hue] = polar[x*side+y];
            int angle = (a + phase) & 255;
            if (hue < 0 || angle >= 114) continue;
            // The ribbon runs through HSL hues 280 to 357 at 94% saturation.
            int light = 189 - (angle*160 + 128)/256;
            int half = (std::min(light, 255-light)*241 + 128)/256;
            int red = light + half, blue = red;
            if (hue < 20) red -= ((20-hue)*half + 15)/30;
            else blue -= ((hue-20)*half + 15)/30;
            f.set(x, y, Color(red, light-half, blue));
        }
    }
}

// Preserve the integer ramps from core.colors, including rounding on the
// descending half of each sector. Three animations share this palette.
const auto spectrum = [] {
    std::array<Color, 360> palette{};
    for (int hue = 0; hue < 360; ++hue) {
        int up = (hue % 60)*255 / 60, down = 255-up;
        switch (hue/60) {
            case 0: palette[hue] = Color(255, up, 0); break;
            case 1: palette[hue] = Color(down, 255, 0); break;
            case 2: palette[hue] = Color(0, 255, up); break;
            case 3: palette[hue] = Color(0, down, 255); break;
            case 4: palette[hue] = Color(up, 0, 255); break;
            case 5: palette[hue] = Color(255, 0, down); break;
        }
    }
    return palette;
}();

void vortex(Frame& f, std::int64_t ms) {
    static const auto angles = [] {
        std::array<std::uint16_t, side*side> table{};
        for (int x = 0; x < side; ++x) {
            for (int y = 0; y < side; ++y) {
                double a = std::atan2(y - side/2, x - side/2) * 180/pi;
                table[x*side+y] = std::uint16_t((a < 0 ? a+360 : a)*128);
            }
        }
        return table;
    }();
    // The Pico advances by 0.2 rad every 100 ms. Resolve intermediate poses.
    int phase = int(std::fmod(ms * (.002 * 180/pi), 360.) * 128);
    for (int x = 0; x < side; ++x)
        for (int y = 0; y < side; ++y)
            f.set(x, y, spectrum[((angles[x*side+y] + phase)/128) % 360]);
}

void lava(Frame& f, std::int64_t ms) {
    const double ticks = 1 + double(ms)/tickMs;
    std::array<float, side> sines, cosines;
    for (int i = 0; i < side; ++i) {
        // Keep one spatial wave across the panel, as on the 16x16 display.
        sines[i] = std::sin(.2*ticks + .4*i/unit);
        cosines[i] = std::cos(1 + .28*ticks + .4*i/unit);
    }
    for (int x = 0; x < side; ++x) {
        for (int y = 0; y < side; ++y) {
            int r = int(128 + (sines[x] + cosines[y])*63);
            int g = int(128 + (sines[y] + cosines[x])*63);
            f.set(x, y, Color(r/2, g/2, (255-r)/2));
        }
    }
}

void rainbow(Frame& f, std::int64_t ms) {
    int phase = int(ms/tickMs % 360);
    float fraction = (ms % tickMs)/float(tickMs);
    auto gradient = [fraction](int hue) {
        return mix(spectrum[hue % 360], spectrum[(hue+1) % 360], fraction);
    };
    for (int x = 0; x < side; ++x) {
        Color a = gradient(x + phase);
        Color b = gradient(x + phase + 100);
        for (int y = 0; y < side; ++y) {
            auto blend = [y](int u, int v) { return (u*(side-y) + v*y)/side; };
            f.set(x, y, Color(blend(a.r,b.r), blend(a.g,b.g), blend(a.b,b.b)));
        }
    }
}

// Q26 as in the firmware. A native 64-bit product replaces the Pico's split
// multiplication. The last iteration can still escape, even at the limit.
constexpr int q26 = 1 << 26;
int escape(int cr, int ci, int limit) {
    std::int64_t r = 0, i = 0;
    for (int n = 0; ; ++n) {
        auto rr = r*r >> 26, ii = i*i >> 26;
        if (rr + ii > 4*q26) return n;
        if (n == limit) return 0;
        i = 2*(r*i >> 26) + ci;
        r = rr - ii + cr;
    }
}

struct View {
    double x, y, width = 2.8;

    template<int N, typename Visitor>
    void sample(Visitor visit) const {
        const int limit = 24 + 8*(width<1) + 8*(width<.1) + 8*(width<.01);
        const double step = width/N;
        std::array<int, N> rows;
        for (int j = 0; j < N; ++j) rows[j] = int((y + (j+.5-N/2)*step)*q26);
        for (int i = 0; i < N; ++i) {
            int real = int((x + (i+.5-N/2)*step)*q26);
            for (int j = 0; j < N; ++j) visit(i, j, escape(real, rows[j], limit));
        }
    }

    View next() const {
        // Track the boundary on the original 16x16 grid. This preserves the
        // camera path and allows inexpensive seeking after a skipped frame.
        constexpr int n = 16;
        int it[n][n];
        sample<n>([&](int i, int j, int count) { it[i][j] = count; });
        int best = 0, distance = 4*n*n, dx = 0, dy = 0;
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                if (!it[i][j]) continue;
                int px = 2*i+1-n, py = 2*j+1-n;
                // Midpoints bordering black pixels take precedence over the
                // fallback, the nearest sample with the slowest escape.
                int priority = 100;
                if (i+1 < n && !it[i+1][j]) ++px;
                else if (i && !it[i-1][j]) --px;
                else if (j+1 < n && !it[i][j+1]) ++py;
                else if (j && !it[i][j-1]) --py;
                else priority = it[i][j];
                int d = px*px + py*py;
                if (priority > best || (priority == best && d < distance)) {
                    best = priority;
                    distance = d;
                    dx = px;
                    dy = py;
                }
            }
        }
        double step = width/n * .5 * .3;
        return {x + dx*step, y + dy*step, width*.965};
    }
};

void mandelbrot(Frame& f, std::int64_t ms) {
    constexpr View targets[] = {{-.7436439, .1318259}, {.2745290, .4822550},
                                {-.1010964, .9562865}, {-1.7687788, -.0017390}};
    constexpr int steps = 262;  // 2.8 * 0.965^262 first drops below 0.00025
    int target = int(ms/tickMs/steps % 4);
    int step = int(ms/tickMs % steps);
    struct Tracker {
        int target = -1, step = 0;
        View a{}, b{};
    };
    static thread_local Tracker camera;
    if (camera.target != target || step < camera.step)
        camera = {target, 0, targets[target], targets[target].next()};
    while (camera.step < step) {
        camera.a = camera.b;
        camera.b = camera.a.next();
        ++camera.step;
    }
    const View &a = camera.a, &b = camera.b;
    double t = double(ms % tickMs)/tickMs;
    View view{a.x + t*(b.x-a.x), a.y + t*(b.y-a.y), a.width + t*(b.width-a.width)};
    int phase = int((ms % (120*tickMs))*3/tickMs);
    view.sample<side>([&](int x, int y, int count) {
        f.set(x, y, count ? spectrum[(22*count + phase) % 360] : Color{});
    });
}

float ease(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t*t*(3 - 2*t);
}

struct Ring {
    float orbit;
    int turns;
    float offset, start;
    Color color;
};

void pulsar(Frame& f, const Input& in) {
    static const Ring rings[] = {
        {6.90f,  2, .10f, .84f, Color(24,235,255)},
        {6.05f, -2, 1.13f, .64f, Color(255,37,142)},
        {5.10f,  3, 2.17f, .44f, Color(255,164,23)},
        {0, -2, .50f, .24f, Color(135,80,255)},
        {0,  3, .75f, .04f, Color(37,255,152)}
    };
    // Opening the portal changes the timeline without changing the spin.
    int spin = int(in.ms % 16000);
    int ms = in.boost_ms < 0 ? spin : (in.boost_ms % 16000 + 7600) % 16000;
    float angle = float(spin * (2*pi / 16000));
    float fold = ease((ms-7600)/2000.f) * ease((15300-ms)/1900.f);
    float flight = 2 * ease((ms-9200)/4600.f);
    float sway = (.31f + 1.46f*fold)*unit;
    float cx = center + sway*std::sin(3*angle), cy = center + sway*std::cos(4*angle);
    float size = (1.63f + .29f*std::sin(10*angle)) * (1 - .72f*fold);

    std::array<std::uint8_t, side*side> depth{};
    for (int x = 0; x < side; ++x) {
        for (int y = 0; y < side; ++y) {
            float dx = (x-cx)/unit, dy = (y-cy)/unit;
            float d = dx*dx + dy*dy;
            float edge = 64*(size*size-d);
            if (edge >= 0) {
                depth[x*side+y] = d < size*size*.5f ? 255 : 174;
                f.set(x, y, Color(255, 180 + edge*.5f, 65 + edge));
            } else {
                float glow = std::max(0.f, 12288/(56-edge) - 9);
                f.set(x, y, Color(glow, glow*.25f, glow*fold));
            }
        }
    }

    for (int j = 0; j < (fold > 0 ? 5 : 3); ++j) {
        const Ring& ring = rings[j];
        float phase = ring.start + flight;
        phase -= std::floor(phase);
        float fade = ease(phase*6) * ease((1-phase)*9);
        float power = (ring.orbit ? 1-fold : 0) + fade*fold;
        if (power < .02f) continue;
        float ox = cx + (center-cx)*phase*fold, oy = cy + (center-cy)*phase*fold;
        float radius = ring.orbit*(1-fold) + (1+phase*(5.4f+6*phase))*fold;
        float azimuth = ring.turns*angle + ring.offset + .25f*std::sin(3*angle);
        float tilt = (1.16f + .76f*std::sin((j+2)*angle + j*float(pi)))*(1-fold);
        float dx = std::cos(azimuth), dy = std::sin(azimuth);
        float minor = radius*std::cos(tilt), vz = radius*std::sin(tilt);
        float head = spin*(j+4)/250.f + 13*j;
        // More samples per hoop keep the arcs connected across the full panel.
        // The glints still travel in the original 64 angular units.
        constexpr int samples = 512;
        const auto& directions = circle<samples>();
        for (int i = 0; i < samples; ++i) {
            auto [u,v] = directions[i];
            float z = v*vz;
            float projection = unit*27/(27-z);
            float px = ox + (u*radius*dx - v*minor*dy)*projection;
            float py = oy + (u*radius*dy + v*minor*dx)*projection;
            if (px < -2 || py < -2 || px > side+1 || py > side+1) continue;
            float trail = head - i*(64.f/samples);
            trail -= std::floor(trail/32)*32;
            float glint = std::max(0.f, 210 - std::min(trail*35, (32-trail)*70));
            float distance = 56*z/(vz + 94.f/64);
            float shade = 193 + distance + 47*fold;
            if (int(trail)%16 > 10) shade -= fold*194;
            auto channel = [&](int c) { return power*(c*shade/256 + glint); };
            Color color(channel(ring.color.r), channel(ring.color.g), channel(ring.color.b));
            int ix = int(std::floor(px)), iy = int(std::floor(py));
            for (int x = std::max(0, ix-1); x <= std::min(side-1, ix+2); ++x) {
                for (int y = std::max(0, iy-1); y <= std::min(side-1, iy+2); ++y) {
                    float sx = px-x, sy = py-y;
                    float coverage = 1 - .25f*(sx*sx + sy*sy);
                    if (coverage <= 0) continue;
                    // A faint edge must not obscure a solid arc behind it.
                    int rank = int(73 + distance + 127*coverage*power);
                    auto& previous = depth[x*side+y];
                    if (rank <= previous) continue;
                    previous = std::uint8_t(rank);
                    f.set(x, y, scale(color, coverage));
                }
            }
        }
    }
}

} // namespace

void motion(Frame& f, const Input& in) {
    if (in.id == "donut") donut(f, in.ms);
    else if (in.id == "spiral") spiral(f, in.ms);
    else if (in.id == "colorvortex") vortex(f, in.ms);
    else if (in.id == "lava") lava(f, in.ms);
    else if (in.id == "rainbow") rainbow(f, in.ms);
    else if (in.id == "mandelbrot") mandelbrot(f, in.ms);
    else if (in.id == "pulsar") pulsar(f, in);
}
} // namespace cp
