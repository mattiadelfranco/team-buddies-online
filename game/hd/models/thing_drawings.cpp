// thing_drawings.cpp - the port's pictures for the few of the disc's shapes that it has none of its own for (hd/shapes_*.dat): three
// kinds of house, the machines of the space stations, the office towers, the great missiles, a bomber; and for the sides of
// crates. Each is made of plain shapes in colours of ours, and lies where the shape's faces look for it: in units of the disc's
// picture, 64 to a side.
#include "hd_canvas.h"
#include "picture_part.h"
#include <functional>
#include <initializer_list>
#include <string>

using namespace painting;

namespace {

constexpr Rgb DARK = {16, 16, 20};   // openings, glass

// ---------------------------------------------------------------- what they are all drawn with
struct Brush {
    Canvas g;
    using Pts = Canvas::Pts;

    void within(float x0, float y0, float x1, float y1, const std::function<void()>& paint) {   // nothing of it goes beyond the box
        auto& all = g.to.all;
        const size_t from = all.size();
        paint();
        for (size_t i = from; i < all.size(); i++)
            for (int side = 0; side < 4 && !all[i].empty(); side++) {
                auto in = [&](const Dot& d) {
                    return side == 0 ? d.p.x - x0 : side == 1 ? x1 - d.p.x : side == 2 ? d.p.y - y0 : y1 - d.p.y;
                };
                std::vector<Dot> o;
                for (size_t k = 0; k < all[i].size(); k++) {
                    const Dot a = all[i][k], b = all[i][(k + 1) % all[i].size()];
                    const float p = in(a), q = in(b);
                    if (p >= 0) o.push_back(a);
                    if ((p > 0 && q < 0) || (p < 0 && q > 0)) {
                        const float along = p / (p - q);
                        o.push_back({{a.p.x + (b.p.x - a.p.x) * along, a.p.y + (b.p.y - a.p.y) * along}, a.c});
                    }
                }
                all[i].swap(o);
            }
        all.erase(std::remove_if(all.begin() + (std::ptrdiff_t)from, all.end(), [](const std::vector<Dot>& f) { return f.size() < 3; }),
            all.end());
    }
    static Pts oval(float x, float y, float rx, float ry, int n = 20) {
        Pts q;
        for (int k = 0; k < n; k++) {
            const float a = 6.2831853f * ((float)k + 0.5f) / (float)n;
            q.push_back({x + rx * std::cos(a), y + ry * std::sin(a)});
        }
        return q;
    }
    void ringed(float x, float y, float rx, float ry, float line, Rgb c) {
        g.fig(oval(x, y, rx + line, ry + line), INK);
        g.fig(oval(x, y, rx, ry), c);
    }
    void shade(float x0, float x1, float y0, float y1, Rgb a, Rgb b) {
        g.fill(Canvas::box(x0, y0, x1 - x0, y1 - y0), [&](float, float y) { return mix(a, b, (y - y0) / (y1 - y0)); });
    }
    // A figure that may turn inwards, cut in triangles
    void solid(Pts q, Rgb c) {
        float area = 0;
        for (size_t i = 0; i < q.size(); i++) {
            const auto &a = q[i], &b = q[(i + 1) % q.size()];
            area += a[0] * b[1] - a[1] * b[0];
        }
        if (area < 0) std::reverse(q.begin(), q.end());
        auto side = [](const std::array<float, 2>& a, const std::array<float, 2>& b, const std::array<float, 2>& p) {
            return (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]);
        };
        while (q.size() > 3) {
            size_t cut = q.size();
            for (size_t i = 0; i < q.size() && cut == q.size(); i++) {
                const auto &a = q[(i + q.size() - 1) % q.size()], &b = q[i], &d = q[(i + 1) % q.size()];
                if (side(a, b, d) <= 0) continue;
                bool free = true;
                for (const auto& p : q)
                    if (p != a && p != b && p != d && side(a, b, p) >= 0 && side(b, d, p) >= 0 && side(d, a, p) >= 0) free = false;
                if (free) cut = i;
            }
            if (cut == q.size()) break;
            g.fig({q[(cut + q.size() - 1) % q.size()], q[cut], q[(cut + 1) % q.size()]}, c);
            q.erase(q.begin() + (std::ptrdiff_t)cut);
        }
        g.fig(q, c);
    }
    // A line through points, round where it turns
    void stroke(const Pts& q, float w, Rgb c) {
        for (size_t i = 0; i + 1 < q.size(); i++) {
            const float d = std::max(0.001f, std::hypot(q[i + 1][0] - q[i][0], q[i + 1][1] - q[i][1])),
                        nx = (q[i][1] - q[i + 1][1]) / d * w / 2, ny = (q[i + 1][0] - q[i][0]) / d * w / 2;
            g.fig({{q[i][0] + nx, q[i][1] + ny}, {q[i + 1][0] + nx, q[i + 1][1] + ny}, {q[i + 1][0] - nx, q[i + 1][1] - ny},
                      {q[i][0] - nx, q[i][1] - ny}},
                c);
        }
        for (const auto& p : q) g.fig(oval(p[0], p[1], w / 2, w / 2, 12), c);
    }
    void lined(const Pts& q, float w, Rgb c) {   // a filled figure with its line around it
        Pts r = q;
        r.push_back(q[0]);
        stroke(r, 2 * w, INK);
        solid(q, c);
    }
    static Pts gate(float cx, float half, float top, float down) {   // an opening, round above
        Pts q;
        for (int k = 0; k <= 12; k++) {
            const float a = 3.1415927f * (1 + (float)k / 12);
            q.push_back({cx + half * std::cos(a), top + half + half * std::sin(a)});
        }
        q.push_back({cx + half, down});
        q.push_back({cx - half, down});
        return q;
    }
    void stripes(float x0, float x1, float y0, float y1, float period, float wide, float from, Rgb yellow) {   // leaning to the right
        within(x0, y0, x1, y1, [&] {
            g.rect(x0, y0, x1 - x0, y1 - y0, DARK);
            const float h = y1 - y0;
            for (float x = from - 2 * period; x < x1; x += period)
                g.fig({{x, y1}, {x + wide, y1}, {x + wide + h, y0}, {x + h, y0}}, yellow);
        });
    }
    void porthole(float x0, float y0, float x1, float y1, float shift) {   // dark glass with a slanting shine
        g.soft(x0 - 0.8f, y0 - 0.8f, x1 - x0 + 1.6f, y1 - y0 + 1.6f, (y1 - y0) / 2 + 0.6f, INK);
        g.soft(x0, y0, x1 - x0, y1 - y0, (y1 - y0) / 2, DARK);
        constexpr Rgb BLUE = hex(0x8A9ED2), SHINE = hex(0xE2E6F4);
        const float h = y1 - y0;
        within(x0 + 1, y0, x1 - 1, y1, [&] {
            g.fig({{shift - 4, y1}, {shift + 9, y1}, {shift + 9 + h, y0}, {shift - 4 + h, y0}}, BLUE);
            g.fig({{shift + 1.6f, y1}, {shift + 5.4f, y1}, {shift + 5.4f + h, y0}, {shift + 1.6f + h, y0}}, SHINE);
        });
    }
};

// ---------------------------------------------------------------- the farm, the park
struct Houses : Brush {
    void ginger_house() {
        constexpr Rgb CREAM = hex(0xE0E0AE), ICING = hex(0xDAC232), GOLD = hex(0xE0E058), BREAD = hex(0xE0CA82), CRUST = hex(0xA66E3A),
                      CARAMEL = hex(0xC29E5E), CANDY = hex(0xE01E00), SUGARED = hex(0xE0A6A6), DARK_CANDY = hex(0xA20400);
        // the roof: from honey to icing, and from biscuit to burnt sugar
        static const Rgb BANDS[8][2] = {{hex(0xC48A06), hex(0xCAA616)}, {hex(0xCAA616), hex(0xDAC232)}, {hex(0xDAC232), hex(0xE0E058)},
            {hex(0xE0E058), hex(0xE0E0AE)}, {hex(0xD2B470), hex(0xCAAA66)}, {hex(0xC29E5E), hex(0xAE7A44)}, {hex(0xA66E3A), hex(0x925226)},
            {hex(0x8A4824), hex(0x742E14)}};
        for (int k = 0; k < 8; k++) shade(0, 32, (float)k * 4, (float)k * 4 + 4, BANDS[k][0], BANDS[k][1]);
        within(32, 0, 48, 32, [&] {
            g.rect(32, 0, 16, 32, CANDY);
            shade(32, 48, 0, 7, SUGARED, CANDY);
            shade(32, 48, 24, 32, CANDY, DARK_CANDY);
            g.fig(oval(38.5f, 13.5f, 4, 4), CREAM);
            g.rect(36, 16, 4, 2, SUGARED);
        });
        within(48, 0, 64, 32, [&] {
            g.rect(48, 0, 16, 16, CRUST);
            g.fig(oval(56, 8, 7, 7), CRUST);
            g.fig(oval(56, 8, 6, 6), DARK);
            g.rect(48, 16, 16, 8, CRUST);
            g.rect(48, 16.6f, 16, 1.6f, BREAD);
            g.rect(48, 23, 16, 1, CRUST);
            g.rect(48, 24, 16, 8, CARAMEL);
            g.rect(48, 25, 16, 1.6f, CREAM);
            g.rect(55, 24, 2.4f, 8, CRUST);
            g.rect(48, 31, 16, 1, CRUST);
        });
        auto drip = [&](float x, float top, float r, float down) {
            g.fig(gate(x, r + 1, top - r, down), CRUST);
            g.fig(oval(x, down, r + 1, r + 1), CRUST);
        };
        auto drop = [&](float x, float top, float r, float down) {
            g.rect(x - r, top, 2 * r, down - top, GOLD);
            g.fig(oval(x, down, r, r), GOLD);
            g.rect(x - r + 0.8f, top, 2 * r - 1.6f, down - top, CREAM);
            g.fig(oval(x, down, r - 0.8f, r - 0.8f), CREAM);
        };
        within(0, 32, 32, 64, [&] {   // the door: icing runs over it, a mat of it below
            g.rect(0, 32, 32, 32, BREAD);
            g.rect(6.6f, 41, 19, 24, DARK);
            for (float x : {4.4f, 27.6f}) {
                g.rect(x - 3.6f, 44, 7.2f, 21, CRUST);
                for (float y : {46.6f, 52.6f, 58.8f}) g.soft(x - 2.4f, y, 4.8f, 4.9f, 0.6f, BREAD);
            }
            g.fig({{6.4f, 33}, {15.4f, 39}, {14, 44}, {8, 47}}, CRUST);
            g.fig({{25.8f, 33}, {16.8f, 39}, {18, 44}, {24, 47}}, CRUST);
            for (float x : {6.4f, 25.6f}) {
                g.fig(oval(x, 42.8f, 3.4f, 3.4f), CRUST);
                g.fig(oval(x, 42.8f, 2.5f, 2.5f), BREAD);
            }
            for (float x : {9.4f, 22.6f}) g.fig(oval(x, 40.4f, 0.9f, 0.9f, 10), BREAD);
            solid({{7, 32}, {25, 32}, {24.6f, 35}, {19, 39.4f}, {19.6f, 47}, {12.4f, 47}, {13, 39.4f}, {7.4f, 35}}, CRUST);
            g.fig(oval(16, 47.8f, 4.2f, 4.6f), CRUST);
            for (float x : {3.4f, 28.6f}) {
                drip(x, 30, 3, 36.4f);
                drop(x, 30, 3, 36.4f);
            }
            solid({{7.2f, 31}, {24.8f, 31}, {23.8f, 34.4f}, {18.4f, 38.8f}, {18.8f, 46}, {13.2f, 46}, {13.6f, 38.8f}, {8.2f, 34.4f}}, GOLD);
            g.fig(oval(16, 47.6f, 3.5f, 3.9f), GOLD);
            solid({{8.4f, 31}, {23.6f, 31}, {22.8f, 34}, {17.5f, 38.2f}, {17.8f, 46}, {14.2f, 46}, {14.5f, 38.2f}, {9.2f, 34}}, CREAM);
            g.fig(oval(16, 47.4f, 2.6f, 3), CREAM);
            g.fig({{16, 57.6f}, {21.6f, 65}, {10.4f, 65}}, CRUST);
            g.fig({{16, 59}, {20.4f, 65}, {11.6f, 65}}, GOLD);
            g.fig({{16, 60.6f}, {19, 65}, {13, 65}}, CREAM);
        });
        within(32, 32, 64, 64, [&] {
            g.rect(32, 32, 32, 32, BREAD);
            shade(32, 64, 36, 47, CRUST, BREAD);
            static const float RUN[][3] = {{37.4f, 3.2f, 41.4f}, {44.6f, 2.6f, 34}, {52.4f, 3.2f, 36}, {60.4f, 2.8f, 33.4f}};
            g.rect(32, 31, 32, 3.8f, CRUST);
            for (const auto& r : RUN) drip(r[0], 32, r[1], r[2]);
            for (const auto& r : RUN) drop(r[0], 30, r[1], r[2]);
            g.rect(32, 31, 32, 1.8f, ICING);
            static const float CHIP[][3] = {{42.4f, 55.4f, 3.4f}, {35.4f, 59.4f, 2.4f}, {36.4f, 53.4f, 1.3f}, {59.4f, 51.4f, 3.3f},
                {54.4f, 56.4f, 1.3f}, {60.4f, 58.4f, 2.4f}};
            for (const auto& c : CHIP) g.fig(oval(c[0], c[1], c[2], c[2]), CRUST);
        });
    }

    void scientist() {   // a SHIRT COAT, a frown, a RED tie, a badge with a two
        constexpr Rgb COAT = hex(0xC4C4C4), SHIRT = hex(0xE0E0E0), BLUE = hex(0x006EE0), HOOD = hex(0x424242), SEAM = hex(0x6E6E6E),
                      RED = hex(0xE00000), YELLOW = hex(0xE0E000), BRASS = hex(0x924800);
        g.rect(0, 0, 32, 32, SHIRT);
        g.rect(0, 0, 4, 4, BLUE);
        g.rect(32, 0, 32, 32, BLUE);
        g.rect(0, 32, 64, 1, SHIRT);
        g.rect(0, 33, 64, 9, HOOD);
        g.rect(0, 42, 64, 1.2f, INK);
        g.rect(0, 43.2f, 64, 2, SHIRT);
        g.rect(0, 45, 64, 1.4f, SEAM);
        g.rect(0, 46.4f, 64, 18, COAT);
        g.rect(0, 62.6f, 64, 1.4f, SEAM);
        lined({{20.6f, 43.8f}, {20, 46.4f}, {23, 48}, {30, 52.6f}, {32.4f, 52.4f}, {42.4f, 47.4f}, {43.6f, 45.4f}, {41.4f, 43}, {32, 41}},
            0.6f, SHIRT);
        solid({{18.6f, 32}, {44.6f, 32}, {40.6f, 34}, {40, 37.6f}, {41, 40.4f}, {43.6f, 42.6f}, {37.4f, 43}, {25.4f, 43}, {19.6f, 42.6f},
                  {22, 40.4f}, {23, 37.6f}, {22.4f, 34}},
            SHIRT);
        for (float k : {-1.f, 1.f}) {   // brows down to the middle, eyes under them
            const float x = 32;
            solid({{x + k * 7.6f, 33}, {x + k * 1.2f, 33}, {x + k * 1.2f, 35}, {x + k * 6.4f, 34.6f}}, DARK);
            g.fig(oval(x + k * 2.9f, 37.8f, 1.7f, 3), DARK);
            g.fig(oval(x + k * 4.3f, 36.9f, 1.1f, 0.9f, 12), SHIRT);
        }
        g.fig({{25, 43}, {38.2f, 43}, {31.8f, 50.2f}}, RED);
        g.rect(31.2f, 52, 1.6f, 12, SEAM);
        g.rect(20.8f, 47, 7.4f, 9, INK);
        g.rect(21.8f, 48, 5.4f, 7, YELLOW);
        stroke({{23.2f, 49.6f}, {25.6f, 49.6f}, {25.6f, 51.4f}, {23.4f, 51.4f}, {23.4f, 53.4f}, {25.8f, 53.4f}}, 1.1f, RED);
        for (float y : {54.f, 59.f}) {
            g.fig(oval(34, y, 2, 2, 12), BRASS);
            g.fig(oval(34, y, 1.3f, 1.3f, 12), BRASS);
        }
    }

    void hangar() {   // a shutter, black and yellow stripes, plates
        constexpr Rgb WALL = hex(0x4182E0), SEAM = hex(0x2C64AE), YELLOW = hex(0xE0E000), STEEL = hex(0x8A8A8A),
                      WHITE_METAL = hex(0xE0E0E0), SLOT = hex(0x1E4274);
        within(0, 0, 6, 64, [&] {
            for (float y = -11.4f; y < 64; y += 17) {
                g.rect(0, y, 6, 17, STEEL);
                g.rect(0, y + 7, 6, 3.6f, by(STEEL, 0.75f));
                g.rect(0, y + 14.6f, 6, 4.2f, WHITE_METAL);
                g.rect(0, y + 8.6f, 6, 1.7f, INK);
            }
        });
        within(6, 0, 16, 64, [&] {
            g.rect(6, 0, 10, 64, DARK);
            for (float y = -6; y < 76; y += 19) g.fig({{6, y}, {16, y - 9.4f}, {16, y - 0.4f}, {6, y + 9}}, YELLOW);
        });
        g.rect(16, 0, 24, 64, WALL);
        g.rect(39, 0, 2, 64, SEAM);
        g.rect(40.6f, 0, 3.6f, 64, DARK);
        g.rect(44, 0, 20, 64, WALL);
        g.soft(47.6f, 2.8f, 11.8f, 25.4f, 3.6f, INK);
        g.soft(49.6f, 4.8f, 7.8f, 21.4f, 2, SLOT);
        g.rect(52.4f, 48.2f, 11.6f, 9.6f, INK);
        g.rect(53.4f, 49.2f, 10.6f, 7.6f, WHITE_METAL);
    }

    void biplane() {
        constexpr Rgb WHITE_CHECK = hex(0xE0E0E0), BLACK_CHECK = hex(0x1E1E1E), YELLOW = hex(0xE0E000), GOLD = hex(0xC2AE00),
                      GREEN = hex(0x1E661E), LIGHT_GREEN = hex(0x008A00), RUST = hex(0x924800), RED = hex(0xE00000);
        g.rect(0, 0, 64, 64, DARK);
        g.rect(0, 0, 4, 4, LIGHT_GREEN);
        for (int k = 0; k < 16; k++)
            g.rect(32 + 8 * (float)(k & 3), 8 * (float)(k >> 2), 8, 8, (k ^ k >> 2) & 1 ? BLACK_CHECK : WHITE_CHECK);
        within(0, 32, 64, 42, [&] {   // a row of WHITE_CHECK
            solid({{12, 42}, {15, 38}, {16, 36.2f}, {18, 36.2f}, {20, 40.4f}, {21.6f, 40.4f}, {23, 37.4f}, {24.6f, 40.6f}, {29, 40.6f},
                      {31.4f, 37}, {33.4f, 40.6f}, {38, 40.6f}, {40, 37.4f}, {41.6f, 40.4f}, {43.4f, 40.4f}, {45, 36.2f}, {47, 36.2f},
                      {48.4f, 41}, {49.6f, 42}},
                WHITE_CHECK);
            g.fig({{20.4f, 32}, {42.8f, 32}, {41, 34.8f}, {22.2f, 34.8f}}, WHITE_CHECK);
            g.fig({{23.6f, 31}, {39.6f, 31}, {37, 33.4f}, {26, 33.4f}}, DARK);
            for (float x : {26.6f, 35.6f}) g.fig(oval(x, 36.6f, 0.9f, 0.9f, 10), WHITE_CHECK);
        });
        g.rect(0, 42, 64, 4, GOLD);
        g.rect(0, 43, 64, 2, YELLOW);
        g.rect(0, 45.4f, 64, 0.8f, INK);
        g.rect(0, 46, 64, 7, GREEN);
        g.rect(0, 53, 64, 1, by(GREEN, 0.5f));
        for (int k = 0; k < 2; k++) {
            const float x = 16.4f + 4 * (float)k, y = 43.6f + (float)k;
            g.rect(x, y, 4.4f, 15.4f, RUST);
            g.rect(x + 0.7f, y + 0.4f, 3, 14.2f, YELLOW);
            g.rect(x + 0.7f, y + 7.4f, 3, 1.8f, RED);
            g.rect(x + 0.7f, y + 10.4f, 3, 1.8f, RED);
        }
    }
};

// ---------------------------------------------------------------- machines of the space stations
struct Machines : Brush {
    void reactor() {   // the bolt of lightning, a mast, a panel
        constexpr Rgb PLATE = hex(0xE0E0E0), YELLOW = hex(0xE0DA00), STEEL = hex(0x667CAE), PALE_STEEL = hex(0x8A9ED2),
                      DARK_STEEL = hex(0x344866), NIGHT = hex(0x1E2C42), GREEN = hex(0x6ECA9E), DARK_GREEN = hex(0x5EAE8A);
        g.rect(0, 0, 64, 32, PLATE);
        g.fig(oval(16, 16.4f, 11.6f, 11.6f, 32), INK);
        solid({{19, 6.6f}, {8, 17.8f}, {17.4f, 17.8f}, {14, 26.4f}, {25.4f, 15}, {16, 15}}, YELLOW);
        within(32, 0, 64, 32, [&] {
            g.fig({{44.8f, 1}, {51.2f, 1}, {61, 32.4f}, {35, 32.4f}}, INK);
            g.rect(47, 2.6f, 2, 30, STEEL);
            static const float BAR[][3] = {{8, 3.6f, 2.6f}, {15.4f, 6.4f, 2.8f}, {22.4f, 8.6f, 2.8f}, {29.4f, 10.8f, 2.8f}};
            for (const auto& b : BAR) {
                g.soft(48 - b[1], b[0], 2 * b[1], b[2], 1.2f, PALE_STEEL);
                g.rect(48 - b[1] + 1, b[0] + 0.5f, 2 * b[1] - 2, 0.9f, STEEL);
                g.rect(47, b[0] + 0.5f, 2, 1, PLATE);
            }
            g.fig({{56, -1}, {65, -1}, {65, 23}, {63, 23}, {60, 11}}, NIGHT);
        });
        g.rect(0, 32, 64, 9, INK);
        g.rect(0, 32, 64, 7.6f, GREEN);
        g.rect(0, 32.8f, 64, 1.2f, PLATE);
        for (float x = 4; x < 64; x += 8) {
            ringed(x, 37, 1.5f, 1.6f, 0.6f, DARK_GREEN);
            g.fig(oval(x - 0.4f, 36.5f, 0.6f, 0.6f, 8), PLATE);
        }
        for (int side = 0; side < 2; side++) {
            const float a = side ? 48.6f : 0, b = side ? 64 : 16;
            g.rect(a, 40.6f, b - a, 7.6f, INK);
            g.rect(a, 41.2f, b - a, 6.2f, DARK_STEEL);
            g.rect(a, 41.2f, b - a, 1.3f, PLATE);
            g.rect(side ? 51.8f : 0, 48.2f, 12.2f, 16, INK);
            g.rect(side ? 52.6f : 0, 49, 11.4f, 15, STEEL);
            g.rect(side ? 52.6f : 0, 49.6f, 11.4f, 1.3f, PLATE);
            for (float x : {side ? 53.f : 4.f, side ? 60.f : 11.f}) { ringed(x, 45, 1.3f, 1.3f, 0.6f, STEEL); }
            for (float y : {54.8f, 61.f}) ringed(side ? 56 : 8, y, 1.4f, 1.4f, 0.6f, STEEL);
        }
        g.fig({{17, 40.6f}, {47, 40.6f}, {48.4f, 46}, {51.4f, 48}, {51.4f, 57}, {12.6f, 57}, {12.6f, 48}, {15.6f, 46}}, INK);
        g.fig({{18, 41.6f}, {46, 41.6f}, {47.4f, 46.6f}, {50.4f, 48.6f}, {50.4f, 56.6f}, {13.6f, 56.6f}, {13.6f, 48.6f}, {16.6f, 46.6f}},
            GREEN);
        g.soft(18.8f, 43.8f, 26.4f, 10.6f, 5, PLATE);
        g.soft(20.4f, 52.6f, 23.2f, 1.2f, 0.5f, PLATE);
        porthole(20, 45, 44.4f, 51.8f, 25);
        stripes(13, 51, 57, 64, 9, 3.6f, 14, YELLOW);
    }

    void nuclear() {   // the sign of radiation, bolts on PLATE, a panel
        constexpr Rgb PLATE = hex(0xE0E0E0), YELLOW = hex(0xE0DA00), STEEL = hex(0x667CAE), PALE_STEEL = hex(0x8A9ED2),
                      SHADED_STEEL = hex(0x505E8A), RIVET = hex(0xA6A6A6), GREEN = hex(0x5EAE8A), PALE_GREEN = hex(0x6ECA9E);
        g.rect(0, 0, 64, 32, PLATE);
        g.rect(0, 0, 64, 1.2f, INK);
        g.rect(0, 30.4f, 64, 1.6f, INK);
        g.fig(oval(16, 16, 15, 15, 32), INK);
        g.fig(oval(16, 16, 4, 4, 20), YELLOW);
        for (float a : {-1.5707963f, 0.5235988f, 2.6179939f}) {
            Pts q;
            for (int k = 0; k <= 6; k++) {
                const float t = a + 1.0471976f * ((float)k / 6 - 0.5f);
                q.push_back({16 + 13 * std::cos(t), 16 + 13 * std::sin(t)});
            }
            for (int k = 6; k >= 0; k--) {
                const float t = a + 1.0471976f * ((float)k / 6 - 0.5f);
                q.push_back({16 + 5.6f * std::cos(t), 16 + 5.6f * std::sin(t)});
            }
            solid(q, YELLOW);
        }
        for (float x : {40.f, 56.f})
            for (float y : {5.f, 16.f, 27.f}) {
                ringed(x, y, 2, 2, 0.9f, STEEL);
                g.fig(oval(x - 0.6f, y - 0.7f, 0.8f, 0.8f, 10), PLATE);
            }
        g.rect(0, 32, 64, 32, STEEL);
        g.rect(0, 32, 64, 0.8f, INK);
        g.rect(0, 33, 64, 1.2f, PALE_STEEL);
        g.rect(7, 32.6f, 50, 32, INK);
        g.rect(8, 32.6f, 48, 7, PALE_STEEL);
        g.rect(8, 38.6f, 48, 1.2f, by(SHADED_STEEL, 0.8f));
        g.rect(8, 40.8f, 48, 17.6f, GREEN);
        for (float x : {14.f, 23.f, 32.f, 41.f, 50.f}) ringed(x, 36, 1.4f, 1.4f, 0.6f, RIVET);
        for (float x : {3.f, 61.f})
            for (float y : {38.f, 49.f, 60.f}) ringed(x, y, 1.4f, 1.4f, 0.6f, RIVET);
        g.rect(31.4f, 40.8f, 1.3f, 17.6f, by(GREEN, 0.5f));
        g.rect(8, 48, 48, 1, by(GREEN, 0.5f));
        g.soft(10.4f, 43.6f, 43.2f, 10.8f, 5.2f, PALE_GREEN);
        g.soft(12.4f, 52.7f, 39.2f, 1.2f, 0.5f, PLATE);
        porthole(12, 45, 52, 52, 30);
        stripes(8, 56, 59, 64, 9, 4, 8, YELLOW);
    }
};

// ---------------------------------------------------------------- the office towers: mouldings, panes with a slanting shine, a gate
struct Tower : Brush {
    static constexpr Rgb YELLOW = hex(0xE0E000), GOLD = hex(0xC49E0E), OCHRE = hex(0xB68A16), BROWN = hex(0x824800),
                         PLASTER = hex(0xE0E0E0), NIGHT = hex(0x1E2C42), DARK_BLUE = hex(0x344266), BLUE = hex(0x42508A),
                         BRIGHT_BLUE = hex(0x505EB6), LIGHT_BLUE = hex(0x6E74BC), PALE_BLUE = hex(0x8A92CA), MIST = hex(0xAEAED2),
                         SKY = hex(0xD2D2E0);
    struct Moulding {
        Rgb edge, body, light;
    };
    static constexpr Moulding MOULDING = {BLUE, MIST, PLASTER}, IN_SHADE = {DARK_BLUE, DARK_BLUE, DARK_BLUE};

    void roll(float y0, float y1, const Moulding& its) {   // a round one, light along its middle
        const float high = y1 - y0;
        g.rect(0, y0, 64, high, INK);
        g.rect(0, y0 + 0.7f, 64, high - 1.4f, its.edge);
        g.rect(0, y0 + high * 0.2f, 64, high * 0.6f, its.body);
        g.rect(0, y0 + high * 0.34f, 64, high * 0.32f, its.light);
    }

    void pane(float y) {
        g.rect(0, y, 64, 32, INK);
        g.rect(1, y + 0.8f, 62, 30.4f, LIGHT_BLUE);
        g.rect(2.8f, y + 4.6f, 58.4f, 25.6f, DARK_BLUE);
        g.rect(3.4f, y + 1.8f, 57.2f, 1.2f, PLASTER);
        auto band = [&](float a, float b, Rgb c) { g.fig({{a, y + 30.2f}, {b, y + 30.2f}, {b + 13, y + 4.6f}, {a + 13, y + 4.6f}}, c); };
        band(16, 33, BRIGHT_BLUE);
        band(19, 31, PALE_BLUE);
        band(21.6f, 28.6f, MIST);
        band(23.8f, 26.4f, SKY);
    }

    void tower_top() {
        g.rect(0, 0, 64, 32, YELLOW);
        g.rect(0, 8.4f, 64, 2.4f, OCHRE);
        roll(10.6f, 21.4f, MOULDING);
        roll(20.8f, 31.8f, MOULDING);
        g.rect(0, 31.2f, 64, 1, INK);
        pane(32);
    }

    void tower_roof() {
        g.rect(0, 0, 64, 64, YELLOW);
        g.soft(4.6f, 4.6f, 54.4f, 54.4f, 5, INK);
        g.soft(5.2f, 5.2f, 53.2f, 53.2f, 4.5f, PLASTER);
        g.soft(6.4f, 6.4f, 50.8f, 50.8f, 3.6f, BLUE);
        g.soft(7.4f, 7.4f, 48.8f, 48.8f, 2.8f, INK);
        const Rgb tone[] = {SKY, MIST, LIGHT_BLUE, BLUE, DARK_BLUE};
        within(8, 8, 55.6f, 55.6f, [&] {
            for (int k = 0; k < 4; k++) {
                const float a = 16 + 24 * (float)k, b = a + 24;
                g.fill({{a, 0}, {b, 0}, {b - 64, 64}, {a - 64, 64}},
                    [&](float x, float y) { return mix(tone[k], tone[k + 1], x + y > a + 12 ? 1.f : 0.f); });
            }
        });
    }

    void tower_wall() {
        pane(0);
        roll(31.6f, 41.8f, IN_SHADE);
        g.rect(0, 41.4f, 64, 23, INK);
        for (float x : {-2.f, 32.9f}) {
            g.rect(x, 42.4f, x < 0 ? 33.2f : 33, 20.8f, GOLD);
            g.rect(x, 43.6f, x < 0 ? 32.4f : 33, 18.4f, YELLOW);
            g.rect(x < 0 ? 0 : 35, 45, x < 0 ? 29.6f : 29, 1.2f, PLASTER);
            g.rect(x, 62, 33, 1.2f, OCHRE);
        }
    }

    void tower_door() {
        g.rect(0, 0, 64, 64, INK);
        g.soft(0.8f, 0.8f, 62.4f, 9.4f, 3.4f, LIGHT_BLUE);
        g.soft(1.8f, 2.4f, 60.4f, 6.2f, 2.6f, MIST);
        g.soft(2.8f, 3.8f, 58.4f, 3.4f, 1.4f, PLASTER);
        g.rect(9, 11, 46, 54, OCHRE);
        g.rect(11.4f, 14, 41.2f, 51, YELLOW);
        for (float x : {0.f, 54.6f}) {
            g.rect(x, 11, 9.4f, 54, INK);
            g.rect(x, 11.8f, 8.8f, 54, GOLD);
            g.rect(x + (x > 0 ? 1.2f : 0.8f), 12.6f, 6.6f, 54, YELLOW);
            g.rect(x + (x > 0 ? 4.4f : 4), 13, 1.2f, 49, PLASTER);
        }
        g.rect(9, 11, 0.8f, 54, BROWN);
        g.rect(54.2f, 11, 0.8f, 54, BROWN);
        g.fig(gate(32, 17.4f, 14.6f, 60), BROWN);
        g.fig(gate(32, 16.6f, 15.4f, 60), INK);
        g.fig(gate(32, 16, 16, 60), NIGHT);
        g.fig({{19, 48}, {45, 48}, {46, 51.2f}, {18, 51.2f}}, DARK_BLUE);
        g.fig({{18, 51}, {46, 51}, {47, 54.2f}, {17, 54.2f}}, BRIGHT_BLUE);
        g.fig({{17, 54}, {47, 54}, {47.4f, 57}, {16.6f, 57}}, PALE_BLUE);
        g.soft(9.6f, 56.4f, 44.8f, 14, 4, INK);
        g.soft(10.6f, 57.2f, 42.8f, 14, 3.4f, MIST);
        g.rect(14.6f, 58.8f, 34.8f, 2, PLASTER);
    }

    // Their four pictures make one of twice the size, and some faces go across two
    void all_four() {
        const auto quarter = [&](float across, float down, const std::function<void()>& paint) {
            const size_t from = g.to.all.size();
            within(0, 0, 64, 64, paint);
            for (size_t i = from; i < g.to.all.size(); i++)
                for (Dot& dot : g.to.all[i]) dot.p = {(dot.p.x + across) / 2, (dot.p.y + down) / 2};
        };
        quarter(0, 0, [&] { tower_top(); });
        quarter(64, 0, [&] { tower_roof(); });
        quarter(0, 64, [&] { tower_wall(); });
        quarter(64, 64, [&] { tower_door(); });
    }
};

// ---------------------------------------------------------------- what flies
// One picture for all the missiles, in the colours of what fires them (shot_type::palettes_on)
struct MissilePaint {
    Rgb hull, band;
};
constexpr MissilePaint MISSILES[] = {{hex(0xE0E000), hex(0xE00000)}, {hex(0x585858), hex(0x0000E0)}, {hex(0xE0E0E0), hex(0x7CDAE0)},
    {hex(0xE0E000), hex(0xE000E0)}, {hex(0xE0E000), hex(0x50007C)}, {hex(0xE0E000), hex(0x6E0000)}};

struct Flying : Brush {
    // an arrow: its tip, the way it points (a step of 1), how far back its head and its shaft go
    void pointer(float x, float y, float dx, float dy, float back, Rgb line, Rgb c) {
        const float HEAD = 5.6f, HEAD_HALF = 5.4f, SHAFT_HALF = 2.5f, LINE = 1.1f;
        auto from_tip = [&](float along, float aside) {
            return std::array<float, 2>{x - dx * along - dy * aside, y - dy * along + dx * aside};
        };
        const Pts shape = {from_tip(0, 0), from_tip(HEAD, HEAD_HALF), from_tip(HEAD, SHAFT_HALF), from_tip(back, SHAFT_HALF),
            from_tip(back, -SHAFT_HALF), from_tip(HEAD, -SHAFT_HALF), from_tip(HEAD, -HEAD_HALF)};
        Pts around = shape;
        around.push_back(shape[0]);
        stroke(around, 2 * LINE, line);
        g.fig({shape[0], shape[1], shape[6]}, c);
        g.fig({shape[2], shape[3], shape[4], shape[5]}, c);
    }

    // The four sides of a missile: two of the hull's colour and two of the band's, an arrow on two of them, the dark mouth, the
    // ringed end; along the left the fins' white edges, below at the right the flame and the steel tube.
    void missile(const MissilePaint& its) {
        constexpr Rgb WHITE_METAL = hex(0xE0E0E0), DARK_METAL = hex(0x2C2C2C), FLAME = hex(0xE0A600);
        const float LEFT = 5, MIDDLE = 31, HIGH = 29, LOW = 33, END = 55;
        g.rect(0, 0, MIDDLE, HIGH, its.hull);
        g.rect(0, HIGH, MIDDLE, LOW - HIGH, INK);
        g.rect(0, LOW, MIDDLE, 64 - LOW, its.band);
        g.rect(MIDDLE, 0, 64 - MIDDLE, HIGH, its.band);
        g.rect(MIDDLE, HIGH, 64 - MIDDLE, END - HIGH, its.hull);
        for (float tip : {6.2f, 41.2f}) pointer(17.5f, tip, 0, -1, 13, INK, WHITE_METAL);

        g.rect(0, 5, LEFT, 24, INK);
        g.rect(0, 6.4f, LEFT, 21.6f, WHITE_METAL);
        g.rect(0, LOW - 1, LEFT, 27, INK);
        g.rect(0, LOW, LEFT, 24.6f, WHITE_METAL);

        g.disc(48, 14, 8.2f, DARK);
        ringed(48, 42, 7.1f, 7.1f, 1.1f, INK);
        g.disc(48, 42, 5.2f, WHITE_METAL);
        g.disc(48, 42, 3.1f, DARK);

        g.rect(MIDDLE, END, 9, 64 - END, FLAME);
        g.disc(35.5f, 59.5f, 2.6f, WHITE_METAL);
        g.rect(40, END, 8, 64 - END, DARK);
        shade(48, 64, END, 59.5f, DARK_METAL, WHITE_METAL);
        shade(48, 64, 59.5f, 64, WHITE_METAL, DARK_METAL);
    }

    // The stealth bomber's metal: dark plates with a slanting shine, a round mouth, a line of screws between two gaps, two vents.
    void stealth_bomber() {
        constexpr Rgb PLATE = hex(0x2C2C42), SHINE = hex(0x9ECACA), HALF_SHINE = hex(0x5E7482), GAP = hex(0x161E2C), VENT = hex(0x48586E);
        struct Shine {
            float u0, v0, u1, v1, middle;
        };                                  // where, and how far along the slope (x + y) it is the brightest
        const float HALF = 11, SHARP = 3;   // of a SHINE: from its middle to the PLATE, and to its half tone
        g.rect(0, 0, 64, 64, PLATE);
        for (const Shine& s : {Shine{0, 0, 44, 32, 25}, Shine{0, 32, 32, 64, 77}, Shine{34, 21, 44, 64, 75}, Shine{46, 32, 64, 64, 106}})
            within(s.u0, s.v0, s.u1, s.v1, [&] {
                auto part = [&](float from, float to, Rgb a, Rgb b) {
                    g.fill({{from, 0}, {to, 0}, {to - 64, 64}, {from - 64, 64}},
                        [&](float x, float y) { return mix(a, b, (x + y - from) / (to - from)); });
                };
                part(s.middle - HALF, s.middle - SHARP, PLATE, HALF_SHINE);
                part(s.middle - SHARP, s.middle, HALF_SHINE, SHINE);
                part(s.middle, s.middle + SHARP, SHINE, HALF_SHINE);
                part(s.middle + SHARP, s.middle + HALF, HALF_SHINE, PLATE);
            });

        g.disc(12, 12, 9.4f, INK);
        const float GAP_WIDE = 1.8f, SCREWS = 38.5f, SCREW = 2.5f, APART = 8;
        g.rect(32, 21, GAP_WIDE, 43, GAP);
        g.rect(43.4f, 34, GAP_WIDE, 30, INK);
        g.rect(44, 0, 1, 20, GAP);
        for (float y = 23.5f; y < 56; y += APART) {
            g.disc(SCREWS, y, SCREW, GAP);
            g.disc(SCREWS, y, SCREW - 0.7f, HALF_SHINE);
            g.rect(SCREWS - 0.4f, y - 1.8f, 0.8f, 3.6f, GAP);
            g.disc(SCREWS - 1.1f, y - 0.9f, 0.6f, SHINE);
        }

        lined({{26, 4.8f}, {43, 4.8f}, {34.5f, 13.2f}}, 1.4f, VENT);
        g.fig({{35.6f, 4.8f}, {43, 4.8f}, {34.5f, 13.2f}}, HALF_SHINE);
        g.rect(34, 6, 0.9f, 5, INK);
        g.rect(50, 2, 8, 9.4f, INK);
        g.fill(Canvas::box(51.2f, 3.2f, 5.6f, 7.4f), [&](float x, float y) { return mix(VENT, SHINE, (x - 51.2f + y - 3.2f) / 13); });
        lined({{47.4f, 12}, {60.6f, 12}, {54, 17.6f}}, 1.4f, VENT);
        g.fig({{55, 12}, {60.6f, 12}, {54, 17.6f}}, HALF_SHINE);
    }
};

// ---------------------------------------------------------------- the crates
struct CratePaint {
    Rgb frame, dark, panel;
};
constexpr CratePaint CRATES[] = {   // by its picture's row of colours: red, black and blue, and the same three of the space stations
    {{206, 44, 34}, {120, 24, 24}, {238, 186, 30}}, {{74, 76, 84}, {30, 31, 36}, {238, 186, 30}},
    {{36, 96, 190}, {16, 46, 110}, {120, 190, 240}}, {{27, 50, 84}, {12, 23, 44}, {206, 44, 34}},
    {{27, 50, 84}, {12, 23, 44}, {74, 76, 84}}, {{27, 50, 84}, {12, 23, 44}, {36, 96, 190}}};

void paint_crate(Canvas g, const CratePaint& its) {
    g.rect(0, 0, 64, 64, its.frame);
    g.rect(13.5f, 13.5f, 37, 37, its.dark);
    g.rect(17, 17, 33.5f, 33.5f, its.panel);
    g.frame(13.5f, 13.5f, 37, 37, 1.75f, INK);
    g.frame(0, 0, 64, 64, 1.5f, INK);
}

// ---------------------------------------------------------------- which one a face shows
struct ThingDrawing {
    const char* picture;                               // the disc's, by its name
    u32 size;                                          // of that, across and down
    void (*paint)(Drawing& to, u32 row);               // row: which of the picture's rows of colours the thing has
    u32 rows;                                          // that look different
    int plain_below;                                   // a face that shows no more units than that each way is of one colour
    bool is_of_the_map;                                // it takes the colours of the surroundings
};
constexpr int ANY_LINE = 0, FEW = 2, SOME = 8;
const ThingDrawing THINGS[] = {
    {"UNICRATE", 64, [](Drawing& to, u32 row) { paint_crate({to, 0, 0}, CRATES[row]); }, (u32)std::size(CRATES), ANY_LINE, false},
    {"MUFFIN", 64, [](Drawing& to, u32) { Houses{{{to, 0, 0}}}.ginger_house(); }, 1, SOME, true},
    {"SCIENT", 64, [](Drawing& to, u32) { Houses{{{to, 0, 0}}}.scientist(); }, 1, SOME, true},
    {"HANGAR", 64, [](Drawing& to, u32) { Houses{{{to, 0, 0}}}.hangar(); }, 1, SOME, true},
    {"RONGBROS", 64, [](Drawing& to, u32) { Houses{{{to, 0, 0}}}.biplane(); }, 1, FEW, true},
    {"GENERATE", 64, [](Drawing& to, u32) { Machines{{{to, 0, 0}}}.reactor(); }, 1, SOME, true},
    {"PROTECT", 64, [](Drawing& to, u32) { Machines{{{to, 0, 0}}}.nuclear(); }, 1, SOME, true},
    {"TOW01", 128, [](Drawing& to, u32) { Tower{{{to, 0, 0}}}.all_four(); }, 1, SOME, true},
    {"PROJECT", 64, [](Drawing& to, u32 row) { Flying{{{to, 0, 0}}}.missile(MISSILES[row]); }, (u32)std::size(MISSILES), FEW, false},
    {"STEALTHD", 64, [](Drawing& to, u32) { Flying{{{to, 0, 0}}}.stealth_bomber(); }, 1, FEW, false},
};

// The colour that a point of the drawing shows
Rgb colour_at(const Drawing& of, Point at) {
    const auto side = [](Point a, Point b, Point c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
    for (size_t i = of.all.size(); i-- > 0;) {
        const std::vector<Dot>& figure = of.all[i];
        for (size_t k = 2; k < figure.size(); k++) {
            const Dot &a = figure[0], &b = figure[k - 1], &c = figure[k];
            const float whole = side(a.p, b.p, c.p);
            if (whole == 0) continue;
            const float of_c = side(a.p, b.p, at) / whole, of_a = side(b.p, c.p, at) / whole, of_b = 1 - of_a - of_c;
            if (of_a < 0 || of_b < 0 || of_c < 0) continue;
            return {a.c.r * of_a + b.c.r * of_b + c.c.r * of_c, a.c.g * of_a + b.c.g * of_b + c.c.g * of_c, a.c.b * of_a + b.c.b * of_b + c.c.b * of_c};
        }
    }
    return WHITE;
}

void tone(Drawing& its) {
    constexpr float SHARE = 0.5f;   // of what the ground gets
    const auto whole = [](float part) { return (u8)std::clamp(part, 0.f, 255.f); };
    for (std::vector<Dot>& figure : its.all)
        for (Dot& dot : figure) {
            u8 r = whole(dot.c.r), g = whole(dot.c.g), b = whole(dot.c.b);
            hd_env_tone(r, g, b, SHARE);
            dot.c = {(float)r, (float)g, (float)b};
        }
}

int number_of(const ThingDrawing& its, u32 row) {
    const bool is_toned = its.is_of_the_map && !hd_ground_virtual();
    const Numbered whole = drawing_named({OF_THING, (int)(&its - THINGS), (int)row, is_toned});
    if (!whole.is_new) return whole.number;
    Drawing& made = drawing(whole.number);
    its.paint(made, row);
    if (is_toned) tone(made);
    made.is_double = its.size > 64;
    return whole.number;
}

int number_of_plain(Rgb colour) {
    const Numbered plain =
        drawing_named({OF_ONE_COLOUR, (int)std::lround(colour.r), (int)std::lround(colour.g), (int)std::lround(colour.b)});
    if (!plain.is_new) return plain.number;
    Drawing& made = drawing(plain.number);
    Canvas{made, 0, 0}.rect(-1, -1, 66, 66, colour);
    made.is_plain = true;
    return plain.number;
}

}   // namespace

int hd_picture_of(const PicturePart& shown) {
    constexpr float WITHIN = 0.25f, LAST = 63.5f;   // a dot begins at its number, and is one wide
    const thing_pictures::Picture& picture = thing_pictures::picture(shown.picture);
    const bool is_inside = shown.left >= 0 && shown.top >= 0 && shown.right < (int)picture.width && shown.bottom < (int)picture.height;
    const auto its = std::find_if(std::begin(THINGS), std::end(THINGS),
        [&](const ThingDrawing& one) { return picture.name == one.picture && picture.width == one.size; });
    if (!is_inside || its == std::end(THINGS)) return -1;
    const u32 row = (shown.colours - picture.first_row) / thing_pictures::NEXT_ROW;
    const int whole = number_of(*its, row < its->rows ? row : 0);
    const int across = shown.right - shown.left, down = shown.bottom - shown.top;
    const bool is_plain = !across || !down || (across <= its->plain_below && down <= its->plain_below);
    if (whole < 0 || !is_plain) return whole;
    const auto middle = [&](int first, int last) { return std::min(hd_picture_place(whole, (float)(first + last) / 2 + WITHIN), LAST); };
    return number_of_plain(colour_at(drawing(whole), {middle(shown.left, shown.right), middle(shown.top, shown.bottom)}));
}
