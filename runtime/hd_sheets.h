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
};
