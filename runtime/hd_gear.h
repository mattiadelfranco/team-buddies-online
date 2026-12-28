// hd_gear.h - the HD look of what a battle's things wear and fire: the special boots, the big missiles; and the panes of the lantern
// that is out. Drawn like the rest of hd_sheets.h: plain shapes, where the game's picture has them, in the colours `at` reads there.
// Included by hd_model.cpp after hd_animals.h.
struct Gear : Animals {
    // an arrow: its tip, the way it points (a step of 1), how far back its head and its shaft go
    void pointer(float x, float y, float dx, float dy, float back, Rgb line, Rgb c) {
        const float HEAD = 5.6f, HEAD_HALF = 5.4f, SHAFT_HALF = 2.5f, LINE = 1.1f;
        auto from_tip = [&](float along, float aside) { return std::array<float, 2>{x - dx * along - dy * aside, y - dy * along + dx * aside}; };
        const Pts shape = {from_tip(0, 0), from_tip(HEAD, HEAD_HALF), from_tip(HEAD, SHAFT_HALF), from_tip(back, SHAFT_HALF),
                           from_tip(back, -SHAFT_HALF), from_tip(HEAD, -SHAFT_HALF), from_tip(HEAD, -HEAD_HALF)};
        Pts around = shape;
        around.push_back(shape[0]);
        stroke(around, 2 * LINE, line);
        g.fig({shape[0], shape[1], shape[6]}, c);
        g.fig({shape[2], shape[3], shape[4], shape[5]}, c);
    }

    // The four sides of a missile: two of the hull's colour and two of its team's, an arrow on two of them, the dark mouth, the
    // ringed end; along the left the fins' white edges, below at the right the flame and the steel tube.
    void missile() {
        const Rgb hull = at(8, 2), band = at(40, 3), white = at(17, 12), flame = at(33, 57), spark = at(35, 59);
        const float LEFT = 5, MIDDLE = 31, HIGH = 29, LOW = 33, END = 55;
        g.rect(0, 0, MIDDLE, HIGH, hull);
        g.rect(0, HIGH, MIDDLE, LOW - HIGH, ink);
        g.rect(0, LOW, MIDDLE, 64 - LOW, band);
        g.rect(MIDDLE, 0, 64 - MIDDLE, HIGH, band);
        g.rect(MIDDLE, HIGH, 64 - MIDDLE, END - HIGH, hull);
        for (float tip : {6.2f, 41.2f}) pointer(17.5f, tip, 0, -1, 13, ink, white);

        g.rect(0, 5, LEFT, 24, ink);
        g.rect(0, 6.4f, LEFT, 21.6f, white);
        g.rect(0, LOW - 1, LEFT, 27, ink);
        g.rect(0, LOW, LEFT, 24.6f, white);

        g.disc(48, 14, 8.2f, dark());
        ringed(48, 42, 7.1f, 7.1f, 1.1f, ink);
        g.disc(48, 42, 5.2f, white);
        g.disc(48, 42, 3.1f, dark());

        g.rect(MIDDLE, END, 9, 64 - END, flame);
        g.disc(35.5f, 59.5f, 2.6f, spark);
        g.rect(40, END, 8, 64 - END, dark());
        shade(48, 64, END, 59.5f, at(56, 55), at(56, 59));
        shade(48, 64, 59.5f, 64, at(56, 59), at(56, 63));
    }

    // One quarter each, drawn in the first
    void spring_boot() { // an arrow, the edge of its sole, a round pad
        const Rgb leather = at(2, 2), sole = at(29, 5);
        g.rect(0, 0, 32, 32, leather);
        pointer(5, 9.5f, -1, 0, 13.4f, at(10, 4), at(12, 9));
        g.rect(24.4f, 0, 1.6f, 13, ink);
        g.rect(26, 0, 6, 13, sole);
        g.fig(oval(22, 23.5f, 7.2f, 5.2f), at(22, 23));
    }
    void slipper_eye() { // the fish's
        const Rgb white = at(13, 20), pupil = at(20, 22);
        g.rect(0, 0, 32, 32, at(2, 2));
        ringed(19.7f, 20, 8.6f, 8.6f, 0.9f, white);
        g.disc(20, 20, 5, pupil);
        g.disc(17.8f, 17.7f, 1.7f, white);
    }
    void heavy_boot() { // polished leather, a slanting shine; below, the cuff with its edge
        const float CUFF = 22;
        struct Stop { float along; Rgb c; }; // along the slope: x + y
        const Stop stops[] = {{0, at(1, 1)}, {13, at(6, 6)}, {21, at(10, 10)}, {34, at(17, 16)}, {54, at(31, 21)}};
        within(0, 0, 32, CUFF, [&] {
            for (size_t i = 0; i + 1 < std::size(stops); i++) {
                const Stop &a = stops[i], &b = stops[i + 1];
                g.fill({{a.along, 0}, {b.along, 0}, {b.along - 32, 32}, {a.along - 32, 32}}, [&](float x, float y) { return mix(a.c, b.c, (x + y - a.along) / (b.along - a.along)); });
            }
        });
        g.fill(Canvas::box(0, CUFF, 13, 10), [&](float x, float) { return mix(at(0, 27), at(13, 27), x / 13); });
        g.rect(13, CUFF, 19, 10, at(20, 27));
        g.rect(27.6f, CUFF, 1.8f, 10, at(28, 27));
        g.rect(0, CUFF - 0.5f, 32, 1, ink);
    }
    void lantern_out() { // paper panes behind black bars, red uprights, a blue rail above and below
        const Rgb paper = at(6, 6), edge = at(6, 3), rail = at(6, 0), low = at(6, 1), upright = at(2, 6), rim = at(3, 6);
        g.rect(0, 0, 32, 32, paper);
        const float BARS[] = {10, 20};
        auto pane_edges = [&](float y) { g.rect(0, y, 32, 1, edge); };
        for (float y : {3.f, 28.f}) pane_edges(y);
        for (float bar : BARS) { pane_edges(bar - 1); pane_edges(bar + 2); }
        g.rect(14, 3, 4, 26, edge);
        for (float x : {1.f, 28.f}) { g.rect(x, 3, 3, 26, rim); g.rect(x + 0.7f, 3, 1.6f, 26, upright); }
        for (float bar : BARS) g.rect(0, bar, 32, 2, ink);
        g.rect(15, 3, 2, 26, ink);
        g.rect(0, 0, 32, 3, ink); g.rect(0, 0, 32, 2.2f, low); g.rect(0, 0, 32, 1.1f, rail);
        g.rect(0, 29, 32, 3, ink); g.rect(0, 29.8f, 32, 2.2f, low); g.rect(0, 29.8f, 32, 1.1f, rail);
    }
};
