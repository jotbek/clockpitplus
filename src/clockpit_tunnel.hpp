#pragma once
// Port of Clockpit animations/mod_tunnel.py. Column-major RGB, 64x64.
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace clockpit {

constexpr int size = 64, period = 32000;
constexpr double pi = 3.14159265358979323846;

// Python // and signed >> round toward minus infinity. All divisors are positive.
inline int floor_div(int a, int b) {
    return a / b - (a % b < 0);
}

struct Tunnel {
    struct Point { int x, y; };
    std::array<Point, 33> centers{};
    std::array<int, 129> angles{};
    std::array<std::uint8_t, size * size * 3> frame{};

    Tunnel() {
        for (int i = 0; i <= 128; ++i)
            angles[i] = int(.5 + std::atan(i / 128.0) * 512 / pi);
    }

    void path(int bx, int by, int ax, int ay) {
        for (int i = 0; i <= 32; ++i) {
            const int k = std::max(0, 24 - i);
            const int bend = k * k * (72 - 2 * k), arc = 96 * k * (24 - k);
            centers[i] = {floor_div(bx * bend + ax * arc, 13824),
                          floor_div(by * bend + ay * arc, 13824)};
        }
    }

    void scene(int ms, int boost_ms = 4000) {
        const double angle = ms * (2 * pi / period);
        const double bend = std::sin(4 * angle + .43) * 2.85 + .48 * std::sin(3 * angle);
        const double rise = std::cos(5 * angle) * 1.65 - .34 * bend;
        const double bow = std::sin(6 * angle + .42);
        path(int(bend * 64), int(rise * 64), int(-19 * rise * bow), int(19 * bend * bow));
        double burst = std::clamp((ms - 21500) / 8200.0, 0.0, 1.0);
        burst = burst * burst * (3 - 2 * burst);
        int travel = int(256 * (40.0 * ms / period + 8 * burst));
        const int roll = int(2048.0 * ms / period + 52 * std::sin(6 * angle));
        const int twist = int(12 * std::sin(4 * angle) + 7);
        int gain = 0;
        if (boost_ms < 4000) {
            const double s = boost_ms / 4000.0;
            travel += int(1024 * s * s * (3 - 2 * s));
            gain = int(1020 * s * (1 - s));
        }
        constexpr int edges[] = {6000, 13800, 21600, 30700};
        int stage = 0, strength = 0;
        for (int i = 0; i < 3; ++i) {
            if (edges[i] <= ms && ms < edges[i + 1]) {
                stage = i + 1;
                strength = std::min(ms - edges[i], edges[i + 1] - ms);
            }
        }
        render(travel, roll, twist, gain, stage, std::min(256, strength / 5));
    }

    void render(int travel, int roll, int twist, int gain, int stage, int blend) {
        frame.fill(0);
        for (int x = 0; x < size; ++x) {
            const int px = (2 * x + 1 - size) * (512 / size);
            for (int y = 0; y < size; ++y) {
                const int py = (2 * y + 1 - size) * (512 / size);
                // Intersect the ray with two consecutive wall cross-sections.
                int lo = 0, hi = 32;
                for (int j = 0; j < 5; ++j) {
                    const int mid = (lo + hi) >> 1;
                    const int dx = px - centers[mid].x, dy = py - centers[mid].y;
                    if (dx * dx + dy * dy > mid * mid * 1024) lo = mid;
                    else hi = mid;
                }
                const int lx = px - centers[lo].x, ly = py - centers[lo].y;
                const int hx = px - centers[hi].x, hy = py - centers[hi].y;
                const int d0 = lx * lx + ly * ly - lo * lo * 1024;
                const int d1 = hx * hx + hy * hy - hi * hi * 1024;
                if (d1 > 0 || d0 <= d1) continue;
                const int mix = (d0 * 32) / (d0 - d1);
                const int radius = lo * 32 + mix;
                if (radius < 102) continue;
                const int dx = lx + floor_div((hx - lx) * mix, 32);
                const int dy = ly + floor_div((hy - ly) * mix, 32);
                const int xx = std::abs(dx), yy = std::abs(dy);
                if (xx == 0 && yy == 0) continue;
                int a = xx >= yy ? angles[(yy * 128) / xx] : 256 - angles[(xx * 128) / yy];
                if (dx < 0) a = 512 - a;
                if (dy < 0) a = 1024 - a;

                // Neon grid shared by all four materials.
                const int z = 190464 / radius;
                const int u = a + roll + floor_div(z * twist, 256);
                const int v = z + travel;
                const int edge = std::abs(((u + 64) & 127) - 64);
                const int line = std::abs(((v + 128) & 255) - 128);
                const int fog = std::min(255, ((radius - 102) * 13) >> 3);
                const int rail = (std::max(0, 255 - edge * radius / 25) * fog) >> 8;
                const int rib = (std::max(0, 255 - line * 256 / (16 + z * 31 / radius)) * fog) >> 8;
                const int wall = (fog * (58 - (((v & 255) * 3) >> 4))) >> 8;
                const int spec = (rail * rib) >> 7;
                int r = (wall >> 2) + spec, g = spec, b = wall + rib + rail;
                if ((v + 128) & 512) {
                    r += (rib * 5 >> 2) + (wall >> 1);
                    g += rib >> 3;
                } else {
                    g += (rib * 5 >> 2) + (wall >> 1);
                    r += rib >> 3;
                }
                if ((u + 64) & 128) {
                    r += rail >> 1;
                    g += rail >> 3;
                } else {
                    g += rail >> 1;
                    r += rail >> 3;
                }
                if (stage) {
                    int cr, cg, cb;
                    if (stage == 1) { // helix
                        const int helix = a - roll + ((z * 61) >> 8);
                        const int band = std::abs(((helix + 128) & 255) - 128);
                        const int glow = (std::max(0, 286 - band * radius / 88) * fog) >> 8;
                        const int tip = (glow * rib) >> 8;
                        cr = tip + (rib >> 3);
                        cg = tip + (wall >> 1);
                        cb = wall + (glow >> 1) + (rib * 3 >> 2);
                        if ((helix + 128) & 256) {
                            cr += glow;
                            cg += glow >> 2;
                        } else {
                            cg += glow;
                            cb += glow >> 1;
                        }
                    } else if (stage == 2) { // gates
                        const int side = ((a + roll + 128) & 255) - 128;
                        const int corner = side * side * 7 >> 10;
                        const int gate = ((z * (256 + corner)) >> 8) + travel;
                        const int stripe = std::abs(((gate + 128) & 255) - 128);
                        const int light = (std::max(0, 283 - stripe * 256 / (21 + z * 32 / radius)) * fog) >> 8;
                        const int glint = light * corner >> 7;
                        cr = light + glint + wall;
                        cg = glint + (rail >> 2);
                        cb = (rail >> 1) + wall + glint;
                        if ((gate + 128) & 256) cg += light * 3 >> 2;
                        else cb += light >> 1;
                    } else { // stars
                        const int theta = (a + (roll >> 1)) & 1023;
                        const int slot = theta >> 6;
                        const int phase = (z + travel + slot * 377 + slot * slot * 71) & 1023;
                        const int axis = std::abs((theta & 63) - 32);
                        const int ray = std::max(0, 282 - axis * radius / 36);
                        const int glow = phase > 930 ? (phase - 930) * 4 : std::max(0, 440 - (phase * 3 >> 2));
                        const int star = (((glow * ray) >> 8) * fog) >> 8;
                        const int white = std::max(0, star - 185);
                        cr = white + ((slot & 2) ? star : star >> 2) + (rib >> 3);
                        cg = white + ((slot & 1) ? star : star >> 1) + (rib >> 3);
                        cb = star + (wall >> 1) + (rib >> 1);
                    }
                    r += floor_div((cr - r) * blend, 256);
                    g += floor_div((cg - g) * blend, 256);
                    b += floor_div((cb - b) * blend, 256);
                }
                if (gain) {
                    r += (gain * (rail + rib + wall)) >> 8;
                    g += (gain * (rail + (rib >> 1))) >> 8;
                    b -= (gain * b) >> 9;
                }
                const int pos = (x * size + y) * 3;
                frame[pos] = std::min(r, 255);
                frame[pos + 1] = std::min(g, 255);
                frame[pos + 2] = std::min(b, 255);
            }
        }
    }
};
} // namespace clockpit
