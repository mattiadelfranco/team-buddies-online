// hd_sheets.h - trial of the HD look (TB_HD): the game's pictures of what stands on its maps (trees, houses, signs, statues, machines, bases), drawn
// anew as plain shapes. Each lies where the game's has it (texels of a picture of 64 x 64), in the colour the game has there:
// `at` reads it, so every palette of a picture gets its own. Included by hd_model.cpp, within its Canvas.
struct Sheets {
    Canvas g;
    std::function<Rgb(float, float)> at;
    Rgb ink;       // the lines; white too while what is hit is all white
    using Pts = Canvas::Pts;

    void within(float x0, float y0, float x1, float y1, const std::function<void()>& paint) { // nothing of it goes beyond the box
        auto& all = g.to.all;
        const size_t from = all.size();
        paint();
        for (size_t i = from; i < all.size(); i++)
            for (int side = 0; side < 4 && !all[i].empty(); side++) {
                auto in = [&](const Dot& d) { return side == 0 ? d.p.x - x0 : side == 1 ? x1 - d.p.x : side == 2 ? d.p.y - y0 : y1 - d.p.y; };
                std::vector<Dot> o;
                for (size_t k = 0; k < all[i].size(); k++) {
                    const Dot a = all[i][k], b = all[i][(k + 1) % all[i].size()];
                    const float p = in(a), q = in(b);
                    if (p >= 0) o.push_back(a);
                    if ((p > 0 && q < 0) || (p < 0 && q > 0)) o.push_back({a.p + (b.p - a.p) * (p / (p - q)), a.c});
                }
                all[i].swap(o);
            }
        all.erase(std::remove_if(all.begin() + (std::ptrdiff_t)from, all.end(), [](const std::vector<Dot>& f) { return f.size() < 3; }), all.end());
    }
    static Pts oval(float x, float y, float rx, float ry, int n = 20) {
        Pts q;
        for (int k = 0; k < n; k++) { const float a = 6.2831853f * ((float)k + 0.5f) / (float)n; q.push_back({x + rx * std::cos(a), y + ry * std::sin(a)}); }
        return q;
    }
    void ringed(float x, float y, float rx, float ry, float line, Rgb c) { g.fig(oval(x, y, rx + line, ry + line), ink); g.fig(oval(x, y, rx, ry), c); }
    // a beam or a stone: a black line around it, a paler edge above, a darker one below
    struct Tones { Rgb body, pale, dark; };
    void block(float x0, float y0, float x1, float y1, const Tones& c, float r = 1.1f) {
        const float l = 0.45f;
        g.soft(x0 - l, y0 - l, x1 - x0 + 2 * l, y1 - y0 + 2 * l, r + l, ink);
        const float x = x0 + l, y = y0 + l, w = x1 - x0 - 2 * l, h = y1 - y0 - 2 * l;
        g.soft(x, y, w, h, r, c.dark);
        g.soft(x, y, w, h - 1.1f, r, c.pale);
        g.soft(x, y + 1.2f, w, h - 2.3f, std::min(r, 0.8f), c.body);
    }
    void row(float y0, float y1, const Tones& c, std::initializer_list<float> joints, float x0 = -8, float x1 = 72) { // stones side by side
        float from = x0;
        for (float x : joints) { block(from, y0, x, y1, c); from = x; }
        block(from, y0, x1, y1, c);
    }
    void glass(float x, float y, float w, float h) { g.rect(x, y, w, h, flash() ? ink : Rgb{22, 23, 29}); }
    bool flash() const { return ink.r > 200; }
    void glint(float x, float y, float k, Rgb c) { g.fig({{x, y}, {x + 1.5f, y}, {x + 1.5f + k, y - k}, {x + k, y - k}}, c); } // from below at the left
    void corner(float x, float y, Rgb c) { g.fig({{x - 3, y}, {x, y - 3}, {x, y}}, c); }
    // a window: panes above and below a rail; an upright may go through the upper pane only
    struct Bar { float x; bool through; };
    void window(float x0, float x1, float y, std::initializer_list<Bar> bars, Rgb frame, Rgb shine, bool sash = true) {
        const float rail = y + 6.9f, low = y + 15;
        g.rect(x0 - 0.9f, y - 1, x1 - x0 + 1.8f, low - y + 1.4f, ink);
        if (sash) g.rect(x0, y, x1 - x0, low - y, flash() ? ink : by(frame, 0.45f)); // its sides are dark
        const float in = sash ? 1.1f : 0;
        glass(x0 + in, y, x1 - x0 - 2 * in, rail - 1.6f - y + 0.6f); glass(x0 + in, rail + 1.6f, x1 - x0 - 2 * in, low - 1.8f - rail - 1.6f);
        float from = x0 + in, below = from;
        auto shines = [&](float a, float b, bool top) {
            if (top) corner(b, rail - 1.f, shine);
            else if (b - a > 9) glint((a + b) / 2 - 3.2f, low - 1.8f, 3.4f, shine);
            else corner(b, low - 1.8f, shine);
        };
        auto upto = [&](float x, bool through) { shines(from, x, true); from = x; if (through) { shines(below, x, false); below = x; } };
        if (sash) { for (const Bar& b : bars) upto(b.x - 1.4f, b.through); upto(x1 - in, true); }
        for (const Bar& b : bars) { const float end = b.through ? low : rail; g.rect(b.x - (sash ? 1.4f : 1.9f), y, sash ? 2.8f : 3.8f, end - y, ink); g.rect(b.x - 0.75f, y, 1.5f, end - y, frame); }
        if (sash) { g.rect(x0 - 0.9f, low - 1.9f, x1 - x0 + 1.8f, 2.4f, ink); g.rect(x0 - 0.2f, low - 1.3f, x1 - x0 + 0.4f, 1.6f, frame); }
        g.rect(x0 - 1.5f, rail - 1.5f, x1 - x0 + 3, 2.9f, ink); g.rect(x0 - 0.8f, rail - 0.8f, x1 - x0 + 1.6f, 1.5f, frame);
        if (!sash) { g.rect(x0 - 1.5f, rail - 1.9f, x1 - x0 + 3, 3.8f, ink); g.rect(x0 - 0.8f, rail - 1.2f, x1 - x0 + 1.6f, 2.4f, frame); }
        for (const Bar& b : bars) { const float w = sash ? 1.5f : 2.4f; g.rect(b.x - w / 2, sash ? rail - 2 : y, w, sash ? (b.through ? 4.2f : 2.2f) : low - y, frame); } // one piece with the rail
    }
    void chimney(Rgb wall) { g.rect(48, 0, 16, 16, wall); g.disc(56, 8, 6.9f, ink); g.disc(56, 8, 6, flash() ? ink : Rgb{22, 23, 29}); }

    // ---- houses. Above: a side wall, the chimney's top and stones; below: the front
    void walls(const Tones& log) { row(0.4f, 8.6f, log, {}); row(8.6f, 16.6f, log, {}); row(16.6f, 24.6f, log, {}); }
    void front(const Tones& log, const Tones& stone) { row(32.4f, 40.6f, log, {}); row(40.6f, 48.6f, log, {}); row(48.6f, 56.8f, log, {}); row(56.8f, 64.4f, stone, {}); }
    Pts gate(float cx, float half, float top, float down) { // an opening, round above
        Pts q;
        for (int k = 0; k <= 12; k++) { const float a = 3.1415927f * (1 + (float)k / 12); q.push_back({cx + half * std::cos(a), top + half + half * std::sin(a)}); }
        q.push_back({cx + half, down}); q.push_back({cx - half, down});
        return q;
    }
    void arch(float cx, float down, const Tones& stone, const Tones& key, Rgb inside) { // stones around an opening: two on each side stand, two lean, one closes it
        const float l = 0.45f;
        auto leaning = [&](float a0, float a1, float r0, float r1, float d, Rgb c) {
            Pts q;
            for (int k = 0; k <= 4; k++) { const float a = a0 + d / r1 + (a1 - a0 - 2 * d / r1) * (float)k / 4; q.push_back({cx + (r1 - d) * std::cos(a), 47.4f - (r1 - d) * 1.02f * std::sin(a)}); }
            for (int k = 4; k >= 0; k--) { const float a = a0 + d / r0 + (a1 - a0 - 2 * d / r0) * (float)k / 4; q.push_back({cx + (r0 + d) * std::cos(a), 47.4f - (r0 + d) * 1.02f * std::sin(a)}); }
            g.fig(q, c);
        };
        for (int side = 0; side < 2; side++) {
            const float x = side ? cx + 8.4f : cx - 14.6f;
            for (float y = 46.6f; y < down - 1; y += 6) block(x, y, x + 6.2f, std::min(y + 6, down + 1), stone, 0.9f);
            for (int k = 0; k < 2; k++) {
                const float a = 0.06f + 0.62f * (float)k, a0 = side ? a : 3.1415927f - a - 0.62f;
                leaning(a0, a0 + 0.62f, 8.2f, 14.6f, -l, ink);
                leaning(a0, a0 + 0.62f, 8.2f, 14.6f, l, stone.body);
                leaning(a0 + 0.02f, a0 + 0.60f, 12.6f, 14.6f, l, stone.pale);
            }
        }
        g.fig(gate(cx, 8.4f, 39.6f, 64.5f), ink); g.fig(gate(cx, 7.6f, 40.4f, 64.5f), inside);
        g.fig({{cx - 4.6f, 31.8f}, {cx + 4.6f, 31.8f}, {cx + 2.6f, 41}, {cx - 2.6f, 41}}, ink);
        g.fig({{cx - 3.6f, 32.6f}, {cx + 3.6f, 32.6f}, {cx + 1.8f, 40.1f}, {cx - 1.8f, 40.1f}}, key.body);
        g.fig({{cx - 3.6f, 32.6f}, {cx + 3.6f, 32.6f}, {cx + 3.3f, 34}, {cx - 3.3f, 34}}, key.pale);
    }
    void pillar(float cx, const Tones& c) {
        g.rect(cx - 3.9f, 41, 7.8f, 22, ink); g.rect(cx - 3, 41, 6, 22, c.body); g.rect(cx - 3, 41, 1.3f, 22, c.dark); g.rect(cx + 1.7f, 41, 1.3f, 22, c.dark); g.rect(cx - 0.8f, 41, 1.7f, 22, c.pale);
        g.soft(cx - 5.4f, 39.6f, 10.8f, 3.6f, 0.8f, ink); g.soft(cx - 4.5f, 40.4f, 9, 2, 0.5f, c.pale);
        g.soft(cx - 4.6f, 61.4f, 9.2f, 4, 0.8f, ink); g.soft(cx - 3.8f, 62.2f, 7.6f, 3, 0.5f, c.pale);
    }
    void house_top(const Tones& log, const Tones& stone, std::initializer_list<std::array<float, 2>> windows, bool upright, bool four, Rgb frame, Rgb shine) {
        within(0, 0, 48, 25, [&] {
            walls(log);
            for (const auto& w : windows) {
                if (four) window(w[0], w[1], 9, {{14.f, true}, {24.f, true}, {33.8f, true}}, frame, shine);
                else if (upright) window(w[0], w[1], 9, {{(w[0] + w[1]) / 2 + 0.4f, false}}, frame, shine);
                else window(w[0], w[1], 9, {}, frame, shine);
            }
        });
        within(48, 0, 64, 16, [&] { chimney(stone.body); });
        within(48, 16, 64, 24.4f, [&] { block(48.4f, 16.2f, 72, 24.4f, stone); });
        within(0, 24, 64, 32, [&] { row(24.4f, 32, stone, {56.2f}); });
    }
    void house_1() { // four-pane windows; a door between two pillars
        const Tones log = {at(10, 5), at(10, 1), at(10, 7)}, stone = {at(4, 28), at(4, 25), at(4, 30)};
        const Rgb frame = at(10, 15), shine = at(8, 21);
        house_top(log, stone, {{5, 43}}, false, true, frame, shine);
        within(0, 32, 64, 64, [&] {
            front(log, stone);
            window(41, 58, 41, {{49.6f, true}}, frame, shine);
            const Rgb door = at(13, 50), panel = at(16, 58);
            g.rect(10.6f, 40, 16.8f, 25, ink); g.rect(11.8f, 41, 14.4f, 24, door);
            for (float x : {14.f, 20.f}) { glass(x, 44, 4, 8); g.rect(x, 54, 4, 9.2f, panel); }
            pillar(7.5f, stone); pillar(30.5f, stone);
            block(1.6f, 32.8f, 36.6f, 40, stone);
        });
    }
    void floor(float x0, float x1, Rgb c, Rgb dark) { g.rect(x0, 60, x1 - x0, 4.4f, ink); g.rect(x0, 60.8f, x1 - x0, 1.2f, dark); g.rect(x0, 62, x1 - x0, 2.4f, c); }
    void house_2() { // an open door under an arch
        const Tones log = {at(10, 5), at(10, 1), at(10, 7)}, stone = {at(4, 28), at(4, 25), at(4, 30)};
        const Rgb frame = at(10, 15), shine = at(12, 20);
        house_top(log, stone, {{4, 21}, {27, 44}}, true, false, frame, shine);
        within(0, 32, 64, 64, [&] {
            front(log, stone);
            window(41, 58, 41, {{50, false}}, frame, shine);
            arch(19, 57, {at(7, 54), at(7, 54), at(9, 54)}, stone, flash() ? ink : Rgb{22, 23, 29});
            floor(11.4f, 26.6f, at(19, 63), at(19, 61));
            block(2.6f, 57, 11.4f, 65, stone); block(26.6f, 57, 35.4f, 65, stone);
        });
    }
    void house_3() { // an open door between two pillars, narrow windows
        const Tones log = {at(10, 5), at(10, 1), at(10, 7)}, stone = {at(4, 28), at(4, 25), at(4, 30)};
        const Rgb frame = at(10, 15), shine = at(12, 13);
        house_top(log, stone, {{6, 14}, {20, 28}, {34, 42}}, false, false, frame, shine);
        within(0, 32, 64, 64, [&] {
            front(log, stone);
            window(38, 46, 41, {}, frame, shine); window(52, 60, 41, {}, frame, shine);
            glass(10, 40, 16, 21); floor(10, 26, at(18, 63), at(18, 61));
            pillar(7.5f, stone); pillar(28.5f, stone);
            block(1.6f, 32.8f, 34.6f, 40, stone);
        });
    }
    void stones(const Tones& c) { // the chimney's, 32 .. 64 across
        within(32, 0, 48, 25, [&] { row(0.2f, 8.2f, c, {32.4f, 48.4f}, 16); row(8.2f, 16.2f, c, {40.6f}); row(16.2f, 24.4f, c, {32.4f, 48.4f}, 16); });
        within(48, 0, 64, 16, [&] { chimney(c.body); });
        within(48, 16, 64, 24.4f, [&] { block(48.4f, 16.2f, 72, 24.4f, c); });
    }
    void house_8() { // an arch of yellow stones, a white door
        const Tones log = {at(10, 5), at(10, 1), at(10, 7)}, stone = {at(4, 28), at(4, 25), at(4, 30)}, gold = {at(7, 54), at(7, 54), at(9, 54)};
        const Rgb frame = at(16, 15), shine = at(16, 20);
        within(0, 0, 32, 25, [&] { walls(log); window(8, 25, 9, {}, frame, shine); });
        stones(stone);
        within(0, 24, 64, 32, [&] { row(24.4f, 32, stone, {41, 57}); });
        within(0, 32, 64, 64, [&] {
            front(log, stone);
            window(41, 58, 41, {}, frame, shine);
            arch(19, 65, gold, gold, at(13, 55));
            g.fig(gate(19, 4.4f, 44.4f, 53.4f), ink); g.fig(gate(19, 3.6f, 45.2f, 52.6f), flash() ? ink : Rgb{22, 23, 29});
            g.rect(15, 55, 8, 7, at(19, 58));
        });
    }
    void church() {
        const Tones log = {at(2, 5), at(2, 1), at(2, 7)}, gold = {at(38, 5), at(38, 1), at(33, 5)}, stone = {at(12, 28), at(12, 25), at(12, 31)}, yellow = {at(4, 54), at(4, 54), at(6, 54)};
        within(0, 0, 32, 24.6f, [&] {
            walls(log);
            within(0, 17, 32, 24.6f, [&] { g.fig(oval(15.5f, 13.6f, 12.2f, 12), log.pale); });
            ringed(15.5f, 13.4f, 10, 10.4f, 0.9f, at(15, 20));
            const Rgb c = flash() ? ink : Rgb{22, 23, 29}; // the hand
            g.fig({{15.5f, 5}, {20.4f, 10}, {10.6f, 10}}, c); g.rect(14.1f, 9.6f, 2.8f, 4, c); g.fig(oval(15.5f, 13.6f, 2.7f, 2.5f), c);
        });
        within(32, 0, 48, 25, [&] { row(0.2f, 8.2f, gold, {32.2f, 47.6f}, 16); row(8.2f, 16.2f, gold, {39.6f}); row(16.2f, 24.4f, gold, {32.2f, 47.6f}, 16); });
        within(48, 0, 64, 16, [&] { chimney(log.body); });
        within(48, 16, 64, 24.6f, [&] { row(16.4f, 24.6f, log, {}); });
        within(0, 24.4f, 64, 32, [&] { row(24.6f, 32, stone, {7.6f, 23.6f, 39.6f, 56.6f}); });
        within(0, 32, 64, 64, [&] {
            front(log, stone);
            arch(16, 65, yellow, yellow, flash() ? ink : Rgb{22, 23, 29});
            const Rgb cross = at(47.5f, 50);
            g.fig(gate(48, 7.6f, 34.6f, 56.4f), ink); g.fig(gate(48, 6.9f, 35.4f, 55), flash() ? ink : Rgb{22, 23, 29});
            g.rect(46.5f, 35.8f, 3, 19.6f, at(46, 42)); g.rect(41.2f, 44, 13.6f, 3.2f, at(46, 42));
            g.rect(47.2f, 36.4f, 1.6f, 19, cross); g.rect(42, 44.8f, 12, 1.6f, cross);
            g.rect(40, 54.6f, 16, 2.4f, ink); g.rect(40.6f, 55.3f, 14.8f, 1.4f, at(48, 56));
        });
    }
    void post_office() {
        const Tones log = {at(40, 37), at(50, 33), at(50, 39)}, stone = {at(36, 5), at(36, 1), at(36, 6)}, gold = {at(7, 54), at(7, 54), at(9, 54)};
        const Rgb black = flash() ? ink : Rgb{22, 23, 29}, white = at(10, 12), grey = at(8, 9);
        within(0, 0, 16, 32, [&] { // the letter on its side
            g.rect(0, 0, 16, 32, at(1, 2)); g.rect(0, 28, 16, 4, black);
            g.rect(1.8f, 3.8f, 12.4f, 20.4f, ink); g.rect(3, 5, 10, 18, white);
            auto line = [&](float x0, float y0, float x1, float y1) { const float d = 0.5f / std::hypot(x1 - x0, y1 - y0), nx = (y0 - y1) * d, ny = (x1 - x0) * d; g.fig({{x0 + nx, y0 + ny}, {x1 + nx, y1 + ny}, {x1 - nx, y1 - ny}, {x0 - nx, y0 - ny}}, grey); };
            line(3, 5, 7.6f, 9.6f); line(13, 5, 5.4f, 12); line(5.4f, 12, 5.4f, 15.6f); line(5.4f, 15.6f, 13, 23); line(3, 23, 7.6f, 18);
        });
        within(16, 0, 32, 32, [&] { // the letter box
            g.rect(16, 0, 16, 32, at(17, 14)); g.rect(16, 2, 16, 2, at(20, 2));
            g.soft(17.2f, 5.6f, 13.6f, 4.6f, 0.8f, ink); g.rect(18, 6.6f, 12, 2.8f, black); g.rect(17.4f, 10.2f, 13.2f, 1.6f, at(20, 10));
            g.rect(18.8f, 12.8f, 10.4f, 11.4f, ink); g.rect(19.8f, 13.8f, 8.4f, 10.2f, white); g.rect(16, 28.4f, 16, 1.6f, at(20, 29));
        });
        stones(stone);
        within(32, 24, 64, 32, [&] { row(24.4f, 32, stone, {41, 57}); });
        within(0, 32, 64, 64, [&] {
            front(log, stone);
            window(41, 58, 41, {{50, true}}, at(50, 52), at(50, 52), false);
            g.rect(40.6f, 55.2f, 17.8f, 1.8f, ink); g.rect(41.2f, 55.8f, 16.6f, 1.4f, stone.body);
            arch(19, 65, gold, gold, at(13, 55));
            g.rect(14.2f, 51.4f, 9.6f, 4.4f, at(14, 53)); g.rect(15, 52.2f, 8, 2.6f, black);
        });
    }
    void farmhouse() {
        const Rgb wall = at(48, 28), roof = at(2, 10), groove = at(3, 10);
        const Tones stone = {at(33, 38), at(33, 35), at(39, 38)}; // the greys of the big ones
        auto rock = [&](float x0, float y0, float x1, float y1) { block(x0, y0, x1, y1, stone, 1.6f); };
        within(0, 0, 41, 24, [&] { // ribs from the ridge down
            g.rect(0, 0, 41, 24, roof);
            for (float x = 1; x < 41; x += 2) g.rect(x, 0, 0.95f, 24, groove);
            g.rect(0, 2.6f, 41, 0.9f, ink); g.rect(0, 3.5f, 41, 1.1f, at(2, 3)); g.rect(0, 22, 41, 2, at(2, 23));
        });
        within(41, 0, 64, 24.6f, [&] {
            g.rect(41, 0, 23, 24.6f, wall);
            for (float y : {0.8f, 16.8f}) { rock(42, y, 52, y + 7.2f); rock(53, y, 63, y + 7.2f); }
            rock(36, 8.8f, 46, 16); rock(47, 8.8f, 57, 16); rock(58, 8.8f, 68, 16);
        });
        within(0, 24, 64, 64, [&] {
            g.rect(0, 24, 64, 40, wall); g.rect(0, 24, 41, 1.4f, ink); g.rect(0, 25.4f, 41, 1, at(20, 25));
            for (float x : {0.f, 33.f, 64.f}) {
                rock(x - 4, 25, x + 4, 32.4f); rock(x - 7, 33, x + 7, 41.6f); rock(x - 4, 42.2f, x + 4, 50.6f); rock(x - 6, 51.2f, x + 6, 59.6f); rock(x - 3.2f, 60.2f, x + 3.2f, 70);
            }
            const Rgb door = at(10, 55);
            g.fig({{7.6f, 65}, {7.6f, 45.8f}, {10, 43.2f}, {13.8f, 39.6f}, {20.2f, 39.6f}, {24, 43.2f}, {26.4f, 45.8f}, {26.4f, 65}}, ink);
            g.fig({{8.8f, 65}, {8.8f, 46.4f}, {10.8f, 44}, {14.3f, 40.8f}, {19.7f, 40.8f}, {23.2f, 44}, {25.2f, 46.4f}, {25.2f, 65}}, door);
            g.fig(gate(17, 4.2f, 44.4f, 53.4f), ink); g.fig(gate(17, 3.3f, 45.3f, 52.5f), at(17, 49));
            g.rect(13, 55, 8, 7.2f, at(17, 58));
            ringed(48, 46, 5.8f, 5.8f, 0.9f, at(48, 46));
        });
    }

    // ---- the skull sign: a high round skull, wide eyes, single teeth, two bones across
    void skull() {
        const Rgb board = at(4, 4), bone = at(45, 20), pale = at(36, 28), shade = at(17, 16), deep = at(11, 30);
        g.rect(0, 0, 64, 64, board);
        const float l = 0.9f;
        auto shaft = [&](float x0, float y0, float x1, float y1) {
            const float d = std::hypot(x1 - x0, y1 - y0), nx = (y0 - y1) / d, ny = (x1 - x0) / d;
            auto strip = [&](float a, float b, Rgb c) { g.fig({{x0 + nx * a, y0 + ny * a}, {x1 + nx * a, y1 + ny * a}, {x1 + nx * b, y1 + ny * b}, {x0 + nx * b, y0 + ny * b}}, c); };
            const float s = ny > 0 ? 1.f : -1.f; // the lower side is in the shade
            strip(-2.5f - l, 2.5f + l, ink); strip(-2.5f, 2.5f, bone); strip(s * 0.9f, s * 2.5f, shade);
        };
        auto knob = [&](float x, float y, float r) { g.fig(oval(x, y, r, r), shade); g.fig(oval(x - r * 0.08f, y - r * 0.2f, r * 0.84f, r * 0.76f), bone); g.fig(oval(x - r * 0.2f, y - r * 0.36f, r * 0.36f, r * 0.3f), pale); };
        auto ends = [&](std::initializer_list<std::array<float, 3>> k) { for (const auto& a : k) g.fig(oval(a[0], a[1], a[2] + l, a[2] + l), ink); for (const auto& a : k) knob(a[0], a[1], a[2]); };
        shaft(51, 41, 12, 55); ends({{51.5f, 38.6f, 4}, {54, 43, 3.9f}, {11.2f, 57.6f, 4.2f}, {7.4f, 52.8f, 4.8f}});
        shaft(12, 41, 51, 55); ends({{9.8f, 38.6f, 4}, {7.2f, 43, 3.9f}, {49.6f, 57.6f, 4.2f}, {53.6f, 52.8f, 4.8f}});
        for (float x : {11.6f, 18.4f, 25.2f, 32.f, 38.8f, 45.6f}) { g.soft(x - l, 31, 5.4f + 2 * l, 6.4f + l, 1.4f, ink); g.soft(x, 31, 5.4f, 6.2f, 1, bone); g.rect(x, 33, 1.4f, 3.6f, shade); }
        auto dome = [&](float d, float left, Rgb c) { // `left`: how far in from that side
            Pts q;
            for (int k = 0; k <= 18; k++) { const float a = 3.1415927f * (1 + (float)k / 18), x = 31 + (22 + d) * std::cos(a); q.push_back({x + left * (31 + 22 - x) / 44, 20.4f + (18.2f + d) * std::sin(a)}); }
            q.push_back({53 + d, 33 + d}); q.push_back({9 - d + left, 33 + d});
            g.fig(q, c);
        };
        dome(1.2f, 0, ink); dome(0, 0, deep); dome(0, 3.6f, shade); dome(0, 10.5f, bone);
        g.fig(oval(39, 21, 9.4f, 10.6f), pale);
        for (float x : {24.2f, 38.2f}) g.fig(oval(x, 21.4f, 5.1f, 6.6f), flash() ? ink : Rgb{16, 16, 20});
    }

    // ---- palms: a leaf's pale blade on its deep green; the trunk's rings
    void palm() {
        static const float BLADE[][2] = {{12.4f, 3.2f}, {15.2f, 7}, {17.8f, 11.6f}, {19.8f, 16.2f}, {20.1f, 20}, {18.6f, 23.6f}, {15.8f, 25.8f}, {12.4f, 26.6f}, {9, 25.8f}, {6.2f, 23.6f}, {4.7f, 20}, {5, 16.2f}, {7, 11.6f}, {9.6f, 7}};
        g.rect(0, 0, 24, 32, at(2, 3));
        Pts out, in;
        for (const auto& p : BLADE) { const float x = p[0] - 12.4f, y = p[1] - 17; out.push_back({12.4f + x * 1.13f, 17 + y * 1.1f}); in.push_back({p[0], p[1]}); }
        g.fig(out, at(12, 2)); g.fig(in, at(12, 15));
        const Rgb wood = at(28, 14), ring = at(28, 7);
        g.rect(24, 0, 8, 32, wood);
        for (float y : {7.f, 23.f}) g.rect(24, y, 8, 1.9f, ring);
    }
    // ---- firs: snow in bows over the green; the trunk ends in the snow
    void fir() {
        for (int k = 0; k < 4; k++) {
            const float x = (float)(k & 1) * 16, y = (float)(k >> 1) * 16;
            const Rgb green = at(x + 5, y + 13), line = by(green, 0.45f);
            within(x, y, x + 16, y + 16, [&] {
                g.rect(x, y, 16, 16, green);
                auto snow = [&](float d, Rgb c) { Pts q = {{x - 1, y - 1}, {x + 17, y - 1}}; for (int i = 0; i <= 12; i++) { const float t = 1 - (float)i / 6; q.push_back({x + 8 + 8.6f * t, y + d + 8.4f - 4.8f * t * t}); } g.fig(q, c); };
                snow(0.8f, line); snow(0, at(8, 2));
            });
        }
        for (float y : {32.f, 48.f}) within(32, y, 40, y + 16, [&] {
            g.rect(32, y, 8, 16, at(8, 2));
            g.fig({{31.5f, y}, {40.5f, y}, {40.5f, y + 8.4f}, {39, y + 12}, {37.6f, y + 14.4f}, {34.4f, y + 14.4f}, {33, y + 12}, {31.5f, y + 8.4f}}, by(at(36, y + 5), 0.45f));
            g.fig({{31.5f, y}, {40.5f, y}, {40.5f, y + 7.4f}, {38.2f, y + 11.4f}, {37, y + 13.4f}, {35, y + 13.4f}, {33.8f, y + 11.4f}, {31.5f, y + 7.4f}}, at(36, y + 5));
        });
    }
    // ---- the Japanese trees: a smooth top in two bows, flowers hanging below it; nothing between them
    void blossoms(bool longer) {
        static const float AT[][2] = {{0.4f, 21}, {63.8f, 21}, {32.4f, 20.4f}, {21, 26.2f}, {46.4f, 26.4f}, {9.4f, 33.4f}, {27.4f, 33.4f}, {55.4f, 34.4f}, {18.4f, 44.4f}, {49.4f, 45.4f}, {21.4f, 54.6f}};
        const Rgb top = at(16, 4), back = at(12, 20), red = at(16, 34), light = by(red, 1.32f), heart = at(20, 27);
        g.fig({{0, 4}, {64, 4}, {64, 30}, {56, 29}, {45, 26}, {36, 24}, {27, 30}, {10, 32}, {0, 30}}, back);
        for (const auto& p : {std::array<float, 2>{2, 28}, {62, 28}}) ringed(p[0], p[1], 3.6f, 3.6f, 0.7f, red);
        for (int i = 0; i < (longer ? 11 : 10); i++) {
            const float x = AT[i][0], y = AT[i][1];
            static const float PETAL[4][2] = {{0, -4.6f}, {-5, 0.4f}, {5, 0.4f}, {0, 5}};
            for (const auto& q : PETAL) g.fig(oval(x + q[0], y + q[1], 4.7f, 4.5f, 14), ink);
            for (const auto& q : PETAL) { g.fig(oval(x + q[0], y + q[1], 3.9f, 3.7f, 14), red); g.fig(oval(x + q[0] * 1.12f - 0.2f, y + q[1] * 1.12f - 0.9f, 2.4f, 1.7f, 10), light); }
            ringed(x, y, 2.9f, 2.9f, 0.7f, heart);
        }
        for (int k = 0; k < 2; k++) {
            const float x = (float)k * 32;
            auto bow = [&](float d, Rgb c) { Pts q = {{x - 0.1f, -1}, {x + 32.1f, -1}}; for (int i = 0; i <= 16; i++) { const float t = 1 - (float)i / 8; q.push_back({x + 16 + 16.1f * t, 17.8f + d - 10.8f * std::pow(std::fabs(t), 2.6f)}); } g.fig(q, c); };
            bow(0.9f, ink); bow(0, top);
        }
        if (!longer) g.rect(0, 56, 10, 8, at(3, 60));
    }
    void willow() { // five hanging twigs, their leaves in pairs, a longer pair at the end
        static const float TWIG[][2] = {{19.5f, 39}, {43.5f, 37}, {9.5f, 48}, {31.5f, 60}, {54.5f, 60}};
        const Rgb deep = at(20, 23), leaf = at(9, 41), light = at(8, 42), line = by(deep, 0.5f);
        g.rect(0, 0, 64, 27, deep);
        bool behind = true;
        auto blade = [&](float x0, float y0, float x1, float y1, float w) { // two halves along its middle
            const float d = std::hypot(x1 - x0, y1 - y0), tx = (x1 - x0) / d, ty = (y1 - y0) / d, nx = -ty, ny = tx;
            auto half = [&](float s, float l, Rgb c) {
                g.fig({{x0 - tx * l, y0 - ty * l}, {x0 + tx * d * 0.35f + nx * s * (w + l), y0 + ty * d * 0.35f + ny * s * (w + l)}, {x0 + tx * d * 0.72f + nx * s * (w * 0.9f + l), y0 + ty * d * 0.72f + ny * s * (w * 0.9f + l)}, {x1 + tx * l * 1.4f, y1 + ty * l * 1.4f}}, c);
            };
            if (behind) { half(-1, 1.1f, ink); half(1, 1.1f, ink); return; } // the black line around it all
            half(-1, 0.5f, line); half(1, 0.5f, line);
            half(nx > 0 ? -1.f : 1.f, 0, mix(deep, leaf, 0.8f)); half(nx > 0 ? 1.f : -1.f, 0, light);
        };
        for (int pass = 0; pass < 2; pass++, behind = false) for (const auto& t : TWIG) {
            const float x = t[0], tip = t[1];
            if (!behind) g.rect(x - 4.6f, -1, 9.2f, tip - 9, deep);
            for (float s : {-1.f, 1.f}) blade(x + s * 1.8f, tip - 12, x + s * 0.9f, tip - 0.6f, 2.1f);
            const int rows = (int)((tip - 8) / 9) + 2;
            for (int k = 0; k <= rows; k++) { // each pair of rows hangs over the one below, in its shade
                const float y = tip - 20.4f - (float)k * 9;
                if (!behind) g.fig(oval(x, y + 8.4f, 6.6f, 4.6f, 12), line);
                for (float s : {-1.f, 1.f}) { blade(x + s * 4.2f, y - 0.4f, x + s * 7, y + 9.6f, 2); blade(x + s * 1.3f, y + 1, x + s * 2.7f, y + 11.4f, 2); }
            }
        }
    }

    // ---- snowmen: coals for eyes and mouth; the nose's orange in a corner, the nose's yellow below
    void snowman() {
        g.rect(0, 0, 64, 64, at(10, 10)); g.rect(0, 0, 6, 6, at(2, 2));
        auto coal = [&](float x, float y, float r) { g.fig(oval(x, y, r, r), flash() ? ink : Rgb{16, 16, 20}); g.fig(oval(x + r * 0.34f, y - r * 0.34f, r * 0.3f, r * 0.3f, 10), at(28, 36)); };
        coal(27.1f, 36.9f, 3.1f); coal(36, 36.9f, 3.1f);
        for (const auto& p : {std::array<float, 2>{20, 40}, {24, 44}, {30, 45}, {36, 45}, {41.2f, 42}}) coal(p[0], p[1], 2.2f);
        g.fig({{45.5f, 52.6f}, {51.2f, 65}, {41.6f, 65}}, at(45, 57)); g.fig({{45.6f, 56}, {48.6f, 65}, {43.8f, 65}}, at(46, 62));
    }
    // ---- a trunk's bark in three browns, its end with the rings
    void trunk() {
        g.rect(0, 0, 24, 24, at(4, 4)); g.rect(24, 0, 16, 24, at(30, 12)); g.rect(40, 0, 24, 24, at(50, 4)); g.rect(0, 24, 40, 40, at(2, 27)); g.rect(40, 24, 24, 40, at(50, 40));
        const Rgb wood = at(2, 27), ring = at(20, 44);
        for (const auto& r : {std::array<float, 2>{14.5f, 0}, {11.5f, 1}, {8.5f, 0}, {5.6f, 1}, {2.7f, 0}}) g.fig(oval(20.5f, 44.5f, r[0], r[0], 28), r[1] > 0 ? wood : ring);
    }
    // ---- the moon's fungi: paler above, dark spots with a pale edge below
    Rgb line_at(float x0, float x1, float y) { // what the game's dots of two colours make together
        Rgb c{};
        for (int k = 0; k < 32; k++) { const Rgb t = at(x0 + (x1 - x0) * ((float)(k & 15) + 0.5f) / 16, y + (float)(k >> 4)); c = {c.r + t.r / 32, c.g + t.g / 32, c.b + t.b / 32}; }
        return c;
    }
    void shade(float x0, float x1, float y0, float y1, Rgb a, Rgb b) { g.fill(Canvas::box(x0, y0, x1 - x0, y1 - y0), [&](float, float y) { return mix(a, b, (y - y0) / (y1 - y0)); }); }
    void fungus() {
        for (int k = 0; k < 8; k++) {
            const float y = (float)k * 8, x = k < 4 ? 0.f : 33.f;
            shade(0, 64, y, y + 8, line_at(x, x + 31, k ? y - 1 : 0), line_at(k < 3 ? 0.f : 33.f, k < 3 ? 31.f : 63.f, std::min(y + 7, 62.f)));
        }
        static const float SPOT[][3] = {{42.5f, 11.3f, 5.5f}, {58.5f, 5.4f, 3.5f}, {53.5f, 13.4f, 2.5f}, {56.5f, 22.4f, 5.6f}, {39.5f, 25.4f, 4.6f}, {5.5f, 37.5f, 3.5f}, {11.6f, 45.2f, 3.4f}, {23.6f, 42.5f, 5.5f}, {8.4f, 55.4f, 4.5f}, {24.5f, 56.4f, 5.6f}};
        for (const auto& p : SPOT) { g.fig(oval(p[0], p[1] + 0.9f, p[2] + 0.45f, p[2] + 0.35f), at(p[0], p[1] + p[2] + 0.8f)); g.fig(oval(p[0], p[1], p[2], p[2]), at(p[0], p[1])); }
    }

    // ---- buildings and things. `solid`: a figure that may turn inwards, cut in triangles
    void solid(Pts q, Rgb c) {
        float area = 0;
        for (size_t i = 0; i < q.size(); i++) { const auto &a = q[i], &b = q[(i + 1) % q.size()]; area += a[0] * b[1] - a[1] * b[0]; }
        if (area < 0) std::reverse(q.begin(), q.end());
        auto side = [](const std::array<float, 2>& a, const std::array<float, 2>& b, const std::array<float, 2>& p) { return (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]); };
        while (q.size() > 3) {
            size_t cut = q.size();
            for (size_t i = 0; i < q.size() && cut == q.size(); i++) {
                const auto &a = q[(i + q.size() - 1) % q.size()], &b = q[i], &d = q[(i + 1) % q.size()];
                if (side(a, b, d) <= 0) continue;
                bool free = true;
                for (const auto& p : q) if (p != a && p != b && p != d && side(a, b, p) >= 0 && side(b, d, p) >= 0 && side(d, a, p) >= 0) free = false;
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
            const float d = std::max(0.001f, std::hypot(q[i + 1][0] - q[i][0], q[i + 1][1] - q[i][1])), nx = (q[i][1] - q[i + 1][1]) / d * w / 2, ny = (q[i + 1][0] - q[i][0]) / d * w / 2;
            g.fig({{q[i][0] + nx, q[i][1] + ny}, {q[i + 1][0] + nx, q[i + 1][1] + ny}, {q[i + 1][0] - nx, q[i + 1][1] - ny}, {q[i][0] - nx, q[i][1] - ny}}, c);
        }
        for (const auto& p : q) g.fig(oval(p[0], p[1], w / 2, w / 2, 12), c);
    }
    void lined(const Pts& q, float w, Rgb c) { // a filled figure with its line around it
        Pts r = q;
        r.push_back(q[0]);
        stroke(r, 2 * w, ink); solid(q, c);
    }
    void bolt(float x, float y, float r, Rgb c, Rgb shine) { ringed(x, y, r, r, 0.8f, c); g.fig(oval(x - r * 0.3f, y - r * 0.3f, r * 0.4f, r * 0.4f, 10), shine); }
    Rgb dark() const { return flash() ? ink : Rgb{16, 16, 20}; }

    void windmill() {
        const Rgb wall = at(2, 35), deep = at(34, 24), mid = at(33, 60), pale = at(14, 5), white = at(16, 3), gold = at(16, 16), rung = at(16, 18), brass = at(8, 26);
        within(0, 0, 32, 32, [&] { // a sail
            g.fig(gate(16, 16, 1, 33), ink); g.fig(gate(16, 14.8f, 2.2f, 33), mid); g.fig(gate(16, 13.4f, 2.8f, 22), pale); g.fig(gate(16, 11.4f, 4.8f, 33), mid);
            g.fig(gate(16, 8.8f, 8.2f, 33), ink); g.fig(gate(16, 7.9f, 9.1f, 33), gold);
            for (float y : {18.f, 25.f}) { g.rect(8.1f, y, 15.8f, 1.5f, rung); g.rect(10, y + 1.8f, 12, 1.1f, white); }
        });
        within(32, 0, 64, 32, [&] { // where the four meet
            g.fig({{39, 0}, {57, 0}, {64, 7}, {64, 25}, {57, 32}, {39, 32}, {32, 25}, {32, 7}}, deep);
            g.rect(40, 0, 16, 32, brass); g.rect(41, 0, 14, 32, gold); g.rect(32, 8, 32, 16, brass); g.rect(32, 9, 32, 14, gold);
            g.fig(oval(48, 16, 15.2f, 15.2f, 28), ink); g.fig(oval(48, 16, 14.2f, 14.2f, 28), mid); g.fig(oval(48, 15.2f, 13, 12.6f, 28), pale); g.fig(oval(48, 16.4f, 11.6f, 11.8f, 28), mid);
            g.fig(oval(48, 16, 8.6f, 8.6f, 24), ink); g.fig(oval(48, 16, 7.6f, 7.6f, 24), gold);
        });
        within(0, 32, 64, 64, [&] {
            g.rect(0, 32, 64, 32, wall); g.rect(0, 46.2f, 64, 2.2f, at(33, 47)); g.rect(0, 48.8f, 64, 1.2f, white);
            g.fig(gate(16, 10.8f, 33, 60), at(5, 45)); g.fig(gate(16, 9.6f, 34, 60), gold); g.fig(gate(16, 8.4f, 35.2f, 60), brass); g.fig(gate(16, 7.7f, 35.9f, 60), dark()); // the window
            const Rgb shine = at(19, 43);
            for (float y : {46.8f, 57.6f}) { g.fig({{13.4f, y}, {16.6f, y}, {22.6f, y - 7.4f}, {20.8f, y - 7.4f}}, shine); g.fig({{17.6f, y}, {18.4f, y}, {23.4f, y - 6}, {23.4f, y - 7}}, shine); }
            g.rect(6.6f, 46.8f, 18.8f, 2.4f, brass); g.rect(6.6f, 46.8f, 18.8f, 1.2f, white);
            g.rect(2, 58.2f, 26.8f, 5.8f, ink); g.rect(2.8f, 59, 25.2f, 4, pale); g.rect(3.6f, 59.8f, 23.6f, 1.3f, white);
            g.fig(gate(48, 14, 33, 60.4f), ink); g.fig(gate(48, 12.8f, 34.2f, 60.4f), mid); g.fig(gate(48, 11.6f, 34.6f, 46), pale); g.fig(gate(48, 9.4f, 37, 60.4f), mid); // the door
            g.fig(gate(48, 6.8f, 40, 60.4f), ink); g.fig(gate(48, 6, 40.8f, 60), brass); g.fig(gate(48, 4.8f, 42.2f, 59), gold);
            g.rect(44.6f, 50.8f, 5.6f, 2.4f, ink); g.rect(45.2f, 51.8f, 4.4f, 0.9f, brass);
            g.rect(32.6f, 59.6f, 30.8f, 4.4f, ink); g.rect(33.4f, 60.4f, 29.2f, 3, pale); g.rect(34, 61, 28, 1.2f, white);
        });
    }
    void trough() {
        const Rgb wood = at(2, 4), pale = at(2, 1), inside = at(10, 40);
        g.rect(9, 0, 55, 64, inside);
        for (float y = 0; y < 64; y += 7) { g.rect(0, y, 9, 7, wood); g.rect(0, y + 1, 9, 1.2f, pale); g.rect(0, y - 0.5f, 9, 1.1f, ink); }
        const Rgb orange = by(at(27, 18), 0.95f), light = by(at(24, 45), 0.95f), side = by(at(20, 47), 0.95f), under = at(22, 23), green = at(35, 11), leaf = at(30, 1), deep = by(green, 0.62f), black = at(18, 44);
        struct Rib { float x, y, r; }; // a carrot: its middle line from the round end to the tip, and how thick it is there
        auto carrot = [&](std::initializer_list<Rib> ribs) {
            const std::vector<Rib> all(ribs);
            auto body = [&](float dx, float dy, float k, float more, float shift, float upto, Rgb c) {
                Pts left, right;
                for (int i = 0; i <= 24; i++) {
                    const float at_ = upto * (float)i / 24 * (float)(all.size() - 1), f = std::min(at_, (float)all.size() - 1.001f);
                    const Rib &a = all[(size_t)f], &b = all[(size_t)f + 1];
                    const float t = at_ - std::floor(f), d = std::hypot(b.x - a.x, b.y - a.y), ux = (b.x - a.x) / d, uy = (b.y - a.y) / d;
                    const float whole = a.r + (b.r - a.r) * t, w = whole * k * (upto < 1 ? std::sqrt(std::max(0.f, 1 - (float)(i * i) / 576)) : 1) + more, x = a.x + (b.x - a.x) * t + dx + shift * whole, y = a.y + (b.y - a.y) * t + dy;
                    left.push_back({x + uy * w, y - ux * w}); right.push_back({x - uy * w, y + ux * w});
                }
                left.insert(left.end(), right.rbegin(), right.rend());
                solid(left, c);
            };
            body(-1.9f, 0.9f, 1, 0.3f, 0, 1, black); body(0, 0, 1, 0.45f, 0, 1, ink); body(0, 0, 1, 0, 0, 1, under); body(0, 0, 0.82f, 0, 0.1f, 0.98f, side); body(0, 0, 0.58f, 0, 0.16f, 0.93f, orange); body(0, 0, 0.24f, 0, 0.24f, 0.55f, light);
        };
        auto tuft = [&](std::initializer_list<Pts> stems) { // ragged: each stem bends its own way, with short twigs of unlike lengths
            for (int pass = 0; pass < 2; pass++) {
                int k = 0;
                for (const Pts& q : stems) {
                    stroke(q, pass ? 1.15f : 2.1f, pass ? green : deep);
                    for (size_t i = 1; i < q.size(); i++, k++) {
                        const float dx = q[i][0] - q[i - 1][0], dy = q[i][1] - q[i - 1][1], d = std::max(1.f, std::hypot(dx, dy)), turn = k & 1 ? 1.f : -1.f, l = 1.5f + 0.7f * (float)(k * 5 % 3);
                        const float x = q[i - 1][0] + dx * 0.6f, y = q[i - 1][1] + dy * 0.6f, ex = x + (dx * 0.5f - turn * dy) / d * l, ey = y + (dy * 0.5f + turn * dx) / d * l;
                        stroke({{x, y}, {ex, ey}}, pass ? 1 : 1.9f, pass ? green : deep);
                    }
                }
            }
            for (const Pts& q : stems) g.fig(oval(q.back()[0], q.back()[1], 0.75f, 0.75f, 8), leaf);
        };
        carrot({{19.8f, 57, 1.2f}, {19.6f, 53, 1.7f}, {18.8f, 48.6f, 0.4f}}); // little of it is seen
        carrot({{27.6f, 11.8f, 1.6f}, {27.5f, 13.4f, 3.9f}, {27.2f, 17, 5.6f}, {26.8f, 21, 5.6f}, {25.4f, 25, 4.4f}, {23.6f, 29, 1.6f}});
        carrot({{39.4f, 20.6f, 1.6f}, {39.2f, 22, 3.4f}, {38.6f, 26, 4.2f}, {37.6f, 32, 4.2f}, {37.6f, 38, 3.7f}, {38, 43, 2.4f}, {38.6f, 47.6f, 0.5f}});
        carrot({{52.6f, 29.6f, 2}, {52.5f, 27.8f, 4.4f}, {52.5f, 23, 5.5f}, {52.4f, 17, 4.5f}, {52.4f, 9, 2.4f}, {52.4f, 2, 0.4f}});
        carrot({{31.6f, 37, 1.4f}, {31.8f, 38.6f, 2.9f}, {33, 44, 3.6f}, {34.6f, 50, 3.7f}, {36.2f, 56, 2.7f}, {37.6f, 62.8f, 0.5f}});
        carrot({{46.4f, 37.4f, 1.6f}, {47.2f, 40, 4}, {49, 45, 4.6f}, {51.6f, 51, 3.6f}, {53.8f, 56, 2.3f}, {55.6f, 61, 0.5f}});
        carrot({{24.2f, 51, 2}, {24.2f, 49, 4.4f}, {24.3f, 44, 5.4f}, {24.4f, 38, 4.4f}, {24.5f, 31, 2.4f}, {24.5f, 24.6f, 0.4f}});
        tuft({{{38, 19}, {35.4f, 14}, {31, 9.6f}, {28.6f, 5.4f}, {25.2f, 1.2f}}, {{31, 9.6f}, {28.4f, 10.4f}}, {{28.6f, 5.4f}, {21.8f, 6}}, {{33.6f, 11}, {32.6f, 5}, {30.8f, 0.8f}}, {{36, 14}, {36, 8}, {35.4f, 2.8f}}, {{37, 16}, {39.6f, 11}, {39.2f, 6}}, {{38, 17.4f}, {42, 14.4f}, {44.6f, 10.6f}}, {{38, 18}, {42, 16.8f}, {46, 16.6f}}, {{38, 18.6f}, {43.4f, 19}}, {{36, 15}, {33.6f, 18}}});
        tuft({{{37, 28}, {34.8f, 25}, {34.4f, 21.6f}}, {{37, 28}, {31.6f, 26}, {26.8f, 25}}, {{36, 29}, {31.4f, 29.6f}, {29.2f, 33.6f}}, {{36.4f, 30}, {33.6f, 32}, {30, 35}}, {{37, 29}, {41, 27.4f}, {44.8f, 25.6f}, {45, 22.4f}}, {{37, 30}, {41, 31}, {45.4f, 29.4f}}, {{37, 30}, {39, 33.4f}, {37, 35.6f}}});
        tuft({{{45, 33}, {48, 30}}, {{45, 33}, {49.6f, 33}, {54, 32.4f}, {57.8f, 31}}, {{49.6f, 33}, {55, 34.6f}, {61.6f, 33.4f}}, {{49, 33.6f}, {54, 36.6f}, {59.4f, 38.4f}}, {{48, 34}, {50.6f, 38}, {54.4f, 41}}, {{45, 33}, {43.6f, 38.2f}}, {{45, 33}, {41, 35}}, {{47, 34}, {47.4f, 38.4f}, {49.6f, 41}}});
        tuft({{{20.4f, 33}, {18.2f, 30.8f}}, {{20.4f, 33}, {19.6f, 35}, {18.8f, 37.2f}}});
        tuft({{{25, 52}, {20, 53}, {14.8f, 53.8f}}, {{24, 53}, {19.4f, 56}, {16, 59.6f}}, {{25, 54}, {22.4f, 58}, {20.8f, 61.8f}}, {{25, 54}, {27, 58}, {26.8f, 61.8f}}, {{26, 53.4f}, {29.4f, 56}, {32.6f, 59.4f}}, {{25, 52}, {29, 52}, {33, 53.8f}}, {{25, 52}, {27.6f, 50.6f}}});
    }
    void doghouse() {
        const Rgb back = at(2, 9), groove = at(2, 13), edge = at(2, 5), wall = at(2, 30), pale = at(2, 45), line = at(2, 34), roof = at(56, 14), light = at(56, 10), gap = at(56, 17);
        g.rect(0, 0, 64, 28, back);
        for (float y : {3.f, 13.f, 23.f}) { g.rect(0, y, 53, 2, groove); g.rect(0, y + 2, 53, 1, edge); }
        g.rect(53, 0, 11, 28.6f, roof);
        for (float y : {-1.f, 8.f, 17.f, 26.f}) { g.rect(53, y, 11, 2, gap); g.rect(53, y + 2, 11, 1.4f, light); }
        g.rect(0, 25, 64, 39, wall); g.rect(0, 25, 53, 0.9f, ink); g.rect(0, 25.9f, 53, 1.9f, line); g.rect(53, 26, 11, 2, gap);
        for (float y : {33.f, 43.f, 53.f, 62.f}) { g.rect(0, y, 64, 1.9f, line); g.rect(0, y + 1.9f, 64, 1.1f, pale); }
        g.fig({{23, 8.6f}, {39.6f, 28}, {6.4f, 28}}, ink); g.fig({{23, 10.4f}, {37.6f, 28.2f}, {8.4f, 28.2f}}, line); g.fig({{23, 13}, {35, 28.4f}, {11, 28.4f}}, wall);
        g.fig(gate(23, 12.8f, 30.2f, 65), line); g.fig(gate(23, 12, 31, 65), dark());
    }
    void bus_stop() {
        const Rgb white = at(1, 34), red = at(16, 38);
        within(0, 32, 32, 64, [&] {
            g.rect(0, 32, 32, 32, white);
            g.fig(oval(16, 47.2f, 14.4f, 14.4f, 32), ink); g.fig(oval(16, 47.2f, 12.6f, 12.6f, 32), white);
            within(0, 36.4f, 32, 40, [&] { g.fig(oval(16, 47.2f, 10.2f, 10.2f, 32), red); }); within(0, 54.2f, 32, 57.6f, [&] { g.fig(oval(16, 47.2f, 10.2f, 10.2f, 32), red); });
            g.rect(1, 41, 30, 12, ink); g.rect(3, 43, 26, 8, white);
            const float w = 1.25f;
            stroke({{7.8f, 44.6f}, {7.8f, 49.4f}, {11.2f, 49.4f}, {12.2f, 48.4f}, {11.4f, 46.9f}, {7.8f, 46.9f}}, w, ink); stroke({{7.8f, 44.6f}, {11, 44.6f}, {11.9f, 45.7f}, {11.2f, 46.9f}}, w, ink);
            stroke({{14.6f, 44.6f}, {14.6f, 48.6f}, {15.5f, 49.4f}, {17.7f, 49.4f}, {18.6f, 48.6f}, {18.6f, 44.6f}}, w, ink);
            stroke({{24.6f, 44.6f}, {21.6f, 44.6f}, {20.8f, 45.6f}, {21.6f, 46.9f}, {23.8f, 46.9f}, {24.8f, 48.2f}, {23.8f, 49.4f}, {20.6f, 49.4f}}, w, ink);
        });
    }
    void bench(bool end) { // planks with nothing between them; legs. `end`: for the back's narrow side, its last column only
        const Rgb seat = at(8, 2), white = at(8, 6), under = at(8, 20), leg = at(0, 54), light = at(2, 54), wood = at(40, 29), pale = at(40, 25), deep = at(8, 41);
        auto plank = [&](float x, float y, float h, Rgb c, Rgb shine, Rgb low) { g.rect(x, y, 32, h, ink); g.rect(x, y + 0.6f, 32, h - 1.2f, low); g.rect(x, y + 0.6f, 32, h - 2.4f, c); g.rect(x, y + (h > 6 ? h * 0.5f : 1.4f), 32, 1.4f, shine); };
        auto post = [&](float x, float y) { for (float a : {x - 0.5f, x + 27.6f}) { g.rect(a, y, 4.9f, 5, ink); g.rect(a + 0.7f, y, 3.5f, 5, leg); } };
        post(0, 7.4f); post(0, 19.6f); plank(0, 0, 8.8f, seat, white, under); plank(0, 11.4f, 9.4f, seat, white, under); plank(0, 23.4f, 9.4f, seat, white, under);
        post(32, 7.4f); post(32, 19.6f); plank(32, 0, 8.8f, seat, white, under); plank(32, 11.4f, 9.4f, wood, pale, at(40, 19)); plank(32, 23.4f, 9.4f, wood, pale, at(40, 19));
        g.soft(42.6f, 3.6f, 10.8f, 13.6f, 1.4f, ink); g.soft(43.6f, 4.6f, 8.8f, 11.6f, 0.8f, seat); g.rect(45, 12.6f, 6, 1.6f, white);
        if (!end) for (float x : {0.f, 31.3f, 32.f, 63.3f}) g.rect(x, 0, 0.7f, 32, ink);
        for (float x : {0.f, 32.f}) g.rect(x, 31.3f, 32, 0.7f, ink);
        for (int k = 0; k < 2; k++) {
            const float x = k ? 32.f : 0.f, a = k ? 40.4f : 4.8f, b = k ? 55.6f : 27.2f;
            g.rect(x, 32, 32, 14, ink); g.rect(x, 32, 32, 5.8f, seat); g.rect(x, 39, 32, 6.2f, deep);
            for (const auto& s : {std::array<float, 2>{x - 1, a}, {b, x + 33}}) { g.rect(s[0], 38.4f, s[1] - s[0], 26, ink); g.rect(s[0] + 0.8f, 39.2f, s[1] - s[0] - 1.6f, 25, leg); g.rect(s[0] + (s[1] - s[0]) / 2 - 0.7f, 41, 1.4f, 22, light); }
        }
    }
    void park_bin() { // four colours of the same boards
        for (int k = 0; k < 4; k++) {
            const float x = (float)(k & 1) * 32, y = (float)(k >> 1) * 32;
            const Rgb body = at(x + 2, y + 2), white = at(x + 2, y + 7), deep = at(x + 2, y + 10);
            within(x, y, x + 32, y + 32, [&] { for (float a : {0.f, 12.f, 24.f}) { g.rect(x, y + a, 32, 12, body); g.rect(x, y + a + 6.2f, 32, 1.8f, white); g.rect(x, y + a + 9.4f, 32, 2, deep); } });
        }
    }
    void bin_over() {
        const Rgb body = at(2, 50), gold = at(2, 1), brass = at(2, 3), rust = at(2, 4), paper = at(5, 18), grey = at(1, 9), shade = at(3, 28), red = at(46, 18);
        g.rect(0, 0, 64, 64, body);
        for (float y : {0.f, 59.f}) { g.rect(0, y, 64, 5, rust); g.rect(0, y ? 60 : 0, 64, 4, brass); g.rect(0, y ? 61.8f : 0.8f, 64, 1.4f, gold); }
        g.rect(0, 7, 26, 31, grey);
        auto sheet = [&](float x, float y, float r, float turn, Rgb c) { Pts q, o; for (int k = 0; k < 4; k++) { const float a = turn + 1.5707963f * ((float)k + 0.5f); q.push_back({x + r * std::cos(a), y + r * std::sin(a)}); } lined(q, 0.6f, c); };
        sheet(14.4f, 24.6f, 8.6f, 0, shade); sheet(12.6f, 25.6f, 8.6f, 0.76f, paper); sheet(15.6f, 16, 7.6f, 0.76f, paper); sheet(7.6f, 20.6f, 8, 0, paper);
        g.rect(29, 10, 32, 29, ink); g.rect(31, 9, 30, 28, ink); g.rect(32, 10, 28, 26, brass); g.rect(33, 10.8f, 26, 1.4f, gold); g.rect(33, 33.2f, 26, 1.4f, gold); g.rect(33.6f, 11, 1.4f, 23, gold); g.rect(57.6f, 11, 1.4f, 23, gold);
        g.rect(35, 13, 21.6f, 20, ink); g.rect(36, 14, 19.6f, 18, shade);
        solid({{44, 16}, {48, 16}, {48, 19}, {51.4f, 19}, {46, 24.4f}, {40.6f, 19}, {44, 19}}, red);
        solid({{38, 20}, {40, 20}, {40, 28}, {52, 28}, {52, 20}, {54, 20}, {54, 28.6f}, {52.8f, 30}, {39.2f, 30}, {38, 28.6f}}, red);
    }
    void tent() {
        const Rgb red = at(4, 4), hem = at(2, 20), blue = at(3, 30), line = at(3, 51), fold = at(3, 52), under = at(38, 60), night = at(60, 60);
        within(0, 0, 64, 27, [&] {
            for (float x = -1.6f; x < 66; x += 6) g.fig(oval(x + 1.6f, 19.6f, 3.6f, 3.8f, 16), ink);
            for (float x = -1.6f; x < 66; x += 6) g.fig(oval(x + 1.6f, 19.6f, 2.8f, 3, 16), hem);
            g.rect(0, 0, 64, 18.6f, red);
        });
        within(0, 26.6f, 64, 64, [&] {
            g.rect(0, 26.6f, 64, 38, blue); g.rect(0, 50, 28.4f, 1.7f, line); g.rect(0, 51.7f, 28.4f, 1.6f, fold);
            solid({{65, 29}, {62, 34}, {60, 41}, {55, 50}, {48, 57}, {39, 62.6f}, {36, 65}, {65, 65}}, ink); solid({{65, 31}, {62.8f, 36}, {60.8f, 42}, {55.8f, 51}, {48.8f, 58}, {40, 63.6f}, {38, 65}, {65, 65}}, night);
            const Pts rim = {{28.2f, 56.6f}, {33, 56.8f}, {38, 55.4f}, {44, 52}, {50, 47.4f}, {56, 40.6f}, {61.4f, 33}};
            Pts q = rim;
            for (const auto& p : {std::array<float, 2>{62, 34}, {60, 41}, {55, 50}, {48, 57}, {39, 62.6f}, {28.2f, 63.6f}}) q.push_back({p[0], p[1]});
            for (size_t i = 0; i + 1 < rim.size(); i++) { const auto& a = q[q.size() - 1 - i]; const auto& b = q[q.size() - 2 - std::min(i, (size_t)4)]; g.fig({{rim[i][0], rim[i][1]}, {rim[i + 1][0], rim[i + 1][1]}, {b[0], b[1]}, {a[0], a[1]}}, under); }
            stroke(rim, 1.3f, ink); stroke({{28.4f, 63.6f}, {39, 62.8f}, {48, 57}, {55, 50}, {60, 41}}, 1, ink);
            stroke({{28.6f, 43.6f}, {31, 45.8f}, {35.6f, 46.2f}, {41, 44}, {48, 40}, {55, 36}, {61.4f, 32}}, 1.1f, line); stroke({{28.6f, 43}, {28.6f, 63.6f}}, 1.1f, ink);
        });
    }
    void spade() { // the heap's colour, a shaft, a blade
        within(0, 32, 32, 64, [&] { g.rect(0, 32, 32, 32, at(2, 60)); shade(0, 32, 32, 56, line_at(0, 32, 34), line_at(0, 32, 55)); });
        within(32, 32, 64, 64, [&] {
            g.rect(32, 32, 32, 32, at(42, 62));
            for (int k = 0; k < 4; k++) g.rect(32 + 2.75f * (float)k, 32, 2.8f, 32, at(33 + 2.75f * (float)k, 40));
            for (const auto& r : {std::array<float, 2>{10.6f, 0}, {8.8f, 1}, {6.8f, 0}, {5, 1}, {2.8f, 0}, {1.4f, 1}}) g.fig(oval(53.5f, 42.5f, r[0], r[0], 28), r[1] > 0 ? at(44, 34) : at(52, 33));
            g.rect(43, 53, 21, 11, ink); shade(43, 64, 53, 64, at(50, 53), line_at(44, 64, 62));
        });
    }
    void hangar(bool slot) { // a shutter, black and yellow stripes, plates
        const Rgb wall = at(20, 30), other = at(46, 60), yellow = at(10, 11), steel = at(2, 8), pale = at(2, 5);
        within(0, 0, 6, 64, [&] { for (float y = -11.4f; y < 64; y += 17) { g.rect(0, y, 6, 17, steel); g.rect(0, y + 7, 6, 3.6f, by(steel, 0.75f)); g.rect(0, y + 14.6f, 6, 4.2f, pale); g.rect(0, y + 8.6f, 6, 1.7f, ink); } });
        within(6, 0, 16, 64, [&] { g.rect(6, 0, 10, 64, dark()); for (float y = -6; y < 76; y += 19) g.fig({{6, y}, {16, y - 9.4f}, {16, y - 0.4f}, {6, y + 9}}, yellow); });
        g.rect(16, 0, 24, 64, wall); g.rect(39, 0, 2, 64, at(39, 30)); g.rect(40.6f, 0, 3.6f, 64, dark()); g.rect(44, 0, 20, 64, other);
        if (slot) { g.soft(47.6f, 2.8f, 11.8f, 25.4f, 3.6f, ink); g.soft(49.6f, 4.8f, 7.8f, 21.4f, 2, at(53, 15)); }
        g.rect(52.4f, 48.2f, 11.6f, 9.6f, ink); g.rect(53.4f, 49.2f, 10.6f, 7.6f, at(58, 53));
    }
    void ginger_house() {
        const Rgb cream = at(16, 33), icing = at(33, 33), gold = at(4, 38), bread = at(34, 49), brown = at(4, 32 + 9), crumb = at(44, 40);
        within(0, 0, 32, 32, [&] { for (int k = 0; k < 4; k++) shade(0, 32, (float)k * 4, (float)k * 4 + 4, line_at(0, 32, std::max(0.f, (float)k * 4 - 1)), line_at(0, 32, (float)k * 4 + 3)); for (int k = 4; k < 8; k++) shade(0, 32, (float)k * 4, (float)k * 4 + 4, line_at(0, 32, k == 4 ? 17.f : (float)k * 4 - 1), line_at(0, 32, (float)k * 4 + 2)); });
        within(32, 0, 48, 32, [&] { g.rect(32, 0, 16, 32, at(34, 10)); shade(32, 48, 0, 7, line_at(32, 48, 0), at(34, 10)); shade(32, 48, 24, 32, at(34, 10), line_at(32, 48, 30)); g.fig(oval(38.5f, 13.5f, 4, 4), at(38, 13)); });
        within(48, 0, 64, 32, [&] {
            g.rect(48, 0, 16, 16, at(48, 2)); g.fig(oval(56, 8, 7, 7), brown); g.fig(oval(56, 8, 6, 6), dark());
            g.rect(48, 16, 16, 8, at(50, 20)); g.rect(48, 16.6f, 16, 1.6f, at(50, 17)); g.rect(48, 23, 16, 1, brown);
            g.rect(48, 24, 16, 8, at(50, 28)); g.rect(48, 25, 16, 1.6f, at(50, 25)); g.rect(55, 24, 2.4f, 8, brown); g.rect(48, 31, 16, 1, brown);
        });
        auto drip = [&](float x, float top, float r, float down) { g.fig(gate(x, r + 1, top - r, down), brown); g.fig(oval(x, down, r + 1, r + 1), brown); };
        auto drop = [&](float x, float top, float r, float down) { g.rect(x - r, top, 2 * r, down - top, gold); g.fig(oval(x, down, r, r), gold); g.rect(x - r + 0.8f, top, 2 * r - 1.6f, down - top, cream); g.fig(oval(x, down, r - 0.8f, r - 0.8f), cream); };
        within(0, 32, 32, 64, [&] { // the door: icing runs over it, a mat of it below
            g.rect(0, 32, 32, 32, bread); g.rect(6.6f, 41, 19, 24, dark());
            for (float x : {4.4f, 27.6f}) { g.rect(x - 3.6f, 44, 7.2f, 21, brown); for (float y : {46.6f, 52.6f, 58.8f}) g.soft(x - 2.4f, y, 4.8f, 4.9f, 0.6f, bread); }
            g.fig({{6.4f, 33}, {15.4f, 39}, {14, 44}, {8, 47}}, brown); g.fig({{25.8f, 33}, {16.8f, 39}, {18, 44}, {24, 47}}, brown);
            for (float x : {6.4f, 25.6f}) { g.fig(oval(x, 42.8f, 3.4f, 3.4f), brown); g.fig(oval(x, 42.8f, 2.5f, 2.5f), bread); } for (float x : {9.4f, 22.6f}) g.fig(oval(x, 40.4f, 0.9f, 0.9f, 10), bread);
            solid({{7, 32}, {25, 32}, {24.6f, 35}, {19, 39.4f}, {19.6f, 47}, {12.4f, 47}, {13, 39.4f}, {7.4f, 35}}, brown);
            g.fig(oval(16, 47.8f, 4.2f, 4.6f), brown);
            for (float x : {3.4f, 28.6f}) { drip(x, 30, 3, 36.4f); drop(x, 30, 3, 36.4f); }
            solid({{7.2f, 31}, {24.8f, 31}, {23.8f, 34.4f}, {18.4f, 38.8f}, {18.8f, 46}, {13.2f, 46}, {13.6f, 38.8f}, {8.2f, 34.4f}}, gold); g.fig(oval(16, 47.6f, 3.5f, 3.9f), gold);
            solid({{8.4f, 31}, {23.6f, 31}, {22.8f, 34}, {17.5f, 38.2f}, {17.8f, 46}, {14.2f, 46}, {14.5f, 38.2f}, {9.2f, 34}}, cream); g.fig(oval(16, 47.4f, 2.6f, 3), cream);
            g.fig({{16, 57.6f}, {21.6f, 65}, {10.4f, 65}}, brown); g.fig({{16, 59}, {20.4f, 65}, {11.6f, 65}}, gold); g.fig({{16, 60.6f}, {19, 65}, {13, 65}}, cream);
        });
        within(32, 32, 64, 64, [&] {
            g.rect(32, 32, 32, 32, bread); shade(32, 64, 36, 47, crumb, bread);
            static const float RUN[][3] = {{37.4f, 3.2f, 41.4f}, {44.6f, 2.6f, 34}, {52.4f, 3.2f, 36}, {60.4f, 2.8f, 33.4f}};
            g.rect(32, 31, 32, 3.8f, brown);
            for (const auto& r : RUN) drip(r[0], 32, r[1], r[2]);
            for (const auto& r : RUN) drop(r[0], 30, r[1], r[2]);
            g.rect(32, 31, 32, 1.8f, icing);
            static const float CHIP[][3] = {{42.4f, 55.4f, 3.4f}, {35.4f, 59.4f, 2.4f}, {36.4f, 53.4f, 1.3f}, {59.4f, 51.4f, 3.3f}, {54.4f, 56.4f, 1.3f}, {60.4f, 58.4f, 2.4f}};
            for (const auto& c : CHIP) g.fig(oval(c[0], c[1], c[2], c[2]), brown);
        });
    }
    void pole() {
        const Rgb white = at(20, 2), blue = at(2, 5), red = at(10, 5);
        g.rect(0, 0, 64, 64, white);
        for (int k = 0; k < 7; k++) { g.rect(0, 3 + 9 * (float)k, 8, 5, blue); g.rect(8, 3 + 9 * (float)k + (k == 6), 9, 5, red); }
        solid({{23, 6}, {28.4f, 6}, {34, 11.4f}, {34, 6}, {37, 6}, {37, 23}, {32.4f, 23}, {27, 18}, {27, 23}, {23, 23}}, at(25, 10));
        solid({{48.6f, 6}, {60, 6}, {60, 9}, {56, 9}, {56.4f, 12}, {60, 18}, {60, 20.6f}, {57, 23}, {47, 23}, {47, 20}, {52, 20}, {52, 17.6f}, {47.4f, 12}, {47, 8}}, at(52, 10));
        for (int k = 0; k < 8; k++) shade(31, 64, 32 + (float)k * 4, 36 + (float)k * 4, line_at(32, 64, k ? 31 + (float)k * 4 : 32), line_at(32, 64, 35 + (float)k * 4 - (k == 7)));
    }
    void scientist() { // a white coat, a frown, a red tie, a badge with a two
        const Rgb white = at(10, 10), blue = at(40, 10), hood = at(5, 37), coat = at(8, 52), line = at(8, 45), red = at(31, 45), yellow = at(22, 50), brass = at(33, 55);
        g.rect(0, 0, 32, 32, white); g.rect(0, 0, 4, 4, at(1, 1)); g.rect(32, 0, 32, 32, blue);
        g.rect(0, 32, 64, 1, white); g.rect(0, 33, 64, 9, hood); g.rect(0, 42, 64, 1.2f, ink); g.rect(0, 43.2f, 64, 2, white); g.rect(0, 45, 64, 1.4f, line); g.rect(0, 46.4f, 64, 18, coat); g.rect(0, 62.6f, 64, 1.4f, line);
        lined({{20.6f, 43.8f}, {20, 46.4f}, {23, 48}, {30, 52.6f}, {32.4f, 52.4f}, {42.4f, 47.4f}, {43.6f, 45.4f}, {41.4f, 43}, {32, 41}}, 0.6f, white);
        solid({{18.6f, 32}, {44.6f, 32}, {40.6f, 34}, {40, 37.6f}, {41, 40.4f}, {43.6f, 42.6f}, {37.4f, 43}, {25.4f, 43}, {19.6f, 42.6f}, {22, 40.4f}, {23, 37.6f}, {22.4f, 34}}, white);
        for (float k : {-1.f, 1.f}) { // brows down to the middle, eyes under them
            const float x = 32;
            solid({{x + k * 7.6f, 33}, {x + k * 1.2f, 33}, {x + k * 1.2f, 35}, {x + k * 6.4f, 34.6f}}, dark());
            g.fig(oval(x + k * 2.9f, 37.8f, 1.7f, 3), dark()); g.fig(oval(x + k * 4.3f, 36.9f, 1.1f, 0.9f, 12), white);
        }
        g.fig({{25, 43}, {38.2f, 43}, {31.8f, 50.2f}}, red);
        g.rect(31.2f, 52, 1.6f, 12, line);
        g.rect(20.8f, 47, 7.4f, 9, ink); g.rect(21.8f, 48, 5.4f, 7, yellow); stroke({{23.2f, 49.6f}, {25.6f, 49.6f}, {25.6f, 51.4f}, {23.4f, 51.4f}, {23.4f, 53.4f}, {25.8f, 53.4f}}, 1.1f, at(24, 49));
        for (float y : {54.f, 59.f}) { g.fig(oval(34, y, 2, 2, 12), at(32, 53)); g.fig(oval(34, y, 1.3f, 1.3f, 12), brass); }
    }
    void bus() {
        const Rgb red = at(43, 3), white = at(5, 27), grey = at(5, 31), gold = at(10, 1 + 1), pale = at(10, 10), frame = at(3, 0 + 5), shine = at(20, 6), brown = at(10, 1);
        g.rect(0, 0, 64, 64, red);
        for (float y : {0.f, 31.f}) {
            g.rect(2, y + 0.8f, 37, 20.4f, ink); g.rect(3, y + 1.8f, 35, 18.4f, at(3, y ? 40.f : 9.f)); g.rect(4, y + 2.8f, 32, 16.4f, pale);
            for (float a : {4.f, 12.f}) { g.rect(5.4f, y + a - 0.2f, 29.2f, 6.4f, ink); g.rect(6, y + a, 28, 6, dark()); within(6, y + a, 34, y + a + 6, [&] { g.fig({{14, y + a + 6}, {19.6f, y + a + 6}, {25.6f, y + a}, {20, y + a}}, shine); g.fig({{21.4f, y + a + 6}, {23, y + a + 6}, {29, y + a}, {27.4f, y + a}}, shine); }); }
        }
        g.rect(0, 22, 40, 9, ink); g.rect(0, 22.8f, 40, 7.4f, white);
        for (float x : {6.f, 34.f}) { ringed(x, 58, 4, 4.2f, 1, white); }
        g.rect(16, 52.6f, 8, 10.4f, ink); g.rect(16.6f, 59.4f, 6.8f, 3, white);
        for (float x : {13.f, 25.f}) for (float y : {54.f, 56.f, 58.f, 60.f}) g.rect(x, y, 2, 1, at(14, 54));
        g.rect(41, 11, 11, 41, ink); g.rect(43, 13, 7.6f, 37.4f, white); // 104, on its side: up is to the right
        stroke({{43.8f, 20.2f}, {49.4f, 20.2f}, {47.4f, 17.8f}}, 1.9f, ink);
        { const Pts o = oval(46.6f, 29.6f, 3, 3.8f); Pts r = o; r.push_back(o[0]); stroke(r, 1.9f, ink); }
        stroke({{43.8f, 45.6f}, {49.6f, 45.6f}, {45.8f, 38.6f}, {45.8f, 48}}, 1.9f, ink);
        g.rect(52, 0, 10, 64, white); g.rect(52, 0, 1, 64, grey); g.rect(61, 0, 1, 64, grey);
        const float w = 2; // buddie, small letters
        auto ring = [&](float y) { Pts o = oval(56, y, 2.1f, 3, 16); o.push_back(o[0]); stroke(o, w, ink); };
        ring(6); stroke({{54, 2.8f}, {60, 2.8f}}, w, ink);
        stroke({{58.2f, 13.6f}, {55, 13.6f}, {54, 15}, {54, 17.6f}, {55, 19}, {58.2f, 19}}, w, ink); stroke({{54, 19.4f}, {57, 19.4f}}, w, ink);
        ring(26.6f); stroke({{54, 30}, {60, 30}}, w, ink); ring(38.6f); stroke({{54, 42}, {60, 42}}, w, ink);
        stroke({{54, 48.4f}, {57.4f, 48.4f}}, w * 1.3f, ink); g.fig(oval(60, 48.4f, 1.2f, 1.6f, 12), ink);
        stroke({{54.4f, 59.6f}, {53.9f, 57}, {54.6f, 54.4f}, {56.2f, 53.4f}, {57.8f, 54.4f}, {58.2f, 56.6f}, {57.4f, 58.6f}, {56, 59.2f}, {56, 54}}, w * 0.85f, ink);
    }
    void biplane() {
        const Rgb white = at(34, 2), black = at(42, 2), yellow = at(2, 43), gold = at(2, 42), green = at(2, 49), teeth = at(30, 40), rust = at(16, 55), red = at(17, 52);
        g.rect(0, 0, 64, 64, dark()); g.rect(0, 0, 4, 4, at(1, 1));
        for (int k = 0; k < 16; k++) g.rect(32 + 8 * (float)(k & 3), 8 * (float)(k >> 2), 8, 8, (k ^ k >> 2) & 1 ? black : white);
        within(0, 32, 64, 42, [&] { // a row of teeth
            solid({{12, 42}, {15, 38}, {16, 36.2f}, {18, 36.2f}, {20, 40.4f}, {21.6f, 40.4f}, {23, 37.4f}, {24.6f, 40.6f}, {29, 40.6f}, {31.4f, 37}, {33.4f, 40.6f}, {38, 40.6f}, {40, 37.4f}, {41.6f, 40.4f}, {43.4f, 40.4f}, {45, 36.2f}, {47, 36.2f}, {48.4f, 41}, {49.6f, 42}}, teeth);
            g.fig({{20.4f, 32}, {42.8f, 32}, {41, 34.8f}, {22.2f, 34.8f}}, teeth); g.fig({{23.6f, 31}, {39.6f, 31}, {37, 33.4f}, {26, 33.4f}}, dark());
            for (float x : {26.6f, 35.6f}) g.fig(oval(x, 36.6f, 0.9f, 0.9f, 10), teeth);
        });
        g.rect(0, 42, 64, 4, gold); g.rect(0, 43, 64, 2, yellow); g.rect(0, 45.4f, 64, 0.8f, ink); g.rect(0, 46, 64, 7, green); g.rect(0, 53, 64, 1, by(green, 0.5f));
        for (int k = 0; k < 2; k++) { const float x = 16.4f + 4 * (float)k, y = 43.6f + (float)k; g.rect(x, y, 4.4f, 15.4f, rust); g.rect(x + 0.7f, y + 0.4f, 3, 14.2f, yellow); g.rect(x + 0.7f, y + 7.4f, 3, 1.8f, red); g.rect(x + 0.7f, y + 10.4f, 3, 1.8f, red); }
    }
    void goal() { // a post in its team's colour
        const Rgb white = at(2, 33), blue = at(2, 40), line = at(2, 36);
        within(0, 32, 32, 64, [&] {
            g.rect(0, 32, 32, 32, white); g.rect(0, 35.8f, 32, 9.4f, line); g.rect(0, 37, 32, 7, blue);
            shade(0, 32, 58, 64, white, at(2, 63));
        });
    }

    // ---- Egypt: courses of stone, the sphinx's face
    void obelisk() {
        const Tones c = {at(4, 8), at(4, 2), at(4, 14)};
        g.rect(0, 0, 64, 16, c.body); g.rect(0, 0, 64, 1, at(4, 0)); g.rect(0, 1, 64, 3, at(4, 1)); g.rect(0, 1.9f, 64, 1.2f, c.pale); g.rect(0, 13, 64, 2.2f, at(4, 13)); g.rect(0, 15.1f, 64, 1.4f, ink); row(16, 28, c, {32}); row(28, 40, c, {23.5f, 41.5f}); row(40, 52, c, {32}); row(52, 64.4f, c, {19.5f, 44.5f});
    }
    void sphinx() {
        const Tones c = {at(12, 20), at(20, 12), at(9, 30)};
        const Rgb deep = at(8, 20), body = c.body, pale = at(44, 10);
        auto stone = [&](float x0, float y0, float x1, float y1) { block(x0, y0, x1, y1, {body, body, body}, 0.9f); g.rect(x1 - 3.6f, y0 + 1.6f, 1.6f, y1 - y0 - 3.4f, c.pale); };
        stone(-8, -10, 7.6f, 23.6f); stone(-8, 23.6f, 7.6f, 55.6f); stone(-8, 55.6f, 7.6f, 90); stone(7.6f, -10, 23.6f, 8); stone(7.6f, 8, 23.6f, 40); stone(7.6f, 40, 23.6f, 90);
        block(23.6f, -10, 80, 55.4f, {body, body, body}, 0.9f); g.rect(24, 23.5f, 8, 0.9f, ink);
        { float from = 23.6f; for (float x : {38.6f, 48.f, 57.6f, 80.f}) { block(from, 55.4f, x, 90, {body, body, body}, 0.9f); from = x; } }
        for (float side : {-1.f, 1.f}) { // the headcloth, its folds down both sides
            for (float y : {20.f, 23.f, 26.f, 29.f, 32.f, 35.f, 38.f, 41.f, 44.f}) g.rect(48 + side * 12 - 3, y - 0.9f, 6, 1.8f, at(48 + side * 12, y));
            Pts q = {{48 + side * 0.8f, 4}};
            for (int k = 0; k <= 10; k++) { const float a = 1.5707963f * (float)k / 10; q.push_back({48 + side * (0.8f + 14.6f * std::sin(a)), 4 + 13.6f * (1 - std::cos(a))}); }
            for (int k = 0; k <= 8; k++) { const float a = 1.5707963f * (1 - (float)k / 8); q.push_back({48 + side * (0.8f + 7.4f * std::sin(a)), 9 + 8.6f * (1 - std::cos(a))}); }
            solid(q, deep);
        }
        for (float y : {29.f, 32.f, 35.f, 38.f, 41.f, 44.f}) g.rect(45, y - 0.9f, 6, 1.8f, at(48, y));
        for (float x : {44.4f, 51.8f}) { g.fig(oval(x, 11.5f, 1.8f, 0.7f, 14), pale); g.fig(oval(x, 19.3f, 1.8f, 0.7f, 14), pale); g.fig(oval(x, 15.4f, 2.2f, 3.4f), deep); g.fig(oval(x - 1.7f, 14.6f, 1.5f, 1.2f, 14), body); g.fig(oval(x - 1.6f, 14.3f, 0.9f, 0.7f, 12), pale); }
        stroke({{41.2f, 20.4f}, {42.4f, 21.8f}, {45, 23.2f}, {48, 23.7f}, {51, 23.2f}, {53.6f, 21.8f}, {54.8f, 20.4f}}, 1.3f, deep);
    }

    // ---- Japan
    void pagoda() {
        const Rgb red = at(4, 5), low = at(4, 6), dusk = at(2, 7), roof = at(4, 13), night = at(4, 34), wall = at(4, 41), pale = at(4, 39), post = at(4, 22);
        g.rect(0, 0, 64, 64, night);
        g.rect(0, 0, 64, 7, low); g.rect(0, 0.9f, 64, 5.2f, red);
        for (float x = 0.6f; x < 64; x += 4) { g.fig({{x, 1}, {x + 3, 1}, {x + 1.5f, 3.4f}}, ink); g.rect(x + 0.2f, 4, 2.6f, 0.9f, ink); }
        g.rect(0, 6.8f, 64, 1.6f, dusk); g.rect(0, 8.6f, 64, 11, roof); g.rect(0, 19.4f, 64, 1, ink);
        for (float x = 5.6f; x < 66; x += 9) for (float side : {-1.f, 1.f}) stroke({{x + side * 3, 22.6f}, {x + side * 1.1f, 23}, {x + side * 1.1f, 27}, {x + side * 2.6f, 27.4f}}, 1.1f, post);
        g.rect(0, 29, 64, 1, pale);
        g.rect(0, 38, 64, 1, by(pale, 0.7f)); g.rect(0, 39, 64, 1.4f, pale); g.rect(0, 40.2f, 64, 24, wall);
        for (float x : {12.f, 32.f, 52.f}) { g.fig(gate(x, 9.6f, 42.4f, 65), ink); g.fig(gate(x, 8.7f, 43.3f, 65), night); }
    }
    void plaque() { // the one the player uncovers: a gold rail, red curtains in folds
        const Rgb stone = at(2, 60), red = at(3, 48), fold = at(10, 48), gold = at(10, 37), shine = at(10, 36), groove = at(1, 48);
        within(0, 32, 32, 64, [&] {
            g.rect(0, 32, 32, 32, stone); g.rect(1.2f, 38, 29.6f, 18.6f, ink); g.rect(1.2f, 56.4f, 29.6f, 0.8f, groove);
            for (int side = 0; side < 2; side++) {
                const float x = side ? 16.25f : 2;
                g.rect(x, 38, 13.75f, 17.4f, red);
                for (float k : {3.1f, 6.9f, 10.7f}) g.fig({{x + k - 0.5f, 38}, {x + k + 0.7f, 38}, {x + k + 1.1f, 55.4f}, {x + k - 0.9f, 55.4f}}, fold);
            }
            shade(2, 30, 38, 40.2f, mix(red, ink, 0.6f), fold);
            g.rect(0.6f, 34.4f, 30.8f, 4.8f, ink); g.rect(1.4f, 35.2f, 29.2f, 3.2f, gold); g.rect(1.4f, 35.5f, 29.2f, 0.9f, shine);
        });
    }
    void hut() { // ribs, a frame, an edge and rafters, a post
        const Rgb deep = at(2, 35), rib = at(2, 37), pale = at(2, 38), frame = at(12, 50), slot = at(14, 40), core = at(15, 36), band = at(23, 40), edge = at(24, 40), raft = at(29, 37), stone = at(18, 58);
        within(0, 32, 32, 64, [&] {
            g.rect(0, 32, 32, 32, stone);
            g.rect(0, 32, 11, 22, deep);
            for (float y : {28.4f, 33.4f, 38.4f, 43.4f, 48.4f}) { g.rect(0, y + 1.4f, 11, 3.2f, rib); for (float x = 0; x < 11; x += 2) g.rect(x, y + 4.4f, 1.1f, 1.1f, pale); }
            g.rect(11, 32, 11, 21, frame); g.rect(11, 32, 0.7f, 22, ink); g.rect(12.4f, 34.2f, 6.2f, 18, ink); g.rect(13.2f, 35, 4.6f, 16.4f, slot); g.rect(13.2f, 35, 1, 16.4f, at(13, 40)); g.rect(13.2f, 50.6f, 4.6f, 0.9f, at(13, 40)); for (float y = 36; y < 50; y += 2) g.rect(15, y, 1.2f, 1.1f, core);
            g.rect(21, 32, 5, 32, deep); g.rect(22, 32, 2, 32, band); g.rect(24, 32, 1.9f, 32, edge); g.rect(25.9f, 32, 6.1f, 32, deep);
            for (float y : {35.f, 43.f, 51.f, 59.f}) { g.rect(26, y, 6, 3.4f, at(26, y + 1)); g.rect(27.2f, y + 0.7f, 5, 2, raft); }
            g.rect(0, 53.4f, 16.6f, 11, ink); g.fill(Canvas::box(0, 54.2f, 8, 10), [&](float x, float) { return mix(at(0, 60), at(8, 60), x / 8); }); g.fill(Canvas::box(8, 54.2f, 8, 10), [&](float x, float) { return mix(at(8, 60), at(15, 60), (x - 8) / 8); });
        });
    }
    void lantern() {
        const Rgb blue = at(34, 33), low = at(34, 34), red = at(34, 40), gold = at(33, 40), yellow = at(32, 40), bar = at(40, 43), cross = at(47, 40);
        within(32, 32, 64, 64, [&] {
            g.rect(32, 32, 32, 32, dark());
            g.rect(32, 32, 32, 2.8f, low); g.rect(32, 32, 32, 1.4f, blue); g.rect(32, 61, 32, 3, low); g.rect(32, 62.4f, 32, 1.6f, blue);
            for (int side = 0; side < 2; side++) { const float x = side ? 61 : 32; g.rect(x - (side ? 0.8f : 0), 35, 3.8f, 26, ink); g.rect(x, 35, 3, 26, red); g.rect(side ? 62 : 32, 35, 2, 26, gold); g.rect(side ? 63 : 32, 35, 1, 26, yellow); }
            for (float y : {42.f, 52.f}) { g.rect(32, y - 0.8f, 32, 3.6f, ink); g.rect(34.4f, y, 27.2f, 2, bar); }
            g.rect(46.2f, 35, 3.6f, 26, ink); g.rect(47, 35.6f, 2, 24.6f, bar); for (float y : {42.f, 52.f}) g.rect(47, y, 2, 2, cross);
        });
    }

    // ---- totems: four carved faces under a band of zigzags
    void totem() {
        const Rgb grey = at(4, 3), line = at(1, 8), gold = at(2, 13), wood = at(2, 25), pale = at(6, 26), brown = at(9, 17), deep = at(6, 34), tooth = at(10, 31), olive = at(8, 21), slate = at(8, 45), chip = at(46, 6);
        g.rect(0, 0, 64, 16, grey);
        const Pts zig = {{-2, 14.4f}, {2.6f, 14.4f}, {14.6f, 1.8f}, {14.6f, 14.4f}, {18.6f, 14.4f}, {30.6f, 1.8f}, {30.6f, 17}};
        within(0, 0, 32, 16, [&] { stroke(zig, 4.6f, line); stroke(zig, 2.8f, gold); });
        within(32, 0, 64, 16, [&] { // here only the grooves are left, with chips of stone in them
            Pts z = zig;
            for (auto& p : z) p[0] += 32;
            stroke(z, 4.6f, line);
            static const float CHIP[][4] = {{35.6f, 12, 1.1f, 2}, {38.6f, 8.6f, 1.4f, 1.6f}, {43.4f, 4, 1.3f, 1.4f}, {46.6f, 2.4f, 1.1f, 1.6f}, {46.4f, 6.8f, 1, 1.6f}, {46.4f, 11.8f, 1, 1.8f}, {53.6f, 10, 2, 1.1f}, {57.6f, 6.6f, 1.6f, 1.2f}, {61, 2, 1.6f, 1.1f}, {62.6f, 8.6f, 0.9f, 1.8f}};
            for (const auto& k : CHIP) g.soft(k[0] - k[2], k[1] - k[3], 2 * k[2], 2 * k[3], 0.5f, chip);
        });
        for (float y : {16.f, 40.f}) { g.rect(0, y - 0.6f, 64, 24.6f, wood); g.rect(0, y - 0.7f, 64, 1.4f, ink); g.rect(0, y + 0.7f, 64, 1.1f, pale); g.rect(0, y + 22, 64, 1.6f, by(wood, 0.78f)); }
        g.rect(31.4f, 16, 1.2f, 48, by(wood, 0.6f)); g.rect(0, 63.2f, 64, 0.8f, ink);
        auto eye = [&](float x, float y, float rx, float ry, Rgb c) { g.fig(oval(x, y + 0.4f, rx + 1.3f, ry + 1.3f), pale); g.fig(oval(x, y, rx + 0.5f, ry + 0.5f), ink); g.fig(oval(x, y, rx, ry), brown); g.fig(oval(x, y, rx * 0.52f, ry * 0.62f, 14), c); };
        auto teeth = [&](std::initializer_list<float> at_x, float y0, float y1) { const float* x = at_x.begin(); for (size_t i = 0; i + 1 < at_x.size(); i++) { g.soft(x[i] + 0.4f, y0, x[i + 1] - x[i] - 0.8f, y1 - y0, 0.6f, tooth); } };
        for (float x : {8.5f, 23.4f}) { eye(x, 21.2f, 3, 4.1f, olive); eye(x, 45.2f, 3, 4.1f, slate); }
        { // a grin
            const Pts m = {{4, 28.6f}, {28, 28.6f}, {28, 32.6f}, {26.4f, 35.2f}, {23.6f, 36.2f}, {8.4f, 36.2f}, {5.6f, 35.2f}, {4, 32.6f}};
            g.fig({{3, 27.6f}, {29, 27.6f}, {29, 33}, {27, 36.4f}, {24, 37.6f}, {8, 37.6f}, {5, 36.4f}, {3, 33}}, pale); lined(m, 0.6f, deep); teeth({6.6f, 11.6f, 16.6f, 21.6f, 26}, 29, 33.2f);
        }
        { // its mouth turned down
            g.fig({{4, 61}, {28.4f, 61}, {29, 56.6f}, {27, 53}, {24, 51.4f}, {8, 51.4f}, {5, 53}, {3, 56.6f}}, pale); lined({{4, 60}, {28, 60}, {28, 56}, {26.4f, 53.4f}, {23.6f, 52.4f}, {8.4f, 52.4f}, {5.6f, 53.4f}, {4, 56}}, 0.6f, deep); teeth({6.6f, 11.6f, 16.6f, 21.6f, 26}, 55.4f, 59.6f);
        }
        g.rect(47.4f, 17, 1.2f, 10, by(wood, 0.78f)); g.rect(48.6f, 17, 1, 10, pale); // square eyes, two rows of teeth
        for (float x : {39.4f, 49.4f}) { g.soft(x - 1.2f, 18.8f, 9.6f, 7.6f, 2, pale); g.soft(x - 0.6f, 19, 8.4f, 6.4f, 1.6f, ink); g.soft(x, 19.6f, 7.2f, 5.2f, 1.2f, brown); g.soft(x + 1.3f, 21, 4.6f, 2.6f, 0.4f, at(43, 22)); }
        g.fig({{39, 27.4f}, {57, 27.4f}, {61, 32.4f}, {61, 37.8f}, {35, 37.8f}, {35, 32.4f}}, pale);
        lined({{40, 28.4f}, {56, 28.4f}, {60, 32.6f}, {60, 36.8f}, {36, 36.8f}, {36, 32.6f}}, 0.6f, deep); teeth({40, 45, 50, 55.6f}, 28.8f, 32.4f); teeth({38.6f, 43.2f, 48.4f, 53.4f, 58}, 33.6f, 36.6f);
        for (float x : {39.4f, 56.4f}) eye(x, 45.4f, 4.2f, 3, at(40, 45)); // wide eyes, a small mouth
        for (float x : {46.4f, 50.4f}) { g.soft(x - 1.3f, 43.8f, 2.6f, 4.8f, 0.8f, ink); g.soft(x - 0.6f, 44.6f, 1.2f, 3.2f, 0.4f, at(46, 46)); }
        g.fig({{39.4f, 60.6f}, {55.6f, 60.6f}, {55.6f, 54.6f}, {53, 52}, {42, 52}, {39.4f, 54.6f}}, pale); lined({{40.4f, 59.8f}, {54.6f, 59.8f}, {54.6f, 55}, {52.6f, 53}, {42.4f, 53}, {40.4f, 55}}, 0.6f, deep); teeth({41.4f, 44.4f, 47.5f, 50.6f, 53.8f}, 55.4f, 59.4f);
    }
    // ---- statues
    void marble() { // a fluted foot with shells; folds and curls; white
        const Rgb white = at(4, 40), stone = at(2, 0), flute = at(4, 10), mid = at(3, 10), shell = at(6, 1), deep = at(2, 31), light = at(46, 26), fold = at(38, 15), dim = at(62, 5);
        g.rect(0, 0, 64, 64, white);
        within(0, 0, 32, 32, [&] {
            g.rect(0, 0, 32, 32, at(16, 27)); for (float x : {3.6f, 11.6f, 19.6f, 27.6f}) { g.soft(x - 2.2f, 4, 4.4f, 23, 1.6f, mid); g.soft(x - 1.1f, 4, 2, 22, 0.9f, flute); }
            g.rect(0, 15, 32, 1, flute); g.rect(0, 28, 32, 3, stone); g.rect(0, 30.8f, 32, 1.2f, deep);
            Pts q = {{0, -1}, {32, -1}}; for (int k = 0; k <= 20; k++) { const float x = 32 - 1.6f * (float)k; q.push_back({x, 4.4f + 1.1f * std::cos((x - 7) * 6.2831853f / 17.4f)}); }
            Pts r = q; for (size_t i = 2; i < r.size(); i++) r[i][1] += 1.1f;
            for (const Pts* w : {&r, &q}) for (size_t i = 2; i + 1 < w->size(); i++) { const Pts& u = *w; g.fig({{u[i][0], -1}, {u[i][0], u[i][1]}, {u[i + 1][0], u[i + 1][1]}, {u[i + 1][0], -1}}, w == &r ? deep : stone); }
            for (float x : {7.f, 24.6f}) { g.fig(oval(x, 2.2f, 4.2f, 2, 18), ink); g.fig(oval(x, 2.2f, 3.6f, 1.5f, 18), shell); }
        });
        within(32, 0, 64, 32, [&] { // folds
            g.rect(32, 0, 32, 32, at(48, 29));
            auto drape = [&](std::initializer_list<std::array<float, 2>> p, float w, Rgb c) { Pts q; for (const auto& a : p) q.push_back(a); for (size_t i = 0; i < q.size(); i++) { const float k = 0.45f + 0.55f * std::sin(3.1415927f * ((float)i + 0.6f) / ((float)q.size() + 0.2f)); g.fig(oval(q[i][0], q[i][1], w * k, w * k, 14), c); } stroke(q, w, c); };
            drape({{32, 4}, {35, 4}, {39, 1}}, 4, dim); drape({{58, 1}, {61, 5}, {64, 7}}, 4, dim); drape({{40, 10}, {43, 12}, {47, 10}}, 3.6f, fold); drape({{37, 9}, {38, 15}, {36, 21}, {33, 24}}, 2.6f, fold);
            drape({{50, 7}, {51, 12}, {55, 16}}, 2.2f, fold); drape({{62, 10}, {57, 15}, {61, 18}, {64, 19}}, 2.4f, fold); drape({{53, 16}, {51, 22}, {48, 21}}, 2.6f, fold); drape({{44, 20}, {43, 25}, {46, 30}}, 2.4f, fold); drape({{53, 28}, {52, 32}}, 2.2f, fold); drape({{60, 29}, {63, 32}}, 2.2f, fold);
            drape({{43, 3}, {42.6f, 8}}, 2, light); drape({{53, 4}, {56, 8}, {55, 14}}, 3.4f, light); drape({{42, 17}, {39, 20}, {38, 23}}, 3.4f, light); drape({{45, 18}, {46, 24}, {49, 27}}, 2.6f, light); drape({{55, 18}, {55, 22}}, 3.4f, light);
        });
    }
    void stone_buddy() { // a buddy cut from stone: a frown, plates, a belt
        const Rgb stone = at(10, 10), mid = at(40, 5), low = at(58, 5), plate = at(20, 47), light = at(2, 54), panel = at(18, 42), belt = at(20, 51), eye = at(7, 41), shine = at(8, 42), clasp = at(11, 54);
        g.rect(0, 0, 64, 64, stone); g.rect(38, 0, 14, 11, mid); g.rect(52, 0, 12, 11, low);
        g.rect(0, 45, 64, 19, plate); g.rect(0, 44, 64, 1.2f, ink); g.rect(0, 45.2f, 64, 1, stone);
        g.rect(0, 35.4f, 26, 10, ink); g.rect(0, 36.2f, 25, 8.4f, by(panel, 0.72f)); g.rect(16.8f, 38.8f, 7.4f, 5.6f, panel); g.rect(0, 38.8f, 3, 5.6f, panel);
        g.fig({{4.8f, 37.4f}, {9.4f, 39.6f}, {9.4f, 44.2f}, {4.8f, 44.2f}}, eye); g.fig({{16, 37.4f}, {11.4f, 39.6f}, {11.4f, 44.2f}, {16, 44.2f}}, eye); // eyes under brows that meet
        g.rect(7.4f, 40, 1.6f, 3, shine); g.rect(14.4f, 38.8f, 1.4f, 3.6f, shine);
        g.fig({{5, 36.2f}, {16, 36.2f}, {12.2f, 39.8f}, {8.8f, 39.8f}}, at(10, 37)); g.rect(9.2f, 38.6f, 2.6f, 6, by(panel, 0.6f)); g.fig({{8, 44.4f}, {13, 44.4f}, {11.2f, 46.6f}, {9.8f, 46.6f}}, ink);
        g.rect(10, 45, 1.1f, 19, ink); g.rect(0, 50.2f, 64, 3.8f, ink); g.rect(0, 51, 64, 2, belt); g.rect(0, 54, 64, 1, light);
        g.soft(6.2f, 52.4f, 8.2f, 4.4f, 0.6f, ink); g.soft(7, 53, 6.6f, 3, 0.4f, clasp);
    }
    void phoenix() { const Rgb c = at(10, 10); g.rect(0, 0, 64, 64, dark()); g.rect(4, 4, 23, 23, c); }
    // ---- machines of the space stations
    void stripes(float x0, float x1, float y0, float y1, float period, float wide, float from, Rgb yellow) { // leaning to the right
        within(x0, y0, x1, y1, [&] { g.rect(x0, y0, x1 - x0, y1 - y0, dark()); const float h = y1 - y0; for (float x = from - 2 * period; x < x1; x += period) g.fig({{x, y1}, {x + wide, y1}, {x + wide + h, y0}, {x + h, y0}}, yellow); });
    }
    void porthole(float x0, float y0, float x1, float y1, float shift) { // dark glass with a slanting shine
        g.soft(x0 - 0.8f, y0 - 0.8f, x1 - x0 + 1.6f, y1 - y0 + 1.6f, (y1 - y0) / 2 + 0.6f, ink); g.soft(x0, y0, x1 - x0, y1 - y0, (y1 - y0) / 2, dark());
        const float h = y1 - y0;
        within(x0 + 1, y0, x1 - 1, y1, [&] { const Rgb blue = at(shift + 3.f, y1 - 2), light = at(shift + 7.f, y1 - 3); g.fig({{shift - 4, y1}, {shift + 9, y1}, {shift + 9 + h, y0}, {shift - 4 + h, y0}}, blue); g.fig({{shift + 1.6f, y1}, {shift + 5.4f, y1}, {shift + 5.4f + h, y0}, {shift + 1.6f + h, y0}}, flash() ? ink : mix(light, K_WHITE, 0.75f)); });
    }
    void reactor() { // the bolt of lightning, a mast, a panel
        const Rgb white = at(1, 2), yellow = at(16, 16), strut = at(47, 5), bar = at(46, 23), green = at(8, 34), rim = at(3, 33), steel = at(4, 54), pale = at(4, 41), low = at(4, 46), lamp = at(8, 36), rivet = at(8, 44);
        g.rect(0, 0, 64, 32, white);
        g.fig(oval(16, 16.4f, 11.6f, 11.6f, 32), ink);
        solid({{19, 6.6f}, {8, 17.8f}, {17.4f, 17.8f}, {14, 26.4f}, {25.4f, 15}, {16, 15}}, yellow);
        within(32, 0, 64, 32, [&] {
            g.fig({{44.8f, 1}, {51.2f, 1}, {61, 32.4f}, {35, 32.4f}}, ink); g.rect(47, 2.6f, 2, 30, strut);
            static const float BAR[][3] = {{8, 3.6f, 2.6f}, {15.4f, 6.4f, 2.8f}, {22.4f, 8.6f, 2.8f}, {29.4f, 10.8f, 2.8f}};
            for (const auto& b : BAR) { g.soft(48 - b[1], b[0], 2 * b[1], b[2], 1.2f, bar); g.rect(48 - b[1] + 1, b[0] + 0.5f, 2 * b[1] - 2, 0.9f, strut); g.rect(47, b[0] + 0.5f, 2, 1, white); }
            g.fig({{56, -1}, {65, -1}, {65, 23}, {63, 23}, {60, 11}}, at(62, 5));
        });
        g.rect(0, 32, 64, 9, ink); g.rect(0, 32, 64, 7.6f, green); g.rect(0, 32.8f, 64, 1.2f, white);
        for (float x = 4; x < 64; x += 8) { ringed(x, 37, 1.5f, 1.6f, 0.6f, lamp); g.fig(oval(x - 0.4f, 36.5f, 0.6f, 0.6f, 8), white); }
        for (int side = 0; side < 2; side++) {
            const float a = side ? 48.6f : 0, b = side ? 64 : 16;
            g.rect(a, 40.6f, b - a, 7.6f, ink); g.rect(a, 41.2f, b - a, 6.2f, low); g.rect(a, 41.2f, b - a, 1.3f, white);
            g.rect(side ? 51.8f : 0, 48.2f, 12.2f, 16, ink); g.rect(side ? 52.6f : 0, 49, 11.4f, 15, steel); g.rect(side ? 52.6f : 0, 49.6f, 11.4f, 1.3f, white);
            for (float x : {side ? 53.f : 4.f, side ? 60.f : 11.f}) { ringed(x, 45, 1.3f, 1.3f, 0.6f, rivet); }
            for (float y : {54.8f, 61.f}) ringed(side ? 56 : 8, y, 1.4f, 1.4f, 0.6f, rivet);
        }
        g.fig({{17, 40.6f}, {47, 40.6f}, {48.4f, 46}, {51.4f, 48}, {51.4f, 57}, {12.6f, 57}, {12.6f, 48}, {15.6f, 46}}, ink); g.fig({{18, 41.6f}, {46, 41.6f}, {47.4f, 46.6f}, {50.4f, 48.6f}, {50.4f, 56.6f}, {13.6f, 56.6f}, {13.6f, 48.6f}, {16.6f, 46.6f}}, green);
        g.soft(18.8f, 43.8f, 26.4f, 10.6f, 5, rim); g.soft(20.4f, 52.6f, 23.2f, 1.2f, 0.5f, white); porthole(20, 45, 44.4f, 51.8f, 25);
        stripes(13, 51, 57, 64, 9, 3.6f, 14, yellow);
        (void)pale;
    }
    void nuclear() { // the sign of radiation, bolts on white, a panel
        const Rgb white = at(34, 3), yellow = at(16, 5), steel = at(2, 45), pale = at(20, 38), green = at(10, 43), rim = at(14, 54), low = at(20, 39), rivet = at(3, 38), blue = at(40, 5), stripe = at(12, 61);
        g.rect(0, 0, 64, 32, white); g.rect(0, 0, 64, 1.2f, ink); g.rect(0, 30.4f, 64, 1.6f, ink);
        g.fig(oval(16, 16, 15, 15, 32), ink); g.fig(oval(16, 16, 4, 4, 20), yellow);
        for (float a : {-1.5707963f, 0.5235988f, 2.6179939f}) { Pts q; for (int k = 0; k <= 6; k++) { const float t = a + 1.0471976f * ((float)k / 6 - 0.5f); q.push_back({16 + 13 * std::cos(t), 16 + 13 * std::sin(t)}); } for (int k = 6; k >= 0; k--) { const float t = a + 1.0471976f * ((float)k / 6 - 0.5f); q.push_back({16 + 5.6f * std::cos(t), 16 + 5.6f * std::sin(t)}); } solid(q, yellow); }
        for (float x : {40.f, 56.f}) for (float y : {5.f, 16.f, 27.f}) { ringed(x, y, 2, 2, 0.9f, blue); g.fig(oval(x - 0.6f, y - 0.7f, 0.8f, 0.8f, 10), white); }
        g.rect(0, 32, 64, 32, steel); g.rect(0, 32, 64, 0.8f, ink); g.rect(0, 33, 64, 1.2f, pale);
        g.rect(7, 32.6f, 50, 32, ink); g.rect(8, 32.6f, 48, 7, pale); g.rect(8, 38.6f, 48, 1.2f, by(low, 0.8f)); g.rect(8, 40.8f, 48, 17.6f, green);
        for (float x : {14.f, 23.f, 32.f, 41.f, 50.f}) ringed(x, 36, 1.4f, 1.4f, 0.6f, rivet);
        for (float x : {3.f, 61.f}) for (float y : {38.f, 49.f, 60.f}) ringed(x, y, 1.4f, 1.4f, 0.6f, rivet);
        g.rect(31.4f, 40.8f, 1.3f, 17.6f, by(green, 0.5f)); g.rect(8, 48, 48, 1, by(green, 0.5f));
        g.soft(10.4f, 43.6f, 43.2f, 10.8f, 5.2f, rim); g.soft(12.4f, 52.7f, 39.2f, 1.2f, 0.5f, white); porthole(12, 45, 52, 52, 30);
        stripes(8, 56, 59, 64, 9, 4, 8, stripe);
    }
    void beacon(float to) { // grey casing, a green lamp with ribs, in the left or the right quarter
        const auto all = at; at = [all, to](float x, float y) { return all(x + to, y); }; const size_t from = g.to.all.size();
        const Rgb hood = at(4, 34), body = at(4, 55), mid = at(4, 41), glow = at(21, 38), dim = at(18, 41), edge = at(17, 38);
        within(0, 32, 32, 64, [&] {
            g.rect(0, 32, 32, 32, dark()); g.rect(0, 32, 12, 6, hood); g.rect(0, 38, 12, 5, mid); g.rect(0, 43, 12, 21, body);
            g.soft(18.4f, 35.6f, 7.2f, 26.6f, 3, dim);
            for (float y : {39.f, 43.f, 47.f, 51.f, 55.f, 59.f}) { g.soft(15.4f, y - 1.3f, 13.2f, 2.6f, 1.2f, edge); g.soft(18.2f, y - 1, 7.6f, 2, 1, glow); }
        });
        for (size_t i = from; i < g.to.all.size(); i++) for (Dot& d : g.to.all[i]) d.p.x += to;
    }
    void cage() { // a steel frame around a plate with holes
        const Rgb steel = at(20, 6), edge = at(2, 20), light = at(31, 6), plate = at(30, 20), rim = at(13, 20), shine = at(17, 18);
        g.rect(0, 0, 64, 64, ink); g.rect(0.8f, 0.8f, 62.4f, 62.4f, edge); g.rect(2.2f, 2.2f, 59.6f, 59.6f, steel);
        within(2.2f, 2.2f, 61.8f, 11, [&] { g.fig({{21, 2}, {29, 2}, {38, 11}, {30, 11}}, light); }); within(2.2f, 53, 61.8f, 61.8f, [&] { g.fig({{26, 53}, {34, 53}, {43, 62}, {35, 62}}, light); });
        within(2.2f, 2.2f, 11, 61.8f, [&] { g.fig({{2, 21}, {11, 30}, {11, 38}, {2, 29}}, light); }); within(53, 2.2f, 61.8f, 61.8f, [&] { g.fig({{53, 27}, {62, 36}, {62, 44}, {53, 35}}, light); });
        for (const auto& c : {std::array<float, 4>{1, 1, 11, 11}, {63, 1, 53, 11}, {1, 63, 11, 53}, {63, 63, 53, 53}}) stroke({{c[0], c[1]}, {c[2], c[3]}}, 1.2f, ink);
        g.rect(10.6f, 10.6f, 42.8f, 42.8f, ink); g.rect(12, 12, 40, 40, rim); g.rect(13.6f, 13.6f, 36.8f, 36.8f, plate);
        within(11.4f, 11.4f, 52.6f, 52.6f, [&] {
            for (int r = 0; r < 5; r++) for (int k = 0; k < 5 - !(r & 1); k++) {
                const float x = (r & 1 ? 14.f : r ? 18.f : 19.f) + 9 * (float)k, y = 16 + 8 * (float)r;
                g.fig(oval(x - 0.7f, y + 0.8f, 3.2f, 3.2f), shine); g.fig(oval(x, y, 3.1f, 3.1f), dark());
            }
        });
    }
    // ---- the great robot of the moon: eyes, plates, vents
    void robot_eyes() {
        const Rgb red = at(15, 20), amber = at(16, 20), yellow = at(20, 21), white = at(19, 18), lid = at(20, 28);
        g.rect(0, 0, 64, 32, dark());
        for (float side : {-1.f, 1.f}) {
            const float x = side < 0 ? 20.f : 44.f; auto to = [&](float a) { return x + side * a; };
            g.fig(oval(x, 27.6f, 4.4f, 2.2f), lid); g.fig({{to(6), 3}, {to(6), 28}, {to(-6), 28}, {to(-6), 14}}, red);
            g.fig(oval(x, 20, 4, 4), amber); g.fig(oval(x, 20, 3, 3.1f), yellow); g.fig(oval(x - side * -1.f, 19, 1.1f, 1.1f, 12), white);
        }
        for (int k = 0; k < 8; k++) shade(0, 64, 32 + 4 * (float)k, 36 + 4 * (float)k, line_at(0, 64, k ? 31 + 4 * (float)k : 32), line_at(0, 64, std::min(35 + 4 * (float)k, 62.f)));
    }
    void robot_plate(bool right) { // two plates with brass studs, a yellow one; the same turned round
        const Rgb steel = at(right ? 60 : 4, 30), light = at(right ? 43 : 20, 40), mid = at(right ? 44 : 19, 40), yellow = at(30, 40), rust = at(right ? 39 : 24, 40), stud = at(right ? 53 : 10, 6), shine = at(right ? 54 : 9, 9);
        auto X = [&](float x) { return right ? 64 - x : x; };
        auto box = [&](float x0, float y0, float x1, float y1, Rgb c) { g.rect(std::min(X(x0), X(x1)), y0, x1 - x0, y1 - y0, c); };
        box(0, 0, 64, 64, steel); box(19, 0, 21.6f, 64, mid); box(19.8f, 0, 21, 64, light); box(21.6f, 0, 25, 64, dark());
        box(25, 0, 64, 21, steel); box(25.6f, 0, 28, 20.4f, mid); box(26, 0, 27.2f, 20, light); box(26, 18, 64, 20.4f, mid); box(26, 19, 64, 20, light); box(24, 20.6f, 64, 23, dark());
        box(24, 23, 64, 64, rust); box(25.6f, 24.4f, 62.4f, 64, yellow);
        for (const auto& p : {std::array<float, 2>{10.4f, 9.4f}, {36.4f, 9.4f}, {10.4f, 54.4f}}) { ringed(X(p[0]), p[1], 3.5f, 3.5f, 0.9f, stud); g.fig(oval(X(p[0]) - 0.6f, p[1] - 0.6f, 2.1f, 2.1f, 14), shine); g.fig(oval(X(p[0]) - 1.1f, p[1] - 1.1f, 0.7f, 0.7f, 10), K_WHITE); }
    }
    void robot_vents() {
        const Rgb yellow = at(1, 1), rust = at(48, 30), steel = at(58, 30), mid = at(39, 6), shine = at(38, 7), white = at(46, 30);
        g.rect(0, 0, 64, 64, steel); g.rect(0, 0, 49, 64, yellow); g.rect(46, 0, 1.4f, 64, white); g.rect(47.6f, 0, 1.4f, 64, rust); g.rect(49, 0, 2.6f, 64, dark());
        for (float y : {16.f, 48.f}) g.fig(oval(16, y, 14, 14, 32), dark());
        for (float y : {8.4f, 24.4f, 40.4f, 56.4f}) { ringed(39.4f, y, 3.6f, 3.6f, 0.9f, mid); g.fig(oval(38.7f, y - 0.8f, 1.6f, 1.6f, 12), shine); }
    }
    void console() { // a frame of lamps around a screen; the lamps change with the palette
        const Rgb gold = at(16, 5), casing = at(13, 20);
        g.rect(0, 0, 64, 64, dark()); g.rect(0, 0, 14, 64, casing); g.rect(1.6f, 3, 10.8f, 61, by(casing, 0.6f)); g.rect(2.8f, 4.6f, 8.4f, 60, dark());
        g.frame(16.5f, 1.5f, 45, 37, 1.1f, gold);
        auto lamp = [&](float x, float y) { g.soft(x, y, 5, 5, 0.7f, at(x, y)); g.soft(x + 1, y + 1, 3, 3, 0.4f, at(x + 1, y + 1)); g.rect(x + 2, y + 2, 1, 1, at(x + 2, y + 2)); };
        for (int k = 0; k < 7; k++) { lamp(18 + 6 * (float)k, 3); lamp(18 + 6 * (float)k, 27); }
        for (float y : {9.f, 15.f, 21.f}) { lamp(18, y); lamp(54, y); }
        g.rect(25, 9, 27, 16, gold); g.rect(26, 10, 25, 14, at(26, 11)); g.rect(27, 11, 23, 12, at(27, 12)); g.rect(28, 12, 21, 10, dark());
        static const float DOT[][2] = {{29, 13}, {42, 13}, {46, 13}, {31, 15}, {33, 14}, {37, 14}, {39, 14}, {42, 15}, {45, 15}, {33, 16}, {37, 16}, {29, 17}, {42, 17}, {35, 18}, {38, 18}, {46, 18}, {31, 19}, {42, 19}, {29, 20}, {33, 20}, {38, 20}, {45, 20}};
        for (const auto& d : DOT) g.fig(oval(d[0] + 0.5f, d[1] + 0.5f, 0.55f, 0.55f, 10), at(d[0], d[1]));
        for (float x : {21.5f, 34.5f, 46.5f, 57.5f}) { g.fig(oval(x, 47.5f, 4.6f, 4.6f), at(x - 4, 47)); g.fig(oval(x, 47.5f, 3, 3), at(x, 47)); }
        g.rect(17, 56, 8, 8, at(20, 60)); g.rect(25, 56, 8, 8, at(28, 60)); g.rect(33, 56, 8, 8, at(36, 60)); g.frame(45.5f, 56.5f, 15, 12, 1, at(45, 60));
    }

    // ---- office towers: mouldings, panes with a slanting shine, a gate
    void roll(float y0, float y1, float x0 = 0, float x1 = 64) { // a round moulding, white along its middle
        const Rgb low = at(4, 12), mid = at(4, 14), white = at(4, 16);
        const float h = y1 - y0;
        g.rect(x0, y0, x1 - x0, h, ink); g.rect(x0, y0 + 0.7f, x1 - x0, h - 1.4f, low); g.rect(x0, y0 + h * 0.2f, x1 - x0, h * 0.6f, mid); g.rect(x0, y0 + h * 0.34f, x1 - x0, h * 0.32f, white);
    }
    void pane(float y, float from) { // `from`: where the picture's own one begins
        const Rgb line = at(1, from + 5), white = at(20, from + 2), glass = at(10, from + 10), blue = at(20, from + 24), mid = at(23, from + 24), pale = at(27, from + 21), shine = at(30, from + 17);
        g.rect(0, y, 64, 32, ink); g.rect(1, y + 0.8f, 62, 30.4f, line); g.rect(2.8f, y + 4.6f, 58.4f, 25.6f, glass); g.rect(3.4f, y + 1.8f, 57.2f, 1.2f, white);
        auto band = [&](float a, float b, Rgb c) { g.fig({{a, y + 30.2f}, {b, y + 30.2f}, {b + 13, y + 4.6f}, {a + 13, y + 4.6f}}, c); };
        band(16, 33, blue); band(19, 31, mid); band(21.6f, 28.6f, pale); band(23.8f, 26.4f, shine);
    }
    void tower_top() {
        const Rgb yellow = at(4, 2);
        g.rect(0, 0, 64, 32, yellow); g.rect(0, 8.4f, 64, 2.4f, at(4, 9)); roll(10.6f, 21.4f); roll(20.8f, 31.8f); g.rect(0, 31.2f, 64, 1, ink); pane(32, 32);
    }
    void tower_roof() {
        const Rgb yellow = at(2, 2), white = at(20, 5), line = at(20, 7), pale = at(10, 12), low = at(53, 53);
        g.rect(0, 0, 64, 64, yellow);
        g.soft(4.6f, 4.6f, 54.4f, 54.4f, 5, ink); g.soft(5.2f, 5.2f, 53.2f, 53.2f, 4.5f, white); g.soft(6.4f, 6.4f, 50.8f, 50.8f, 3.6f, line); g.soft(7.4f, 7.4f, 48.8f, 48.8f, 2.8f, ink);
const Rgb tone[] = {pale, at(24, 14), at(33, 33), at(52, 40), low};
        within(8, 8, 55.6f, 55.6f, [&] { for (int k = 0; k < 4; k++) { const float a = 16 + 24 * (float)k, b = a + 24; g.fill({{a, 0}, {b, 0}, {b - 64, 64}, {a - 64, 64}}, [&](float x, float y) { return mix(tone[k], tone[k + 1], x + y > a + 12 ? 1.f : 0.f); }); } });
    }
    void tower_wall() {
        const Rgb yellow = at(10, 52), white = at(10, 45), deep = at(10, 63), edge = at(10, 43);
        pane(0, 0); roll(31.6f, 41.8f);
        g.rect(0, 41.4f, 64, 23, ink);
        for (float x : {-2.f, 32.9f}) { g.rect(x, 42.4f, x < 0 ? 33.2f : 33, 20.8f, edge); g.rect(x, 43.6f, x < 0 ? 32.4f : 33, 18.4f, yellow); g.rect(x < 0 ? 0 : 35, 45, x < 0 ? 29.6f : 29, 1.2f, white); g.rect(x, 62, 33, 1.2f, deep); }
    }
    void tower_door() {
        const Rgb yellow = at(12, 20), tan = at(12, 12), brown = at(9, 20), white = at(4, 20), side = at(1, 30), hall = at(32, 30), s1 = at(32, 49), s2 = at(32, 52), s3 = at(32, 55), low = at(32, 62), top = at(32, 59);
        g.rect(0, 0, 64, 64, ink); g.soft(0.8f, 0.8f, 62.4f, 9.4f, 3.4f, at(20, 2)); g.soft(1.8f, 2.4f, 60.4f, 6.2f, 2.6f, at(20, 3)); g.soft(2.8f, 3.8f, 58.4f, 3.4f, 1.4f, at(20, 5));
        g.rect(9, 11, 46, 54, tan); g.rect(11.4f, 14, 41.2f, 51, yellow);
        for (float x : {0.f, 54.6f}) { g.rect(x, 11, 9.4f, 54, ink); g.rect(x, 11.8f, 8.8f, 54, side); g.rect(x + (x > 0 ? 1.2f : 0.8f), 12.6f, 6.6f, 54, yellow); g.rect(x + (x > 0 ? 4.4f : 4), 13, 1.2f, 49, white); }
        g.rect(9, 11, 0.8f, 54, brown); g.rect(54.2f, 11, 0.8f, 54, brown);
        g.fig(gate(32, 17.4f, 14.6f, 60), brown); g.fig(gate(32, 16.6f, 15.4f, 60), ink); g.fig(gate(32, 16, 16, 60), hall);
        g.fig({{19, 48}, {45, 48}, {46, 51.2f}, {18, 51.2f}}, s1); g.fig({{18, 51}, {46, 51}, {47, 54.2f}, {17, 54.2f}}, s2); g.fig({{17, 54}, {47, 54}, {47.4f, 57}, {16.6f, 57}}, s3);
        g.soft(9.6f, 56.4f, 44.8f, 14, 4, ink); g.soft(10.6f, 57.2f, 42.8f, 14, 3.4f, low); g.rect(14.6f, 58.8f, 34.8f, 2, top);
    }

    // ---- the teams' bases, one of each world's: battlements, bricks, a door with a keyhole
    using Row = std::vector<std::array<float, 2>>;
    void lip(const Row& w, float x0, float far, Rgb fill, Rgb line) { // sand, snow or grass that hangs over a wall (far above it) or lies at its foot (far below)
        for (float d : {1.f, 0.f}) for (size_t i = 0; i + 1 < w.size(); i++) { // the line first
            const float s = far < w[i][1] ? d : -d;
            g.fig({{x0 + w[i][0], far}, {x0 + w[i][0], w[i][1] + s}, {x0 + w[i + 1][0], w[i + 1][1] + s}, {x0 + w[i + 1][0], far}}, d > 0 ? line : fill);
        }
    }
    static Row hanging(float y) { return {{0, y + 3}, {2, y + 1.8f}, {4, y + 1.2f}, {6, y + 1.9f}, {9, y + 2}, {11, y + 3}, {14, y + 2.7f}, {15, y + 2.2f}, {17, y + 3.7f}, {20, y + 4.1f}, {22, y + 3.4f}, {24, y + 2}, {29, y + 1.9f}, {31, y + 2.9f}, {32, y + 3}}; }
    static Row lying(float y) { return {{0, y + 1.2f}, {3, y + 2.4f}, {9, y + 2.2f}, {11, y + 0.4f}, {15, y + 0.3f}, {17, y + 1.9f}, {20, y + 1.5f}, {23, y + 1.5f}, {25, y + 2.6f}, {28, y + 2.2f}, {30, y + 1.1f}, {32, y + 1.1f}}; }
    void bricks(Rgb body, Rgb dark) { // the upper right quarter
        const Tones c = {body, body, dark};
        within(32, 0, 64, 32.6f, [&] { g.rect(32, 0, 32, 32, ink); row(0, 8, c, {48.5f}, 28, 68); row(8, 16, c, {40.5f, 56.5f}, 28, 68); row(16, 24, c, {48.5f}, 28, 68); row(24, 34, c, {40.5f, 56.5f}, 28, 68); });
    }
    void keyhole(float x, float y, Rgb rim) {
        g.fig(oval(x, y + 0.3f, 4.6f, 4.7f), rim); g.fig({{x - 1.8f, y}, {x + 1.8f, y}, {x + 1.9f, y + 6}, {x + 3.1f, y + 8.4f}, {x + 3.1f, y + 12}, {x - 3.1f, y + 12}, {x - 3.1f, y + 8.4f}, {x - 1.9f, y + 6}}, rim);
        g.fig(oval(x, y, 3.7f, 3.8f), dark()); g.fig({{x - 1.1f, y}, {x + 1.1f, y}, {x + 1.2f, y + 6}, {x + 2.2f, y + 8.6f}, {x + 2.2f, y + 10.8f}, {x - 2.2f, y + 10.8f}, {x - 2.2f, y + 8.6f}, {x - 1.2f, y + 6}}, dark());
    }
    void arch(Rgb stone, Rgb door, Rgb rim) { // a ring of stones on two piles of them
        auto piece = [&](float a0, float a1, float in, float out, float grow, Rgb c) {
            Pts q;
            for (int k = 0; k <= 5; k++) { const float a = (a0 - grow + (a1 - a0 + 2 * grow) * (float)k / 5) * 0.0174533f; q.push_back({32 + (out + grow * 0.2f) * std::cos(a), 49 + (out + grow * 0.2f) * std::sin(a)}); }
            for (int k = 5; k >= 0; k--) { const float a = (a0 - grow + (a1 - a0 + 2 * grow) * (float)k / 5) * 0.0174533f; q.push_back({32 + (in - grow * 0.2f) * std::cos(a), 49 + (in - grow * 0.2f) * std::sin(a)}); }
            solid(q, c);
        };
        static const float STONE[][4] = {{187, 220, 8.8f, 14.2f}, {224, 249, 8.8f, 14.6f}, {254, 286, 8.8f, 16.4f}, {291, 316, 8.8f, 14.6f}, {320, 353, 8.8f, 14.2f}};
        for (float x : {16.8f, 39.8f}) g.rect(x, 48, 7.4f, 17, ink);
        for (const auto& k : STONE) piece(k[0], k[1], k[2], k[3], 4, ink);
        for (const auto& k : STONE) piece(k[0], k[1], k[2], k[3], 0, stone);
        for (float x : {17.8f, 40.6f}) for (float y : {48.4f, 52.4f, 58.4f}) g.soft(x, y, 5.6f, y < 50 ? 3 : y < 55 ? 5 : 8, 0.8f, stone);
        g.fig(gate(32, 8.2f, 40.6f, 65), ink); g.fig(gate(32, 7.2f, 41.6f, 65), door); keyhole(32, 48.4f, rim);
    }
    void sand_fort() {
        const Rgb sand = at(4, 28), line = at(4, 39), blue = at(14, 8), deep = at(14, 14), shine = at(4, 41);
        const Tones c = {blue, blue, deep}, top = {blue, shine, deep};
        within(0, 0, 32, 32.6f, [&] { g.rect(0, 0, 32, 32, ink); for (const auto& x : {std::array<float, 2>{-4, 6.6f}, {10.8f, 21.4f}, {25.4f, 36}}) block(x[0], -2, x[1], 15.4f, c); row(15.6f, 23.8f, top, {8.4f, 24.4f}, -4, 36); lip(hanging(0), 0, -1, sand, line); g.rect(0, 24, 32, 9, sand); });
        bricks(at(36, 3), at(36, 6)); within(32, 0, 64, 32.6f, [&] { lip(lying(28), 32, 33, sand, line); });
        within(0, 32.55f, 64, 64.4f, [&] {
            g.rect(0, 32, 64, 33, ink);
            for (int k = 0; k < 2; k++) { auto stone = [&](float a, float b, float y0, float y1) { block(k ? 64 - b : a, y0, k ? 64 - a : b, y1, top); }; stone(-4, 5.4f, 40.4f, 48); stone(-4, 5.4f, 48, 55.6f); stone(-4, 10, 56, 68); stone(10.6f, 19, 40.4f, 68); }
            g.rect(0, 32, 64, 5.4f, sand); g.rect(0, 37.2f, 64, 2.4f, line); arch(sand, at(27, 50), at(30, 60));
        });
    }
    void snow_fort() {
        const Rgb snow = at(4, 28), line = at(0, 3), blue = at(4, 8), deep = at(4, 14), shine = at(16, 14), ice = at(16, 20), white = at(16, 18);
        auto hole = [&](float x, float y) { g.fig(oval(x, y + 0.9f, 5.8f, 5.7f), shine); g.fig({{x - 7, y - 7}, {x + 7, y - 7}, {x + 7, y + 0.6f}, {x - 7, y + 0.6f}}, blue); g.fig(oval(x, y, 4.7f, 4.7f), dark()); };
        within(0, 0, 32, 32.6f, [&] { g.rect(0, 0, 32, 32, blue); g.rect(0, 13.6f, 32, 2, deep); hole(16.4f, 8.8f); g.rect(0, 15.4f, 32, 9, ink); row(15.8f, 24, {ice, white, at(16, 22)}, {6.5f, 25.6f}, -4, 36); lip(hanging(0), 0, -1, snow, line); g.rect(0, 24, 32, 9, snow); });
        bricks(at(36, 3), at(36, 6)); within(32, 0, 64, 32.6f, [&] { lip(lying(28), 32, 33, snow, line); });
        within(0, 32.55f, 64, 64.4f, [&] {
            g.rect(0, 32, 64, 33, blue);
            for (float x : {0.f, 46.4f}) { g.rect(x, 41, 17.6f, 1, at(4, 41)); g.rect(x, 57, 17.6f, 1, at(4, 41)); hole(x > 0 ? 55.6f : 8.4f, 48.2f); g.rect(x, 38, 17.6f, 1.4f, deep); g.rect(x, 39.4f, 17.6f, 1.2f, ink); g.rect(x, 53.6f, 17.6f, 1.4f, deep); g.rect(x, 55, 17.6f, 1.2f, ink); }
            for (float x : {0.f, 32.f}) { lip(hanging(32), x, 31, snow, line); lip(lying(59), x, 66, snow, line); }
            arch(snow, at(27, 50), at(30, 60));
        });
    }
    void grass_fort() {
        const Rgb grass = at(4, 28), line = at(0, 3), stone = at(4, 11), deep = at(4, 14), shine = at(4, 16), wood = at(28, 44), edge = at(26, 50);
        const Tones c = {stone, shine, deep};
        within(0, 0, 32, 32.6f, [&] { g.rect(0, 0, 32, 32, dark()); block(-4, -4, 36, 7.6f, {stone, stone, deep}); block(-4, 7.4f, 8.6f, 15.8f, c); block(24.4f, 7.4f, 36, 15.8f, c); g.rect(8.6f, 13.2f, 7, 3, deep); g.rect(17.4f, 13.2f, 7, 3, deep); row(15.6f, 23.8f, c, {16.5f}, -4, 36); lip(hanging(0), 0, -1, grass, line); g.rect(0, 24, 32, 9, grass); });
        within(32, 0, 64, 32.6f, [&] { // the grain of a sawn trunk
            const Rgb bark = at(33, 10), tan = at(36, 16), pale = at(41, 16), core = at(48, 15);
            g.rect(32, 0, 32, 32, bark);
            for (const auto& k : {std::array<float, 3>{13.4f, 19, 1}, {9.8f, 17.6f, 0}, {8.2f, 16, 2}, {6.2f, 14, 0}, {5, 12.4f, 2}, {3.1f, 9.8f, 0}, {2, 7.6f, 3}}) g.fig(oval(48, 15, k[0], k[1], 28), k[2] < 1 ? by(bark, 0.8f) : k[2] < 2 ? tan : k[2] < 3 ? pale : core);
            lip(lying(28), 32, 33, grass, line);
        });
        within(0, 32.55f, 64, 64.4f, [&] {
            g.rect(0, 32, 64, 33, dark());
            block(-4, 30, 32, 40.4f, {stone, stone, deep}); block(32, 30, 68, 40.4f, {stone, stone, deep});
            block(-4, 40.4f, 8.4f, 48, c); block(-4, 48, 8.4f, 55.8f, c); block(56.4f, 40.4f, 68, 48, c); block(56.4f, 48, 68, 55.8f, c); g.rect(8.6f, 54, 7.4f, 3, deep); g.rect(48.8f, 54, 7.4f, 3, deep);
            block(-4, 56, 16.4f, 68, c); block(48.4f, 56, 68, 68, c); block(16.4f, 40.4f, 24.6f, 68, c); block(40.4f, 40.4f, 48.4f, 68, c);
            g.rect(24.6f, 40.4f, 15.8f, 25, ink); g.rect(25.4f, 41.2f, 14.2f, 25, edge); g.rect(26.4f, 42.2f, 12.2f, 25, wood); keyhole(32.5f, 48.4f, at(29, 60));
            for (float x : {0.f, 32.f}) lip(hanging(32), x, 31, grass, line);
        });
    }
    void pagoda_fort() {
        const Rgb slate = at(4, 28), rib = at(3, 6), mid = at(5, 6), night = at(0, 6), red = at(34, 2), bright = at(8, 19), deep = at(8, 23), low = at(8, 21), grey = at(12, 52), ceiling = at(20, 38), pillar = at(3, 50), shade_ = at(9, 43);
        within(0, 0, 32, 32.6f, [&] {
            g.rect(0, 0, 32, 32, night); for (float x = 0.8f; x < 32; x += 6) { g.rect(x, 0, 4.6f, 15.4f, mid); g.rect(x + 1.4f, 0, 2, 14.2f, rib); }
            g.rect(0, 15.8f, 32, 8.4f, ink); g.rect(0, 16.8f, 32, 5, low); g.rect(0, 18.6f, 32, 1.8f, bright); g.rect(0, 21.8f, 32, 2, deep); g.rect(0, 24, 32, 9, slate);
        });
        within(32, 0, 64, 32.6f, [&] {
            g.rect(32, 0, 32, 32, dark()); g.rect(32, 0, 32, 5.6f, red); g.fig({{43.6f, 6}, {45, 3}, {47, 1.8f}, {49.4f, 1.8f}, {51.2f, 3}, {52.6f, 6}}, deep);
            for (float x = 33.6f; x < 64; x += 4) g.rect(x, 17, 1.7f, 6, deep);
            g.rect(46, 4, 4, 28, deep); g.rect(47, 4.4f, 2, 28, red);
            for (float y : {8.f, 15.f, 22.f, 29.f}) { g.rect(32, y - 0.5f, 32, 4, ink); g.rect(32, y, 32, 3, deep); g.rect(32, y + 0.4f, 32, 1.5f, red); }
        });
        within(0, 32.55f, 64, 64.4f, [&] {
            g.rect(0, 32, 64, 33, shade_); g.rect(8, 36.8f, 48, 3.4f, ink); g.rect(8, 37.6f, 48, 2, ceiling);
            for (float x : {16.f, 32.f, 48.f}) g.fig({{x - 7.8f, 39.4f}, {x + 7.8f, 39.4f}, {x + 6.4f, 38.6f}, {x - 6.4f, 38.6f}}, ink);
            for (float x : {16.2f, 48.4f}) lined({{x - 7.4f, 66}, {x - 7.4f, 46.4f}, {x - 5.4f, 43.8f}, {x - 1.6f, 42.8f}, {x - 1, 40.4f}, {x + 1, 40.4f}, {x + 1.6f, 42.8f}, {x + 5.2f, 43.8f}, {x + 7.2f, 46.4f}, {x + 7.2f, 66}}, 0.7f, grey);
            g.rect(7, 32, 50, 5.4f, ink); g.rect(7, 32, 50, 4.6f, low); g.rect(7, 32.6f, 50, 2, bright); g.rect(7, 35.6f, 50, 1.2f, deep);
            for (float x : {0.f, 57.4f}) { g.rect(x - 1, 32, 8.4f, 33, ink); g.rect(x, 33, 6.6f, 33, pillar); g.rect(x, 33, 6.6f, 1.6f, slate); }
            g.fig(gate(32, 8, 41, 65), ink); g.fig(gate(32, 7, 42, 65), at(27, 50)); keyhole(32, 49, at(30, 60));
        });
    }
    void station() { // a base of the space maps: bands of steel, vents, the bolt, a window, the ball
        const Rgb pale = at(4, 1), teal = at(4, 3), light = at(4, 6), grey = at(4, 10), body = at(1, 18), white = at(2, 14), green = at(12, 20), post = at(10, 18);
        auto bands = [&](float x, float y) { g.rect(x, y, 32, 32, body); g.rect(x, y, 32, 3.2f, pale); g.rect(x, y + 3, 32, 1.6f, teal); g.rect(x, y + 4.4f, 32, 1.1f, ink); g.rect(x, y + 5.5f, 32, 7, grey); g.rect(x, y + 5.6f, 32, 2.2f, light); g.rect(x, y + 12, 32, 1, ink); };
        auto rail = [&](float x, float y) { g.rect(x, y + 28.4f, 32, 0.9f, ink); g.rect(x, y + 29.4f, 32, 1.4f, teal); g.rect(x, y + 30.6f, 32, 1.6f, pale); };
        within(0, 0, 32, 32.6f, [&] {
            bands(0, 0); for (float x : {0.f, 26.f}) g.rect(x, 14, x > 0 ? 6 : 5, 1.2f, white); g.rect(0, 22, 2, 1.1f, white); g.rect(29, 22, 3, 1.1f, white);
            lined({{4, 28.6f}, {4, 20.6f}, {8, 16}, {8, 13}, {23, 13}, {23, 16}, {27.6f, 20.6f}, {27.6f, 28.6f}}, 0.9f, dark());
            g.rect(8, 13, 15, 16, green); for (float x : {9.2f, 14.4f, 19.6f}) g.rect(x, 14, 2.4f, 18, post); rail(0, 0); for (float x : {9.2f, 14.4f, 19.6f}) g.rect(x, 14, 2.4f, 17, white);
        });
        within(32, 0, 64, 32.6f, [&] {
            bands(32, 0); g.rect(32, 14, 6, 1.2f, white); g.rect(58.6f, 14, 6, 1.2f, white); g.rect(61, 22, 3, 1.1f, white);
            lined({{35, 28.6f}, {35, 20.6f}, {39.8f, 16.4f}, {40.4f, 13}, {55.4f, 13}, {56, 16.4f}, {60.4f, 20.6f}, {60.4f, 28.6f}}, 0.9f, teal);
            lined({{37.4f, 27.8f}, {37.4f, 21.4f}, {41.4f, 16.6f}, {43, 14.2f}, {53, 14.2f}, {54.6f, 16.6f}, {58.4f, 21.4f}, {58.4f, 27.8f}}, 0.4f, white);
            g.fig(oval(47.5f, 21.2f, 5.6f, 5.6f, 24), ink); solid({{49.4f, 16.6f}, {42.6f, 21.9f}, {47, 21.9f}, {45.4f, 26.4f}, {52.2f, 20.7f}, {47.9f, 20.7f}}, at(49, 21)); rail(32, 0);
        });
        within(0, 32, 32, 64, [&] {
            bands(0, 32); g.rect(0, 45.6f, 32, 1.4f, white); g.rect(0, 47, 32, 1, pale); g.rect(0, 54, 2, 1.1f, white); g.rect(29.4f, 54, 3, 1.1f, white);
            const Pts w = {{4, 60}, {4, 52.6f}, {7.4f, 48.6f}, {24.6f, 48.6f}, {27.6f, 52.6f}, {27.6f, 60}};
            lined(w, 0.9f, dark());
            within(4, 48.6f, 24.6f, 60, [&] { const Rgb d = at(9, 53), c = at(19, 49), s = at(17, 51); auto band = [&](float a, float b, Rgb t) { g.fig({{a, 60}, {b, 60}, {b + 10.4f, 48.6f}, {a + 10.4f, 48.6f}}, t); }; band(3, 14.6f, d); band(5, 12.6f, c); band(8, 9.8f, s); });
            rail(0, 32);
        });
        within(32, 32, 64, 64, [&] {
            const Rgb ball = at(42, 50); g.rect(32, 32, 32, 32, pale);
            for (int k = 0; k < 4; k++) { const float c = k == 0 ? 1.f : k == 2 ? -1.f : 0, d = k == 1 ? 1.f : k == 3 ? -1.f : 0; for (float w : {2.f, 1.f}) g.fig({{47.5f + c * 7 - d * w, 48 + d * 7 - c * w}, {47.5f + c * 7 + d * w, 48 + d * 7 + c * w}, {47.5f + c * (12 + w) + d * w * 0.6f, 48 + d * (12 + w) + c * w * 0.6f}, {47.5f + c * (12 + w) - d * w * 0.6f, 48 + d * (12 + w) - c * w * 0.6f}}, w > 1.5f ? ball : ink); }
            g.fig(oval(47.5f, 48, 8.2f, 8.2f, 26), ink); g.fig(oval(47.5f, 48, 7.3f, 7.3f, 26), ball); g.fig(oval(46, 46.4f, 3.4f, 3.4f), pale); g.fig(oval(45.6f, 46.2f, 2.5f, 2.6f), white);
        });
    }
};
