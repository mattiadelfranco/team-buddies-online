// hd_animals.h - trial of the HD look (TB_HD): the skins of the animals (and of the few characters whose body is not a buddy's), drawn anew
// as hd_sheets.h does: plain shapes where the game's picture has them, in its colours. The models stay the game's.
struct Animals : Sheets {
    Rgb fur(float x, float y) const { const Rgb c = at(x, y); return flash() ? c : Rgb{c.r * 0.86f + 18, c.g * 0.86f + 18, c.b * 0.86f + 18}; } // a little softer, as the HD teams' colours
    static Pts curve(const Pts& p, bool closed, int steps = 6) { // a smooth line through points
        Pts q;
        const int n = (int)p.size(), spans = closed ? n : n - 1;
        auto k = [&](int i) { return p[(size_t)(closed ? (i + n) % n : std::clamp(i, 0, n - 1))]; };
        for (int i = 0; i < spans; i++) for (int s = 0; s < steps; s++) {
            const float t = (float)s / (float)steps, u = t * t, w = u * t;
            const auto a = k(i - 1), b = k(i), c = k(i + 1), d = k(i + 2);
            auto one = [&](int e) { return 0.5f * (2 * b[e] + (c[e] - a[e]) * t + (2 * a[e] - 5 * b[e] + 4 * c[e] - d[e]) * u + (3 * b[e] - a[e] - 3 * c[e] + d[e]) * w); };
            q.push_back({one(0), one(1)});
        }
        if (!closed) q.push_back(p.back());
        return q;
    }
    // the buddies' eye: straight sides, round ends, a wedge of light from the left (side -1: from the right)
    void eye(float x, float y, float rx, float ry, Rgb light, float side = 1) {
        g.soft(x - rx, y - ry, 2 * rx, 2 * ry, rx, dark());
        const float far = x - side * rx, flat = y + ry * 0.12f;
        Pts w = {{x + side * rx * 0.2f, flat}, {far, flat}, {far, y - ry * 0.42f}};
        g.fig(w, light);
    }
    void swatches(float y = 56) { for (float x : {0.f, 8.f, 16.f}) g.rect(x, y, 8, 64 - y, fur(x + 1, y + 1.5f)); }
    void claws(float x) { const Rgb c = at(x + 2.5f, 62); for (float k : {2.9f, 5.7f}) stroke({{x + k, 60.4f}, {x + k, 66}}, 0.8f, c); }
    void hoof(float x) { solid({{x + 1.2f, 64.5f}, {x + 2.8f, 60.6f}, {x + 4, 59.6f}, {x + 5.2f, 60.6f}, {x + 6.8f, 64.5f}}, at(x + 4, 63)); } // the cleft
    void coat(float strip = 8) { g.rect(0, 0, 64, 64, fur(3, 30)); g.rect(0, 0, 64, strip, fur(50, 1)); }
    // the pale belly, up to the chin: a line around it, the chin's shade on it
    void belly() {
        const Pts top = curve({{24.4f, 30}, {24.6f, 23.6f}, {28, 20}, {31.8f, 21.4f}, {35, 26.4f}, {40, 32.2f}, {46, 35.8f}, {52, 36.6f}, {58, 35.8f}, {64, 32}, {70, 26}}, false);
        Pts all = top, low = curve({{72, 51.4f}, {52, 51.4f}, {41, 51.2f}, {34, 46.8f}, {28, 39.6f}, {24.4f, 30}}, false);
        all.insert(all.end(), low.begin(), low.end() - 1);
        lined(all, 0.75f, at(28, 30));
        Pts shade; // as wide as the game's
        for (const auto& p : top) if (p[0] > 26.4f && p[1] < 60) shade.push_back({p[0] - 0.4f, p[1] + 0.4f});
        for (size_t i = shade.size(); i-- > 0;) shade.push_back({shade[i][0] - 1.6f, shade[i][1] + 3.2f});
        for (size_t i = 0, n = shade.size(); i + 1 < n / 2; i++) g.fig({shade[i], shade[i + 1], shade[n - 2 - i], shade[n - 1 - i]}, by(at(28, 30), 0.80f));
        stroke(top, 1.5f, ink);
    }
    void line(const Pts& p, float w, Rgb c) { stroke(curve(p, false), w, c); }
    void nose(float x, float y, float rx, float ry) { // a round triangle, a light on it
        solid(curve({{x - rx, y - ry * 0.75f}, {x, y - ry}, {x + rx, y - ry * 0.75f}, {x + rx * 0.72f, y + ry * 0.2f}, {x, y + ry}, {x - rx * 0.72f, y + ry * 0.2f}}, true), dark());
        g.fig(oval(x - rx * 0.36f, y - ry * 0.42f, rx * 0.26f, ry * 0.2f, 12), K_WHITE);
    }
    void whole(Rgb c) { g.rect(0, 0, 64, 64, c); }

    void dog(bool collar, bool target) {
        coat(target ? 0.f : 8.f);
        const Rgb shade = fur(20, 60);
        belly();
        if (target) {
            g.rect(0, 0, 18, 17, at(1, 1)); ringed(9.5f, 8.5f, 7.4f, 7.4f, 0.6f, at(3, 8)); ringed(9.5f, 8.5f, 4.2f, 4.2f, 0.5f, at(1, 1)); ringed(9.5f, 8.5f, 2, 2, 0.4f, at(9, 8));
        }
        eye(47.6f, 20.4f, 2.4f, 4.2f, K_WHITE, target ? -1.f : 1.f); eye(56.6f, 20.4f, 2.4f, 4.2f, K_WHITE);
        line({{44.4f, 25.8f}, {48, 25}, {52, 25.4f}, {56, 25}, {59.6f, 25.8f}}, 0.9f, shade);
        nose(52.2f, 28.6f, 3.4f, 3.8f);
        if (target) for (float k : {-1.f, 1.f}) line({{52 + k * 4.4f, 26.4f}, {52 + k * 7.6f, 29.4f}}, 0.7f, shade);
        swatches(target ? 60.f : 56.f); claws(0); claws(8);
        if (target) { g.rect(16, 56, 8, 8, shade); g.rect(0, 56, 16, 4.2f, fur(3, 30)); }
        if (collar) { g.rect(0, 18.2f, 8, 7.6f, ink); g.rect(0, 19, 8, 6, fur(3, 21)); g.rect(0, 22.8f, 8, 2.2f, by(fur(3, 21), 0.68f)); }
    }
    void lion() {
        coat();
        belly();
        const Rgb shade = fur(20, 60), mane = fur(4, 51);
        for (float x : {44.6f, 59.6f}) eye(x, 20.6f, 2.4f, 4.4f, K_WHITE);
        line({{46.6f, 25.6f}, {47.6f, 28.4f}, {52, 29.4f}, {56.6f, 28.4f}, {57.6f, 25.6f}}, 0.9f, shade);
        line({{52, 31}, {52, 35.4f}}, 1, shade);
        solid(curve({{47.8f, 28}, {52, 27.4f}, {56.4f, 28}, {54.6f, 30.6f}, {52, 31.6f}, {49.4f, 30.6f}}, true), dark());
        g.fig(oval(51.4f, 28.8f, 1.4f, 0.6f, 12), K_WHITE);
        g.rect(0, 48, 24, 8, dark());
        g.rect(0, 52.2f, 24, 3.8f, fur(4, 55));
        for (float x : {4.f, 12.f, 20.f}) { solid({{x - 3.6f, 53}, {x - 2.2f, 50.6f}, {x, 49}, {x + 2.2f, 50.6f}, {x + 3.6f, 53}}, mane); }
        g.rect(0, 52.2f, 24, 1.5f, fur(3, 53));
        swatches(); claws(0);
    }
    void pig(bool mark) {
        coat();
        const Rgb shade = fur(11, 60);
        belly();
        g.rect(49, 22.6f, 6, 1.6f, shade);
        for (float x : {46.6f, 57.6f}) eye(x, 20.4f, 2.4f, 4.4f, K_WHITE);
        g.fig(oval(52, 28.6f, 6.6f, 4, 28), shade); g.fig(oval(52, 28.3f, 6, 3.4f, 28), fur(3, 30));
        for (float x : {48.6f, 55.4f}) g.fig(oval(x, 28.4f, 1.9f, 2.5f), dark());
        swatches(); hoof(0);
        if (mark) { // the team's: a cross in a ring
            const Rgb team = fur(8, 47);
            g.fig(oval(9.5f, 47.5f, 7.6f, 7.6f, 32), ink); g.fig(oval(9.5f, 47.5f, 7, 7, 32), team); g.fig(oval(9.5f, 47.5f, 5.6f, 5.6f, 32), fur(3, 30));
            for (float k : {-1.f, 1.f}) stroke({{9.5f - k * 2.9f, 44.6f}, {9.5f + k * 2.9f, 50.4f}}, 2.5f, team);
        }
    }
    void cat() {
        coat();
        const Rgb shade = fur(20, 60);
        g.soft(40.4f, 14.4f, 8.4f, 12.4f, 4, at(43, 15)); // a patch around one eye
        belly();
        eye(44.6f, 20.4f, 2.3f, 4.2f, K_WHITE); eye(59.6f, 20.4f, 2.3f, 4.2f, K_WHITE);
        g.soft(48.8f, 20.8f, 6.8f, 6, 2, shade); nose(52.2f, 26.4f, 3, 2.8f);
        line({{52.2f, 29}, {52.2f, 34.6f}}, 1, shade);
        for (float k : {-1.f, 1.f}) { for (float x : {4.2f, 7.6f}) g.fig(oval(52.2f + k * x, 30.6f, 0.75f, 0.75f, 10), shade); g.fig(oval(52.2f + k * 5.6f, 33.4f, 0.75f, 0.75f, 10), shade); }
        swatches(); claws(0); claws(8);
    }
    void wolf() {
        coat();
        const Rgb back = fur(12, 38), pale = at(52, 14);
        solid(curve({{36, 19.4f}, {42, 15}, {46.6f, 19}, {47.4f, 25}, {44, 33}, {40, 48}, {30, 46}, {20, 43}, {9, 42}, {5.6f, 38}, {8.6f, 33}, {16, 31}, {24, 25}, {30, 19}}, true), back); // the dark back
        solid(curve({{57, 25}, {57.4f, 19}, {62, 15}, {70, 19}, {72, 34}, {60, 34}}, true), back);
        g.fig(oval(52, 29.6f, 11, 6, 28), back); g.fig(oval(52, 29.6f, 10.2f, 5.2f, 28), fur(3, 12));
        g.fig({{48.4f, 8}, {55.6f, 8}, {54.4f, 23.4f}, {49.6f, 23.4f}}, mix(back, pale, 0.6f)); g.fig({{49.8f, 8}, {54.2f, 8}, {53.4f, 22.6f}, {50.6f, 22.6f}}, pale);
        g.rect(48.4f, 52, 7.2f, 12, by(back, 0.7f));
        belly();
        for (float k : {-1.f, 1.f}) { // angry: high outside, yellow within
            const float x = 52 + k * 7.6f;
            solid(curve({{x - k * 2.6f, 20.4f}, {x + k * 2, 15.6f}, {x + k * 2.8f, 20}, {x + k * 1.2f, 24}, {x - k * 1.6f, 24.2f}}, true), dark());
            solid({{x - k * 1.9f, 22}, {x + k * 1.2f, 21.4f}, {x + k * 0.8f, 18.9f}}, at(45, 20));
        }
        nose(52, 28.8f, 3, 3.6f);
        swatches(); claws(0); claws(8);
    }
    void ram() {
        coat(9);
        belly();
        line({{52, 17}, {52, 28}}, 1.1f, fur(10, 60));
        solid(curve({{40.4f, 18}, {43.6f, 18.4f}, {47.2f, 23.6f}, {46.6f, 26.8f}, {43.6f, 27}, {42.6f, 23.6f}}, true), dark());
        solid({{42.8f, 21.2f}, {44.8f, 24.4f}, {43, 24.4f}}, K_WHITE);
        nose(52, 31.6f, 3, 4);
        swatches(57); hoof(0);
    }
    void sheep(bool mark) {
        coat(9);
        const Rgb shade = fur(20, 60), soft = fur(10, 60);
        if (mark) lined(curve({{6.4f, 18}, {8, 13.4f}, {14, 13.6f}, {17.4f, 15.6f}, {15.6f, 20}, {14.6f, 24.4f}, {8, 24.6f}, {5.8f, 22}}, true), 0.45f, fur(10, 19));
        if (mark) {
            line({{52, 16.6f}, {52, 30}}, 1.2f, soft);
            eye(44.6f, 22, 2.1f, 3.5f, K_WHITE);
            nose(52, 31.8f, 2.7f, 2.2f);
            line({{36.6f, 29}, {40, 32.8f}, {46, 36.8f}, {52, 37.4f}, {58, 36.8f}, {64, 32.8f}}, 1.1f, shade);
        } else {
            line({{46.4f, 22}, {48, 26}, {50.2f, 30}}, 0.9f, soft);
            eye(42.4f, 20.6f, 1.6f, 2.6f, K_WHITE);
            line({{49.6f, 31.2f}, {50.6f, 33}, {52, 33.4f}, {53.4f, 33}, {54.4f, 31.2f}}, 1.3f, dark());
            line({{42.2f, 34.4f}, {46, 36.6f}, {52, 37.2f}, {58, 36.6f}, {61.6f, 34.4f}}, 1.1f, shade);
        }
        swatches(57); hoof(0);
    }
    void camel() {
        coat(0);
        const Rgb brown = fur(50, 3), pale = at(5, 5), line_c = by(brown, 0.8f), shade = fur(10, 60);
        g.rect(43, 0, 21, 8, brown);
        for (float x : {0.f, 28.6f}) { // the harness: a strap, its buckle
            g.rect(x + 3.6f, -1, 7.4f, 13, ink); g.rect(x + 4.4f, -1, 5.8f, 13, brown);
            g.soft(x + 2.6f, 2.6f, 9, 5, 1.2f, ink); g.soft(x + 3.6f, 3.6f, 7, 3, 0.7f, pale); g.rect(x + 5.4f, 4.5f, 3.4f, 1.2f, brown);
        }
        line({{42, 19}, {45, 17.6f}, {48, 14.8f}}, 1.1f, line_c); line({{56, 14.8f}, {59, 17.6f}, {63.4f, 18.8f}}, 1.1f, line_c);
        g.fig(oval(44.4f, 24.2f, 3.2f, 3.9f), dark()); solid({{45, 24.6f}, {41.3f, 24.6f}, {42, 21.6f}}, K_WHITE);
        line({{52, 24.6f}, {52, 43.4f}}, 0.9f, shade);
        line({{27.4f, 31}, {27.6f, 36}, {31, 39.4f}, {36, 39}, {39, 36}}, 0.8f, shade);
        g.fig(oval(33, 33.2f, 4.6f, 4.7f), dark());
        line({{28, 40.4f}, {34, 46.8f}, {40.4f, 51.2f}, {48, 51.6f}, {70, 51.6f}}, 1.1f, line_c);
        swatches(); hoof(0);
    }
    void bull() {
        coat();
        const Rgb shade = fur(20, 60);
        solid(curve({{24.4f, 26}, {25.6f, 21}, {29, 19.6f}, {32.6f, 21.6f}, {34.4f, 28}, {32, 34}, {28.4f, 39.4f}, {25, 33}}, true), at(28, 28));
        line({{27.8f, 39.4f}, {25, 33}, {24.4f, 26}, {25.6f, 21}, {29, 19.6f}, {32.6f, 21.6f}, {34.4f, 28}, {33.2f, 31.6f}}, 1.2f, ink);
        g.fig(oval(35, 34.4f, 2.7f, 2.9f), dark());
        line({{27.8f, 39.4f}, {33, 45.6f}, {40.4f, 51}, {48, 51.4f}, {70, 51.4f}}, 1.1f, ink);
        for (float k : {-1.f, 1.f}) line({{52 + k * 8.6f, 24.4f}, {52 + k * 5, 28.6f}, {52, 32}}, 1.1f, shade);
        for (float x : {46.6f, 57.6f}) eye(x, 32, 2.3f, 3.9f, K_WHITE);
        swatches(); hoof(0);
    }
    void horse() {
        coat();
        const Rgb shade = by(at(52, 12), 0.95f);
        g.rect(50.4f, 8, 3.2f, 6.2f, shade); g.soft(51, 13, 2, 13.4f, 1, shade);
        line({{25, 17.6f}, {27, 23.6f}, {29.8f, 28.4f}, {27, 33}, {27.4f, 39}, {33, 44.6f}, {40, 50}}, 1.1f, shade);
        for (float x : {44.6f, 59.6f}) eye(x, 20.5f, 2.4f, 4.3f, K_WHITE);
        for (float x : {43.f, 61.f}) { g.fig(oval(x, 33, 3.7f, 3.8f), dark()); line(x < 50 ? Pts{{37.4f, 31}, {37.6f, 35.6f}, {40.6f, 38.6f}, {44.4f, 38.6f}} : Pts{{58.4f, 38.4f}, {62, 38.6f}, {66, 37}}, 0.8f, shade); }
        solid(curve({{39.6f, 51.4f}, {44.4f, 47.4f}, {47.4f, 42.4f}, {52, 41}, {56.6f, 42.4f}, {59.6f, 47.4f}, {64.4f, 51.4f}, {52, 51.8f}}, true), dark()); // the open mouth: gums, two teeth
        solid(curve({{46.6f, 46}, {48.6f, 43.4f}, {52, 42.6f}, {55.4f, 43.4f}, {57.4f, 46}, {52, 45.4f}}, true), at(52, 43));
        for (float x : {47.4f, 52.4f}) g.soft(x, 44.8f, 4.2f, 5, 1, K_WHITE);
        g.rect(38, 51, 26, 1.2f, dark());
        g.rect(0, 46, 8, 2, dark()); g.rect(0, 47.4f, 8, 4.6f, at(1, 50)); for (float x : {0.7f, 3.3f, 5.9f}) g.rect(x, 47.4f, 1.2f, 4.6f, dark());
        swatches();
    }
    void lizard() {
        coat();
        const Rgb shade = fur(20, 60), deep_c = at(28, 20);
        line({{25.4f, 20}, {31.6f, 20.2f}, {34.4f, 24}, {38, 29}, {42, 33.4f}, {47, 36}, {57, 36}, {61.4f, 33.4f}, {66, 29}}, 1.5f, deep_c);
        g.rect(44.8f, 21.6f, 14.4f, 2.2f, shade);
        eye(42.6f, 20.6f, 2.4f, 4.4f, K_WHITE); eye(61.6f, 20.6f, 2.4f, 4.4f, K_WHITE);
        for (float k : {-1.f, 1.f}) stroke({{52 + k * 8, 28.4f}, {52 + k * 5.4f, 31.2f}}, 1.5f, deep_c);
        swatches(); claws(0); hoof(8);
    }
    void seal() {
        coat();
        const Rgb shade = fur(20, 60);
        for (float x : {46.6f, 57.6f}) eye(x, 21, 2.3f, 3.9f, K_WHITE);
        nose(52, 29.4f, 3.6f, 2.9f);
        line({{52, 31.6f}, {52, 34.6f}}, 1, shade);
        for (float k : {-1.f, 1.f}) line({{52, 34.6f}, {52 + k * 3, 36.6f}, {52 + k * 6.4f, 35}}, 1, shade);
        swatches(); hoof(0);
    }
    void elephant() {
        coat();
        eye(40.6f, 21, 2, 3.4f, K_WHITE, -1);
        g.rect(0, 56, 24, 8, by(fur(3, 30), 0.86f));
        for (float x : {2.6f, 8.f, 13.4f}) { g.fig(oval(x, 62.6f, 2.5f, 3), by(fur(3, 30), 0.5f)); g.fig(oval(x, 63, 1.9f, 2.5f), at(3, 62)); }
        for (float x : {28.2f, 32.4f}) g.fig(oval(x, 60, 1.4f, 1.7f), dark());
    }
    // those that stand on two legs: the cap above, the body unrolled below, the face in its middle
    void bear() {
        const Rgb c = fur(3, 40), pale = fur(32, 54);
        whole(c);
        for (float x : {27.4f, 30.2f}) stroke({{x, -1}, {x, 3}}, 0.8f, at(27, 0));
        for (float x : {29.5f, 35.5f}) eye(x, 37.2f, 1.6f, 3.2f, K_WHITE);
        lined(curve({{26.4f, 45.4f}, {27.6f, 42.8f}, {30, 42.2f}, {32, 42.6f}, {34, 42.2f}, {36.6f, 42.8f}, {37.8f, 45.4f}, {36.6f, 48}, {34, 48.8f}, {30.2f, 48.8f}, {27.6f, 48}}, true), 0.5f, fur(29, 45));
        nose(32, 42.8f, 2.4f, 1.7f);
        g.fig(oval(32, 47.6f, 1.6f, 1.1f, 14), dark());
        g.soft(26, 51, 12.2f, 20, 4, ink); g.soft(26.8f, 51.8f, 10.6f, 20, 3.4f, pale);
        line({{30.2f, 58.2f}, {32, 59.6f}, {33.8f, 58.2f}}, 0.7f, by(pale, 0.6f)); g.fig(oval(32, 57.6f, 0.7f, 0.7f, 10), by(pale, 0.5f));
    }
    void monkey() {
        const Rgb c = fur(3, 40), skin = fur(26, 43), yellow = fur(32, 52), blue = fur(1, 55);
        whole(c); g.rect(32, 0, 32, 32, at(40, 10));
        lined(curve({{3.6f, 24.4f}, {9, 26.8f}, {16, 27.8f}, {23, 26.8f}, {28.4f, 24.4f}, {23, 30.2f}, {16, 31.4f}, {9, 30.2f}}, true), 0.3f, at(16, 29));
        within(0, 32, 64, 64, [&] {
            lined(curve({{21.6f, 35}, {24, 31}, {32, 30}, {40, 31}, {42.4f, 35}, {40, 38.4f}, {35, 41}, {29, 41}, {24, 38.4f}}, true), 0.5f, at(25, 35));
            lined(curve({{23, 43.4f}, {25, 41}, {29, 40.4f}, {32, 41.4f}, {35, 40.4f}, {39, 41}, {41, 43.4f}, {39, 45.4f}, {32, 46.2f}, {25, 45.4f}}, true), 0.5f, skin);
            for (float x : {29.6f, 34.6f}) eye(x, 35.4f, 1.6f, 3.4f, K_WHITE);
            g.soft(29, 43, 6.2f, 1.8f, 0.9f, dark());
            g.soft(24, 48, 16, 24, 5, ink); g.soft(24.8f, 48.8f, 14.4f, 24, 4.4f, yellow); g.fig(oval(32, 56.4f, 0.9f, 1.1f, 12), by(yellow, 0.6f));
            for (float x : {-8.f, 56.f}) { g.soft(x, 48, 16, 24, 5, ink); g.soft(x + 0.8f, 48.8f, 14.4f, 24, 4.4f, blue); }
        });
    }
    void penguin(bool band) {
        const Rgb c = fur(3, 40);
        whole(c);
        if (!band && !flash()) g.rect(32, 0, 32, 32, dark());
        within(0, 28, 64, 64, [&] {
            const float up = band ? 34.4f : 32.6f;
            solid(curve({{23.4f, 65}, {23.4f, 44}, {24.4f, up + 3.6f}, {27, up + 0.8f}, {32, up}, {37, up + 0.8f}, {39.6f, up + 3.6f}, {40.6f, 44}, {40.6f, 65}, {32, 66}}, true, 4), ink);
            solid(curve({{24.4f, 42}, {25.2f, up + 4}, {27.4f, up + 1.7f}, {32, up + 0.9f}, {36.6f, up + 1.7f}, {38.8f, up + 4}, {39.6f, 42}, {32, 42.4f}}, true, 4), at(26, 38));
            static const float Y[4] = {41, 48, 56.5f, 64.5f}; // from yellow to red, one into the other
            const Rgb C[4] = {fur(32, 42), fur(32, 49), fur(32, 55), fur(32, 62)};
            for (int k = 0; k < 3; k++) g.fill(Canvas::box(24.4f, Y[k], 15.2f, Y[k + 1] - Y[k]), [&](float, float y) { return y > (Y[k] + Y[k + 1]) / 2 ? C[k + 1] : C[k]; });
            g.rect(24, 40.6f, 16, 0.8f, ink);
            for (float x : {29.5f, 34.5f}) eye(x, band ? 38.f : 37.4f, 1.55f, band ? 2.3f : 2.8f, K_WHITE);
            if (band) { g.rect(0, 29.6f, 64, 5.4f, ink); g.rect(0, 30.4f, 64, 3.8f, fur(3, 32)); }
        });
        if (band) { g.rect(0, 28.8f, 64, 1.6f, ink); g.rect(0, 29.9f, 64, 1.2f, fur(3, 32)); }
        g.rect(28, 0, 4, 4, fur(30, 2));
    }
    void puffin() {
        whole(fur(3, 40));
        g.rect(32, 0, 32, 32, fur(3, 40));
        for (int k = 0; k < 4; k++) g.rect(28 + (float)k, 0, 1.02f, 4, fur(28.5f + (float)k, 2)); // the beak's stripes
        within(0, 32, 64, 64, [&] { g.soft(23.6f, 31.4f, 16.8f, 23.4f, 7.6f, ink); g.soft(24.4f, 32.2f, 15.2f, 21.8f, 7, at(30, 48)); });
        for (float x : {29.5f, 34.5f}) eye(x, 39.4f, 1.6f, 3.2f, K_WHITE);
    }
    void hooley() {
        whole(fur(3, 30));
        g.fig(oval(51, 51.2f, 6.2f, 8.2f, 28), dark());
        within(44.8f, 43, 58, 60, [&] { solid({{52.4f, 52}, {44.8f, 52}, {44.8f, 50}, {46.6f, 46.2f}}, K_WHITE); });
        swatches();
    }
    void barrel() { // the bomb the dog wears
        const Rgb wood = fur(10, 45), edge = fur(4, 45), brass = fur(3, 2), low = fur(3, 4), gap = ink;
        whole(gap);
        for (float x : {-13.f, 3.f, 18.f, 33.f, 48.f, 62.f}) for (float y : {6.f, 34.f}) { g.rect(x, y, 14, 24, edge); g.rect(x + 1.5f, y, 12.5f, 24, wood); }
        for (float x : {25.4f, 39.4f}) { g.fig(oval(x, 19.4f, 5.6f, 5.8f), edge); g.fig(oval(x, 19, 5.1f, 5.2f), dark()); }
        for (float y : {0.8f, 28.8f, 58.f}) { g.rect(0, y - 0.6f, 64, 6.2f, ink); g.rect(0, y + 0.2f, 64, 4.6f, brass); g.rect(0, y + 3.2f, 64, 1.6f, low); g.rect(0, y + 1, 64, 0.9f, mix(brass, K_WHITE, 0.45f)); }
        g.rect(55, 54, 9, 10, dark());
    }
    void general() { // the boss of the great machines
        const Rgb coat_c = fur(3, 60), grey = fur(32, 45), yellow = fur(3, 45), white = at(40, 10);
        whole(at(3, 3)); g.rect(32, 0, 32, 32, white);
        within(0, 32, 64, 64, [&] {
            g.rect(0, 32, 64, 10, dark());
            solid(curve({{14, 42}, {13.8f, 35.4f}, {16, 34.2f}, {48, 34.2f}, {50.2f, 35.4f}, {50, 42}}, false, 4), by(at(14, 38), 0.9f)); g.rect(16, 35.4f, 32, 7, dark());
            solid(curve({{17, 42.2f}, {20.4f, 40.2f}, {22.4f, 36.4f}, {24.6f, 38.6f}, {27, 40.8f}, {32, 39.4f}, {37, 40.8f}, {39.4f, 38.6f}, {41.6f, 36.4f}, {43.6f, 40.2f}, {47, 42.2f}, {32, 43}}, true), white);
            for (float x : {27.6f, 35.6f}) { g.fig(oval(x, 37.4f, 1.5f, 1.5f, 14), K_WHITE); }
            g.rect(0, 41.6f, 64, 6.8f, ink); g.rect(0, 42.4f, 64, 5.2f, yellow);
            g.fig({{20.6f, 41.6f}, {43.4f, 41.6f}, {46.6f, 48.4f}, {17.4f, 48.4f}}, ink); g.fig({{21.2f, 42.2f}, {42.8f, 42.2f}, {45.2f, 48}, {18.8f, 48}}, grey);
            for (float x : {10.f, 14.f, 48.f, 52.f}) g.rect(x, 42.4f, 2, 5.2f, dark());
            g.rect(0, 48, 64, 5, dark()); g.rect(0, 53, 64, 11, coat_c);
            for (float x : {10.f, 14.f, 48.f, 52.f}) g.rect(x, 53, 2, 12, at(11, 60));
            g.soft(27.4f, 50, 9, 5.2f, 1.4f, ink); g.soft(28.4f, 50.8f, 7, 3.4f, 0.9f, yellow);
        });
    }
    void ghost() {
        whole(fur(3, 40)); g.rect(0, 0, 4, 4, at(1, 1));
        for (float x : {28.f, 34.f}) eye(x, 37.6f, 1.8f, 3.5f, K_WHITE);
        g.fig(oval(38, 40, 1.1f, 0.9f, 14), dark());
    }
    void baddie() { // a box of a buddy: its front is the left third
        const Rgb team = fur(3, 20), grey = fur(30, 60), yellow = fur(10, 54);
        whole(dark()); g.rect(0, 11, 21, 21, team);
        within(0, 32, 64, 64, [&] {
            g.rect(0, 32, 64, 12.4f, team); g.soft(-6, 35.2f, 31.6f, 14, 1.4f, ink); g.rect(25, 43.6f, 39, 1, ink);
            for (float k : {-1.f, 1.f}) { const float x = 10.5f + k * 3.6f; solid({{x + k * 1.5f, 37}, {x + k * 1.5f, 43.4f}, {x - k * 1.6f, 43.4f}, {x - k * 1.6f, 39.8f}}, yellow); g.fig(oval(x + k * 0.5f, 40.6f, 0.7f, 1.2f, 12), mix(yellow, K_WHITE, 0.7f)); }
            g.rect(0, 45.6f, 64, 5.6f, grey); g.rect(0, 51, 64, 4, ink); g.rect(0, 55, 64, 9, grey);
            g.rect(8.4f, 44, 4.2f, 20, ink); g.soft(6.6f, 52, 7.8f, 4.6f, 1, ink); g.soft(7.4f, 52.8f, 6.2f, 3, 0.7f, yellow);
        });
    }
};
