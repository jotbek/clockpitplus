#include "light.hpp"

#include <cstring>
#include <random>
#include <type_traits>
#include <variant>

namespace cp {
namespace {

constexpr int side = 64;

struct Random {
    std::minstd_rand gen{0xC10C};
    int range(int low, int high) {
        return std::uniform_int_distribution<int>(low, high)(gen);
    }
};

struct FirePlasma {
    static constexpr int period = 20;
    static constexpr int stride = side + 2;
    Random random;
    std::uint16_t heat[side + 4][stride]{};
    bool reseed = true;

    FirePlasma() {
        for (int i = 0; i < side; ++i) step();
    }

    void step() {
        // Wider seeds and the fourth root of 0.97 preserve the flame height
        // when there are four times as many rows to travel.
        if (reseed) {
            for (int y = side + 2; y < side + 4; ++y)
                std::fill_n(heat[y], stride, 0);
            for (int i = 0; i < 12; ++i) {
                int x = random.range(1, side - 4);
                for (int y = side + 2; y < side + 4; ++y)
                    std::fill_n(&heat[y][x], 5, 4095);
            }
        }
        reseed = !reseed;
        // This top-down pass reads only the current pixel and unmodified rows.
        for (int y = 0; y < side + 2; ++y) {
            for (int x = 1; x <= side; ++x) {
                int sum = heat[y][x] + heat[y+1][x] + heat[y+2][x]
                        + heat[y+1][x-1] + heat[y+1][x+1];
                heat[y][x] = (sum * 813) >> 12;
            }
        }
    }

    void draw(Frame& f) const {
        static const Color palette[] = {
            {0,0,0}, {15,0,0}, {30,0,0}, {180,0,0}, {220,100,0},
            {252,210,60}, {252,220,100}, {255,255,180}
        };
        for (int x = 0; x < side; ++x) {
            for (int y = 0; y < side; ++y) {
                int t = heat[y][x+1];
                int i = t < 1556 ? 0 : t < 1638 ? 1 : t < 1843 ? 2 : t < 2048 ? 3 :
                        t < 2211 ? 4 : t < 2375 ? 5 : t < 2580 ? 6 : 7;
                f.set(x, y, palette[i]);
            }
        }
    }
};

struct GameOfLife {
    static constexpr int period = 100;
    static constexpr int stride = side + 2;
    Random random;
    std::uint8_t cells[2][stride * stride]{};
    int current = 0, generation = 0, pause = 0;
    int rgb[3] = {120,120,120}, delta[3] = {-1,-1,-1};

    void step() {
        if (generation == 200) {
            generation = 0;
            pause = 5;
            return;
        }
        if (pause && --pause) return;
        auto* grid = cells[current];
        auto* next = cells[1-current];
        // The extra row and column on every edge stay empty.
        if (!generation) {
            for (int y = 1; y <= side; ++y)
                for (int x = 1; x <= side; ++x)
                    grid[y*stride+x] = random.range(0, 1);
        }
        for (int y = 1; y <= side; ++y) {
            for (int x = 1; x <= side; ++x) {
                int i = y * stride + x;
                int n = grid[i-stride-1] + grid[i-stride] + grid[i-stride+1]
                      + grid[i-1] + grid[i+1]
                      + grid[i+stride-1] + grid[i+stride] + grid[i+stride+1];
                next[i] = n == 3 || (grid[i] && n == 2);
            }
        }
        current = 1-current;
        ++generation;
        for (int c = 0; c < 3; ++c) {
            if (random.range(0,100) < 5) delta[c] = random.range(0,1) ? 5 : -5;
            if (rgb[c] + delta[c] > 123) delta[c] = -5;
            if (rgb[c] + delta[c] < 0) delta[c] = 5;
            rgb[c] += delta[c];
        }
    }

    void draw(Frame& f) const {
        Color live(rgb[0], rgb[1], rgb[2]);
        if (pause) {
            f.clear(live);
            return;
        }
        f.clear();
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x)
                if (cells[current][(y+1)*stride+x+1]) f.set(x, y, live);
    }
};

struct MatrixRain {
    static constexpr int period = 25;
    Random random;
    Frame trails;

    MatrixRain() {
        for (int i = 0; i < side; ++i) step();
    }

    void step() {
        if (random.range(0,99) < 70) trails.set(random.range(0,side-1), 0, {230,255,230});
        for (int x = 0; x < side; ++x) {
            // Each column shifts by one row. Only the leading row needs to fade.
            auto* p = trails.data.data() + Frame::offset(x,0);
            std::memmove(p + 3, p, 3 * (side - 1));
            if (p[0]) p[0] = p[2] = std::max(0, p[0] - 30);
            else p[1] = std::max(0, p[1] - 10);
        }
    }

    void draw(Frame& f) const { f = trails; }
};

struct Bounce {
    static constexpr int period = 25;
    struct Ray { int x, y, dx, dy; Color color; };
    Ray rays[2] = {{1,1,1,1,{255,0,0}}, {62,1,-1,1,{0,0,255}}};
    Ray launch[2]{};
    int lastBurst = -1;
    Random random;
    Frame trails;

    Bounce() {
        for (int i = 0; i < 16; ++i) step();
    }

    void step() {
        for (auto& c : trails.data) c = std::max(0, c - 8);
        for (auto& r : rays) {
            bool hit = r.x + r.dx >= side || r.x + r.dx < 0;
            if (hit) r.dx = (r.dx < 0 ? 1 : -1) * random.range(1,2);
            if (r.y == 0 || r.y == side - 1) {
                r.dy = -r.dy;
                hit = true;
            }
            if (hit && random.range(0,100) < 10)
                trails.disc(r.x, r.y, 3, {255,204,102});
            trails.line(r.x, r.y, r.x+r.dx, r.y+r.dy, r.color);
            r.x += r.dx;
            r.y += r.dy;
        }
    }

    void draw(Frame& f) const {
        f = trails;
        for (const auto& r : rays) f.disc(r.x, r.y, 1, r.color);
    }

    void respond(Frame& f, int age) {
        if (age >= 0 && (lastBurst < 0 || age < lastBurst)) {
            launch[0] = rays[0];
            launch[1] = rays[1];
        }
        lastBurst = age;
        if (age < 0) return;
        const float t = .001f*age, fade = fx::envelope(t);
        const auto bounce = [](float x) {
            return 63.f-std::abs(126*fx::phase(x/126)-63);
        };
        for (int i=0; i<10; ++i) {
            const auto& start = launch[i%2];
            const float a = std::atan2(float(start.dy),float(start.dx))+.82f*(i/2-2)+.18f;
            const float speed = 59+17*fx::random(i+7);
            const float vx = std::cos(a)*speed, vy = std::sin(a)*speed;
            const auto c = hsv(35*i+27*t,.9f,1);
            for (int j=29; j>=0; --j) {
                float tick = t-.009f*j;
                if (tick<0) continue;
                const float x = bounce(start.x+tick*vx), y = bounce(start.y+tick*vy);
                fx::dot(f,x,y,c,fade*(1-j/30.f));
                if (!j) {
                    float edge = std::min({x,y,63-x,63-y});
                    fx::glow(f,x,y,2.25f,c,fade*1.65f);
                    fx::glint(f,x,y,c,fade*fx::unit(1-edge/4));
                }
            }
        }
    }
};

struct Fireplace {
    static constexpr int period = 20;
    struct Spark { int x, y, speed, power; };
    Spark sparks[4]{};
    Random random;
    Color palette[256];
    int fuel[side], target[side], profile[side], wind[64];
    int phase = 0;
    std::uint16_t heat[side][side]{}; // Q8 retains fractional cooling at 64 rows.
    Frame glow;

    Fireplace() {
        const int stop[] = {0,24,64,112,160,208,240,255};
        const Color colors[] = {
            {0,0,0}, {12,0,0}, {100,5,0}, {230,38,0}, {255,110,2},
            {255,190,35}, {255,230,110}, {255,248,170}
        };
        for (int i = 0; i < 7; ++i)
            for (int j = stop[i]; j <= stop[i+1]; ++j)
                palette[j] = mix(colors[i], colors[i+1], float(j-stop[i]) / (stop[i+1]-stop[i]));
        for (int x = 0; x < side; ++x) {
            int distance = std::abs(2*x+1-side)*256/side;
            profile[x] = std::min(255, (256-distance)*4);
            fuel[x] = target[x] = random.range(140,255);
            wind[x] = int(80 * std::sin(x * 6.2831853f / 64));
        }
        for (int i = 0; i < 80; ++i) step();
    }

    void ignite() {
        if ((phase & 15) == 0) {
            int burners[4];
            for (int& v : burners) v = random.range(50,235);
            burners[random.range(0,3)] = 255;
            for (int x = 0; x < side; ++x) {
                int position = x*3*256/(side-1);
                int i = std::min(2, position >> 8);
                int frac = position - i*256;
                target[x] = (burners[i]*(256-frac) + burners[i+1]*frac) >> 8;
            }
        }
        for (int x = 0; x < side; ++x)
            fuel[x] += std::clamp(target[x] - fuel[x], -6, 6);
    }

    void propagate() {
        for (int y = 0; y < side-1; ++y) {
            int flow = wind[(phase+y*3/4) & 63];
            int cooling = (8 + (side-1-y)*10/side) * 64;
            const auto* below = heat[y+1];
            for (int x = 0; x < side; ++x) {
                int l = std::max(0, x-1), r = std::min(side-1, x+1);
                int v = below[flow < 0 ? l : r];
                int rising = (below[x]*(256-std::abs(flow)) + v*std::abs(flow)) >> 8;
                int mixed = (rising*6 + below[l] + below[r]) >> 3;
                int value = std::max(0, mixed - cooling - (255-profile[x])*2);
                heat[y][x] = (heat[y][x] + 3*value) >> 2;
            }
        }
        for (int x = 0; x < side; ++x) {
            int l = std::max(0, x-1), r = std::min(side-1, x+1);
            heat[side-1][x] = ((fuel[l] + 6*fuel[x] + fuel[r]) * profile[x]) >> 3;
        }
    }

    void step() {
        ignite();
        propagate();
        phase = (phase+1) & 63;
        for (int x = 0; x < side; ++x) {
            int l = std::max(0, x-1), r = std::min(side-1, x+1);
            for (int y = 0; y < side; ++y) {
                int a = std::max(0, y-1), b = std::min(side-1, y+1);
                int val = (4*heat[y][x] + heat[y][l] + heat[y][r]
                           + heat[a][x] + heat[b][x]) >> 11;
                auto* p = glow.data.data() + Frame::offset(x,y);
                const Color& c = palette[val];
                p[0] = (p[0]+c.r+1) >> 1;
                p[1] = (p[1]+c.g+1) >> 1;
                p[2] = (p[2]+c.b+1) >> 1;
            }
        }
        bool spawn = random.range(1,24) == 1;
        for (auto& s : sparks) {
            if (s.power > 0) {
                s.y -= s.speed;
                s.power = s.y < 0 ? 0 : s.power - 5;
            }
            if (s.power <= 0 && spawn) {
                s = {random.range(0,side-1), (side-2)*256, random.range(320,640),
                     random.range(170,240)};
                spawn = false;
            }
            if (s.power <= 0) continue;
            for (int part = 0; part < 2; ++part) {
                int frac = s.y & 255;
                int v = (s.power * (part ? frac : 256-frac)) >> 8;
                glow.add(s.x, (s.y >> 8) + part, Color(v, v*3/4, v/4));
            }
        }
    }

    void draw(Frame& f) const { f = glow; }
};

struct Maze {
    static constexpr int period = 20;
    static constexpr int entrance = side + 1;
    static constexpr int exit = (side-2)*side + side-2;
    static constexpr int cellCount = (side/2-1)*(side/2-1);
    Random random;
    std::uint16_t walls[side*side], path[2*cellCount+1];
    int wallCount = 0, length = 0, head = -1, pause = 0, hue = 0;
    Color palette[360];

    Maze() {
        for (int i = 0; i < 360; ++i) palette[i] = hsv(i, 179.f/255, .6f);
    }

    void generate() {
        bool open[side*side]{};
        int stack[cellCount] = {entrance};
        int depth = 1;
        open[entrance] = true;
        while (depth) {
            int p = stack[depth-1];
            // Carving to unvisited cells gives a tree. The stack at first
            // arrival contains the unique route, including every turn.
            if (p == exit-side-1 && !open[exit]) {
                length = 0;
                path[length++] = entrance;
                for (int i = 1; i < depth; ++i) {
                    path[length++] = (stack[i-1] + stack[i])/2;
                    path[length++] = stack[i];
                }
                path[length++] = exit-1;
                path[length++] = exit;
                open[exit-1] = open[exit] = true;
            }
            int x = p%side, y = p/side;
            int choices[4], count = 0;
            if (x < side-3 && !open[p+2]) choices[count++] = p+2;
            if (x > 1 && !open[p-2]) choices[count++] = p-2;
            if (y < side-3 && !open[p+2*side]) choices[count++] = p+2*side;
            if (y > 1 && !open[p-2*side]) choices[count++] = p-2*side;
            if (!count) {
                --depth;
                continue;
            }
            int q = choices[random.range(0,count-1)];
            open[(p+q)/2] = open[q] = true;
            stack[depth++] = q;
        }
        wallCount = 0;
        for (int y = 1; y < side-1; ++y)
            for (int x = 1; x < side-1; ++x)
                if (!open[y*side+x]) walls[wallCount++] = y*side+x;
        head = -1;
        pause = hue = 0;
    }

    void step() {
        if (!length || (pause && --pause == 0)) {
            generate();
            return;
        }
        hue = (hue+1) % 1080;
        if (!pause && ++head == length-1) pause = 500/period;
    }

    void draw(Frame& f) const {
        f.clear();
        for (int i = 0; i < wallCount; ++i) {
            int p = walls[i];
            f.set(p%side, p/side, palette[(i*360/wallCount + hue/3) % 360]);
        }
        f.set(1,1,{0,255,0});
        f.set(side-2, side-2, {0,0,255});
        if (head < 0) return;
        int elapsed = pause ? 500/period-pause : 0;
        for (int i = 1; i <= head && i+elapsed <= 18; ++i) {
            int p = path[head-i];
            f.set(p%side, p/side, Color(190 - 10*(i+elapsed),0,0));
        }
        int x = path[head]%side, y = path[head]/side;
        // A small red halo makes the head visible against the dense walls.
        for (int u = std::max(1,x-2); u <= std::min(side-2,x+2); ++u) {
            for (int v = std::max(1,y-2); v <= std::min(side-2,y+2); ++v) {
                int d = (u-x)*(u-x) + (v-y)*(v-y);
                if (d <= 4) f.add(u, v, Color(200 - d*40,0,0));
            }
        }
        f.set(x,y,{255,0,0});
    }

    void respond(Frame& f, int age) const {
        if (age < 0 || !length) return;
        const float t = age*.001f, fade = fx::envelope(t);
        fx::dim(f,1-.58f*fade);
        const int tip = int(fx::smooth(t/3.45f)*(length-1));
        for (int i=0; i<=tip; ++i) {
            const int p = path[i];
            const float shine = fx::unit(1-std::abs(fx::phase(i*.023f-1.6f*t)-.5f)*8);
            auto c = mix({26,197,245},{255,224,69},shine);
            if (tip-i<15) c = {255,167,23};
            f.add(p%side,p/side,scale(c,fade));
        }
        fx::glint(f,path[tip]%side,path[tip]/side,{255,221,62},fade*1.6f);
        if (tip==length-1) {
            const float r = 36*(t-3.45f);
            for (int i=0;i<3;i++) {
                if (r>9*i) fx::ring(f,62,62,r-9*i,r-9*i,hsv(42+55*i,.83f,1),fade);
            }
        }
    }
};

struct DayCycle {
    int lastSecond = -1;
    Frame sky;

    void render(int second) {
        struct Stop { int hour; Color top, horizon, land; };
        static const Stop stops[] = {
            {0,  {2,3,16},    {13,12,34},   {1,3,5}},
            {5,  {8,7,30},    {42,23,50},   {3,5,9}},
            {6,  {49,29,91},  {239,98,47},  {13,15,18}},
            {8,  {18,87,174}, {127,180,197},{15,35,28}},
            {12, {14,106,204},{114,192,225},{16,43,30}},
            {16, {32,84,167}, {178,166,157},{19,32,26}},
            {18, {61,23,82},  {245,88,37},  {15,13,18}},
            {19, {15,8,38},   {80,30,61},   {5,5,10}},
            {20, {3,4,19},    {19,13,39},   {1,3,5}},
            {24, {2,3,16},    {13,12,34},   {1,3,5}}
        };
        int i = 1;
        while (second >= stops[i].hour*3600) ++i;
        const auto& a = stops[i-1];
        const auto& b = stops[i];
        float t = float(second-a.hour*3600)/((b.hour-a.hour)*3600);
        Color top = mix(a.top, b.top, t);
        Color horizon = mix(a.horizon, b.horizon, t);
        Color land = mix(a.land, b.land, t);

        constexpr int sunrise = 6*3600, sunset = 18*3600, duration = sunset-sunrise;
        bool day = second >= sunrise && second < sunset;
        int elapsed = day ? second-sunrise : (second+86400-sunset) % 86400;
        float progress = float(elapsed)/duration;
        float arc = 4*progress*(1-progress);
        float cx = (side-1)*progress, cy = (side-1)*(218-175*arc)/256;
        int twilight = std::min(elapsed, duration-elapsed);
        float fade = std::min(1.f, twilight/1200.f);
        float warm = std::max(0.f, 1-twilight/7200.f);
        Color body = day ? Color(255,238-85*warm,162-127*warm) : Color(205,221,239);
        Color glow = day ? Color(32,19,5) : Color(5,7,14);
        constexpr float radius = side*26.f/256, edge = 100.f/256;
        constexpr float outer = (radius+edge)*(radius+edge);
        constexpr float inner = (radius-edge)*(radius-edge);
        constexpr float halo = 9*radius*radius;
        auto coverage = [](float d) { return std::clamp((outer-d)/(outer-inner),0.f,1.f); };

        for (int x = 0; x < side; ++x) {
            int ridge = 13*side/16 + std::abs(30*x - 10*(side-1))*4/(9*(side-1));
            float dx = x-cx;
            for (int y = 0; y < side; ++y) {
                if (y >= ridge) {
                    sky.set(x, y, y == ridge ? land : scale(land,180.f/256));
                    continue;
                }
                float dy = y-cy;
                float d = dx*dx + dy*dy;
                float cover = coverage(d);
                if (!day) {
                    float u = dx - .6f*radius, v = dy + .25f*radius;
                    cover = std::max(0.f, cover-coverage(u*u+v*v));
                }
                float light = std::max(0.f,1-d/halo)*fade;
                Color c = mix(top, horizon, float(y)/(side-1));
                c = Color(c.r + glow.r*light, c.g + glow.g*light, c.b + glow.b*light);
                sky.set(x, y, mix(c, body, cover*fade));
            }
        }
        if (day) return;
        static constexpr int stars[][2] = {
            {1,2},{5,1},{10,2},{14,1},{3,5},{8,4},{13,6},{1,8},{6,7},{11,9}
        };
        float night = std::min(1.f, twilight/3600.f);
        for (int j = 0; j < 10; ++j) {
            int x = stars[j][0]*(side-1)/15;
            int y = stars[j][1]*(side-1)/15;
            if ((x-cx)*(x-cx) + (y-cy)*(y-cy) < outer) continue;
            int twinkle = std::abs((second+j*11)%48-24);
            float light = (48+twinkle*3)*night;
            sky.add(x, y, {light,light,light});
        }
    }

    void draw(Frame& f, const std::tm& time, int age) {
        int second = (time.tm_hour*3600 + time.tm_min*60 + time.tm_sec) % 86400;
        if (age>=0)
            second = (second+int(std::lround(86400*fx::smooth(age/5000.f))))%86400;
        if (second != lastSecond) {
            render(second);
            lastSecond = second;
        }
        f = sky;
        if (age<0) return;
        float fade=fx::envelope(age*.001f);
        // A trail of hour markers follows the sun or moon around the
        // same parabola used by the full-day sky.
        float hour=second/3600.f;
        for (int i=0; i<24; ++i) {
            float lag=24*fx::phase((hour-i)/24);
            if (lag>5) continue;
            bool day=i>=6 && i<18;
            float p=((i+6)%12)/12.f;
            float x=63*p, y=63*(218-700*p*(1-p))/256;
            Color c=day?Color(255,186,19):Color(143,201,255);
            fx::glint(f,x,y,c,fade*(1-lag/5));
        }
        float t=age*.001f;
        for (int i=0;i<5;i++){
            float x=72-18.5f*t+4.4f*i,y=32+std::abs(i-2)*3+6*std::sin(t+i*.14f);
            bool day=hour>6 && hour<18;
            for (int j:{-1,1}) {
                float flap=std::sin(12*t+i*.83f);
                for(int k=0;k<=3;k++){
                    int u=int(x+k*j),v=int(y+flap*k*.62f-.6f*std::sin(k));
                    f.set(u,v,mix(f.get(u,v),day?Color(11,14,32):Color(110,135,194),fade));
                }
            }
        }
    }
};

// Keep only the active scene. A fixed simulation clock makes repeated draws
// (e.g. live preview or a paused display) independent of panel refresh rate.
struct Player {
    std::variant<std::monostate, FirePlasma, GameOfLife, MatrixRain, Bounce,
                 Fireplace, Maze, DayCycle> scene;
    std::int64_t tick = -1;

    template<typename S>
    void play(Frame& f, const Input& in) {
        auto target = std::max<std::int64_t>(0, in.ms) / S::period;
        if (in.reset || !std::holds_alternative<S>(scene) || target < tick) {
            scene.emplace<S>();
            tick = -1;
        }
        S& active = std::get<S>(scene);
        // Bound catch-up work if the OS suspends the process.
        tick = std::max(tick, target - 512);
        while (tick < target) {
            active.step();
            ++tick;
        }
        active.draw(f);
        if constexpr (std::is_same_v<S,Bounce> || std::is_same_v<S,Maze>)
            active.respond(f,in.boost_ms);
    }
};

} // namespace

void effects(Frame& f, const Input& in) {
    static Player player;
    if (in.id == "fireplasma") player.play<FirePlasma>(f,in);
    else if (in.id == "gameoflife") player.play<GameOfLife>(f,in);
    else if (in.id == "matrixrain") player.play<MatrixRain>(f,in);
    else if (in.id == "bounce") player.play<Bounce>(f,in);
    else if (in.id == "fireplace") player.play<Fireplace>(f,in);
    else if (in.id == "maze") player.play<Maze>(f,in);
    else if (in.id == "daycycle") {
        if (in.reset || !std::holds_alternative<DayCycle>(player.scene))
            player.scene.emplace<DayCycle>();
        std::get<DayCycle>(player.scene).draw(f, in.local, in.boost_ms);
    } else {
        f.clear();
    }
}

} // namespace cp
