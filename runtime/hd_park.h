// hd_park.h - the HD look of the story map: the pictures that are on its models alone (medals, the islands, what stands on them), drawn anew
// as those in hd_sheets.h, and with the same rules. Included by hd_model.cpp after it.
struct ParkSheets : Sheets {
    explicit ParkSheets(Sheets s) : Sheets(std::move(s)) {}
    // ---- the medals' faces: metal, the ribbon's stripes in the corner, a coin with what the medal is for, as hd_medal.cpp has them
    struct Coin { Rgb dark, body, pale, light; };
    void coin(const Coin& m) {
        g.rect(0, 0, 64, 64, m.body);
        for (float x = 0; x < 11; x++) g.rect(x, 0, 1.01f, 11, at(x, 5));
        g.fig(oval(32, 32.5f, 27.6f, 27.6f, 48), ink); g.fig(oval(32, 32.5f, 25.6f, 25.6f, 48), m.pale);
        auto arc = [&](float from, float r, Rgb c) { Pts q; for (int k = 0; k <= 10; k++) { const float a = from + 1.5707963f * (float)k / 10; q.push_back({32 + r * std::cos(a), 32.5f + r * std::sin(a)}); } stroke(q, 1.8f, c); };
        arc(3.1415927f, 22.8f, m.light); arc(0, 23.6f, m.body);
    }
    void grin() { // a buddy's visor and eyes
        Pts q;
        for (int k = 0; k <= 20; k++) { const float a = 3.1415927f * (float)k / 20; q.push_back({32 + 20.4f * std::cos(a), 34 + 19 * std::sin(a)}); }
        lined(q, 1.1f, flash() ? ink : Rgb{255, 255, 255});
        for (float s : {-1.f, 1.f}) {
            const float x = 32 + s * 7;
            g.fig(oval(x, 40.6f, 4, 5.6f, 24), ink);
            g.fig({{x - 0.4f, 40.6f}, {x - 4.6f, 36.4f}, {x - 4.6f, 42.4f}}, {255, 255, 255});
        }
    }
    void medal(int n) {
        static const Rgb WHITE = {255, 255, 255};
        coin(n ? Coin{{168, 116, 8}, {242, 185, 15}, {255, 210, 60}, {255, 243, 176}} : Coin{{108, 114, 124}, {185, 191, 199}, {214, 218, 224}, {255, 255, 255}});
        if (n == 0) grin();
        else if (n == 1) { // all of it: the same, a spade
            grin();
            g.fig(oval(28.2f, 23.4f, 4.4f, 4.2f), ink); g.fig(oval(35.8f, 23.4f, 4.4f, 4.2f), ink); g.fig({{32, 11.6f}, {39.6f, 21}, {32, 26}, {24.4f, 21}}, ink); g.fig({{31, 24}, {33, 24}, {35.4f, 30}, {28.6f, 30}}, ink);
        } else if (n == 2) { // a propeller and its pilot, an arrow from below
            g.fig(oval(32, 32.5f, 13.6f, 13.6f, 32), ink); g.fig(oval(32, 32.5f, 12, 12, 32), {255, 210, 60});
            for (float s : {-1.f, 1.f}) g.fig({{32, 32.4f}, {32 + s * 25, 26.4f}, {32 + s * 25, 38.6f}}, ink);
            g.fig(oval(32, 32, 6, 6, 24), ink);
            Pts q; for (int k = 0; k <= 12; k++) { const float a = 3.1415927f * (1 + (float)k / 12); q.push_back({32 + 5.8f * std::cos(a), 15 + 6 * std::sin(a)}); } q.push_back({37.8f, 20}); q.push_back({26.2f, 20}); g.fig(q, ink);
            g.fig({{29, 14.6f}, {31.4f, 16.4f}, {31.4f, 19}, {29, 19}}, WHITE); g.fig({{35, 14.6f}, {32.6f, 16.4f}, {32.6f, 19}, {35, 19}}, WHITE);
            lined({{32, 40.6f}, {42.8f, 51}, {35, 51}, {35, 65}, {29, 65}, {29, 51}, {21.2f, 51}}, 1.6f, WHITE);
        } else if (n == 3) { // a monster
            for (float s : {-1.f, 1.f}) {
                solid({{32 + s * 1.4f, 29.4f}, {32 + s * 15.4f, 20.6f}, {32 + s * 16.4f, 29}, {32 + s * 12.4f, 34.6f}, {32 + s * 6, 34.8f}}, ink);
                g.fig({{32 + s * 5, 30}, {32 + s * 12.6f, 25}, {32 + s * 11.4f, 31.6f}}, WHITE);
            }
            Pts q = {{17, 40.6f}, {47, 40.6f}}; for (int k = 0; k <= 12; k++) { const float a = 3.1415927f * (float)k / 12; q.push_back({32 + 15 * std::cos(a), 41 + 12.4f * std::sin(a)}); } g.fig(q, ink);
            for (float x : {25.6f, 38.4f}) g.fig({{x - 4, 40.6f}, {x + 4, 40.6f}, {x, 48.4f}}, WHITE);
        } else if (n == 4) { // an arrow down onto a helmet
            Pts q; for (int k = 0; k <= 16; k++) { const float a = 3.1415927f * (1 + (float)k / 16); q.push_back({32 + 17.6f * std::cos(a), 33.6f + 17 * std::sin(a)}); } g.fig(q, ink);
            q.clear(); for (int k = 0; k <= 16; k++) { const float a = 3.1415927f * (float)k / 16; q.push_back({32 + 21 * std::cos(a), 34 + 17 * std::sin(a)}); } g.fig(q, ink);
            for (float s : {-1.f, 1.f}) solid({{32 + s * 14, 38}, {32 + s * 5, 41}, {32 + s * 5, 46.6f}, {32 + s * 11, 46.6f}}, WHITE);
            lined({{27, -2}, {37, -2}, {37, 14.6f}, {43.4f, 14.6f}, {32, 30}, {20.6f, 14.6f}, {27, 14.6f}}, 1.6f, WHITE);
        } else if (n == 5) { // a bolt between two blocks
            solid({{40.4f, -1}, {65, -1}, {65, 17}, {58, 23}, {40.4f, 23}}, ink); solid({{-1, 47}, {6, 41}, {25.6f, 41}, {25.6f, 65}, {-1, 65}}, ink);
            lined({{34, 6}, {19.6f, 34}, {32, 34}, {32, 59}, {46.4f, 30}, {34, 30}}, 1.5f, WHITE);
        } else { // a star over the moon
            for (const auto& c : {std::array<float, 3>{44.4f, 20.6f, 8.6f}, {36, 32.6f, 8.6f}, {44.8f, 44.6f, 8.8f}, {49.6f, 32.6f, 8.6f}, {25, 17.4f, 3.6f}, {17.2f, 22.4f, 2.4f}, {21.4f, 30.4f, 3.5f}, {21.4f, 48.4f, 3.6f}, {28.4f, 52.4f, 2.4f}}) g.fig(oval(c[0], c[1], c[2], c[2], 24), ink);
            Pts q; for (int k = 0; k < 10; k++) { const float a = 0.62831853f * (float)k - 1.5707963f, r = k & 1 ? 4 : 10.4f; q.push_back({46.4f + r * std::cos(a), 32.6f + r * std::sin(a)}); } lined(q, 0.9f, WHITE);
        }
    }

    // ---- what stands on the islands
    void grass(float up, float down, Rgb c, Rgb line) { for (float x : {0.f, 32.f}) { lip(hanging(up), x, -1, c, line); if (down < 64) lip(lying(down), x, 66, c, line); } }
    void rocks() {
        const Rgb pale = at(4, 22), mid = at(9, 30), body = at(3, 45), deep = at(16, 53), green = at(4, 2), low = at(20, 14), line = at(12, 8);
        g.rect(0, 0, 64, 64, deep);
        auto rock = [&](const Pts& q, const Pts& lit, const Pts& face) { lined(q, 0.7f, body); if (!face.empty()) solid(face, mid); solid(lit, pale); };
        rock({{-2, 14}, {10, 14}, {15, 40}, {13, 46}, {-2, 34}}, {{-2, 17}, {8, 17}, {6, 27}, {-2, 24}}, {{-2, 17}, {9, 17}, {14, 42}, {-2, 28}});
        rock({{15, 24}, {30, 30}, {32, 34}, {25.6f, 43}, {19, 32}}, {{17, 26}, {29, 30.6f}, {24, 32}}, {});
        rock({{25.6f, 14}, {36, 14}, {32.6f, 27}, {27, 25}}, {{27, 17}, {32.6f, 17}, {31, 23.6f}, {28, 23}}, {});
        rock({{40, 14}, {57, 12}, {58.6f, 28}, {48, 60}, {34, 60}, {30, 42}, {35, 27}}, {{41, 18}, {47, 16}, {45, 28}, {37, 38}, {33.4f, 41}, {37, 27}}, {{41, 18}, {56, 15}, {56, 26}, {46, 41}, {37, 41}, {36, 59}, {31.6f, 42}, {37, 27}});
        rock({{61, 18}, {66, 18}, {66, 60}, {52, 60}, {60, 36}}, {{62.6f, 30}, {66, 32}, {66, 38}, {57, 56}, {55, 56}}, {});
        rock({{-2, 39}, {13, 59}, {-2, 61}}, {{-2, 44}, {7, 56}, {-2, 54}}, {});
        rock({{25.4f, 47}, {31, 61}, {19.6f, 61}}, {{25, 50.4f}, {25.4f, 60}, {21.4f, 60}}, {});
        for (float x : {0.f, 32.f}) { lip(hanging(13.6f), x, -1, low, line); lip(hanging(8), x, -1, green, line); lip(lying(59), x, 66, green, line); }
    }
    void cobbles() {
        const Rgb line = at(1, 26), body = at(27, 47), pale = at(28, 42), glow = at(29, 42), green = at(4, 3);
        g.rect(0, 0, 64, 64, line);
        for (const auto& c : {std::array<float, 4>{9, 15, 6.6f, 6}, {23, 19.6f, 6.6f, 6.6f}, {40, 23, 9, 8.6f}, {56.6f, 15, 5.4f, 5}, {4, 33, 7.8f, 10.4f}, {24, 39.6f, 11.4f, 11.4f}, {45.6f, 35.6f, 5.2f, 5}, {63, 33, 9.4f, 10.4f}, {5, 47.6f, 4.4f, 4.4f}, {42, 47, 6.8f, 6.4f}, {55.4f, 52, 6.4f, 6.2f}, {13.4f, 55.4f, 6.8f, 6.6f}, {31, 62.6f, 10.6f, 10.4f}, {47.4f, 58, 4.4f, 4.4f}, {61, 63, 5, 5}, {0, 63, 6, 5.6f}}) {
            ringed(c[0], c[1], c[2], c[3], 0.7f, body); g.fig(oval(c[0] + c[2] * 0.14f, c[1] + c[3] * 0.10f, c[2] * 0.72f, c[3] * 0.72f), pale); g.fig(oval(c[0] + c[2] * 0.26f, c[1] + c[3] * 0.2f, c[2] * 0.36f, c[3] * 0.36f, 14), glow);
        }
        grass(9.4f, 70, green, ink);
    }
    void dune() { // a hollow in the moon's dust
        const Rgb sand = at(36, 2), line = at(12, 9), low = at(9, 34), mid = at(33, 40), pale = at(44, 18), white = at(57, 40);
        g.rect(0, 0, 64, 64, pale);
        g.fig(oval(28, 37, 27, 30, 40), low); g.fig(oval(33.6f, 34, 24, 27, 40), mid); g.fig(oval(39.6f, 27, 17.4f, 18, 36), pale);
        g.fig({{-1, 44}, {8, 58}, {14, 65}, {-1, 65}}, sand);
        Pts q; for (int k = 0; k <= 10; k++) { const float a = 0.05f + 1.1f * (float)k / 10; q.push_back({32 + 25.6f * std::cos(a), 36 + 28.6f * std::sin(a)}); } stroke(q, 2, white);
        grass(9.4f, 70, sand, line);
    }
    void ice_hills() {
        const Rgb snow = at(3, 1), line = at(22, 27), pale = at(12, 20), mid = at(30, 36), low = at(30, 50);
        const Rgb white = {255, 255, 255};
        g.rect(0, 0, 64, 64, pale);
        g.fig({{17, 31}, {46, 17}, {65, 26}, {65, 40}, {44, 45}, {27, 45}}, mix(pale, mid, 0.5f)); g.fig({{-1, 25}, {9, 25}, {27, 45}, {44, 45}, {65, 40}, {65, 65}, {-1, 65}}, mid);
        g.fig({{-1, 41}, {20, 49.6f}, {46, 60}, {65, 54}, {65, 65}, {-1, 65}}, low);
        for (const Pts& q : {Pts{{17, 31}, {46, 16.6f}, {58, 9}}, Pts{{46, 16.6f}, {65, 25}}, Pts{{-1, 24}, {8, 24.6f}, {16, 32}, {27, 44.6f}, {44, 44.6f}, {65, 40}}, Pts{{-1, 57.6f}, {20, 49.6f}}, Pts{{-1, 41}, {20, 49.6f}, {46, 60.4f}, {65, 54.4f}}}) {
            Pts low_ = q; for (auto& p : low_) p[1] += 1.9f;
            stroke(low_, 1.5f, white); stroke(q, 2, line);
        }
        grass(8.6f, 60.6f, snow, line);
    }
    void post() { g.rect(0, 0, 64, 64, at(40, 40)); const Rgb a = at(1, 9), b = at(24, 9); g.fill(Canvas::box(0, 0, 16.5f, 32.4f), [&](float x, float) { return x > 8 ? b : a; }); g.rect(16, 0, 16.4f, 32.4f, b); }
    void pig() {
        const Rgb skin = at(4, 30), hoof = at(2, 58), sole = at(12, 60), white = {250, 250, 250};
        g.rect(0, 0, 64, 64, skin); g.rect(0, 0, 64, 8, dark());
        lined({{25.6f, 20}, {30.6f, 20}, {37.4f, 29.6f}, {46, 36}, {58.4f, 36}, {66, 31}, {66, 50.4f}, {41, 50.4f}, {29.4f, 41}, {23.6f, 28.4f}}, 0.9f, white);
        for (float x : {46.4f, 57.4f}) { g.fig(oval(x, 19, 2.4f, 4), dark()); g.fig(oval(x - 1, 17.8f, 0.9f, 1.4f, 12), white); }
        for (float x : {49.4f, 54.6f}) g.fig(oval(x, 28, 2, 2.3f), dark());
        g.rect(0, 55.4f, 24, 9, ink); g.rect(0, 56, 7.6f, 9, hoof); g.rect(8.4f, 56, 7.2f, 9, sole); g.rect(16.4f, 56, 7.2f, 9, hoof); g.fig(oval(4, 63, 1.5f, 2.8f), white);
    }
    void penguin() {
        const Rgb coat = at(8, 40), gold = at(29, 1), band = at(32, 45), white = at(32, 55);
        g.rect(0, 0, 64, 64, coat); g.rect(28, 0, 4, 4, gold); g.rect(32, 0, 32, 32, dark());
        g.fig(gate(32, 8.6f, 31.6f, 65), ink); g.fig(gate(32, 7.8f, 32.4f, 65), white);
        for (float x : {29.2f, 35.4f}) { g.fig(oval(x, 38, 1.7f, 3.2f), dark()); g.fig(oval(x - 0.7f, 37, 0.6f, 1, 10), white); }
        g.rect(23.4f, 43.2f, 17.2f, 4.2f, ink); g.rect(24.2f, 43.9f, 15.6f, 2.8f, band);
    }
    void bear() {
        const Rgb fur = at(4, 4), gold = at(31, 50);
        g.rect(0, 0, 64, 64, fur);
        g.soft(20.6f, 34.6f, 20.2f, 29.4f, 9.6f, ink); g.soft(21.8f, 35.8f, 17.8f, 27, 8.6f, gold);
        for (float d : {1.f, 0.f}) { for (float x : {25.6f, 36.f}) g.fig(oval(x, 28.4f, 4 + d, 4 + d), d > 0 ? ink : gold); g.rect(25.6f, 24.6f - d, 10.4f, 6.2f + 1.6f * d, d > 0 ? ink : gold); }
        for (float x : {25.8f, 36.f}) { g.fig(oval(x, 16.6f, 4, 5.7f), dark()); g.fig({{x, 16}, {x - 4, 12}, {x - 4, 16.8f}}, {240, 236, 226}); }
        g.fig(oval(30.8f, 23, 3.2f, 1.9f), dark()); g.fig(oval(31.6f, 22.4f, 0.8f, 0.6f, 8), {240, 236, 226});
    }
    void soldier() { // the moon's: a green face with dark glasses, white below, a belt
        const Rgb skin = at(10, 20), white = {250, 250, 250}, grey = at(20, 61), gold = at(30, 53);
        g.rect(0, 0, 64, 64, white); g.rect(0, 0, 32, 33, skin); g.rect(0, 32, 64, 10, skin); g.rect(0, 0, 2, 8, white); g.rect(29, 0, 3, 3, white);
        for (float s : {-1.f, 1.f}) { const float x = 31.4f + s * 5; lined({{31.4f + s * 0.8f, 35.6f}, {31.4f + s * 9, 35.6f}, {31.4f + s * 7, 40}, {31.4f + s * 2.6f, 40}}, 0.7f, dark()); g.fig({{x - 2.6f, 36}, {x, 36}, {x - 1.4f, 37.8f}, {x - 2.6f, 37.4f}}, white); }
        g.rect(0, 41.8f, 64, 1.3f, ink); g.rect(0, 48.8f, 64, 3.4f, dark()); for (float x : {6.f, 17.f, 44.f, 55.f}) g.rect(x, 48.8f, 2, 3.4f, white);
        g.soft(26.6f, 49.4f, 9.4f, 5.6f, 1, ink); g.soft(27.8f, 50.4f, 7, 3.4f, 0.6f, gold);
        shade(0, 64, 57, 64, white, grey);
    }
    void leaf_drop() { // a palm's leaf, the trunk with its rings
        const Rgb deep = at(4, 30), light = at(30, 36), bark = at(54, 25), ring = at(54, 11);
        g.rect(0, 0, 49, 64, deep);
        auto drop = [&](float l, Rgb c) { Pts q = {{30, 7 - l * 2.2f}}; for (int k = 0; k <= 20; k++) { const float a = -0.42f + 3.98f * (float)k / 20; q.push_back({30 + (14.4f + l) * std::cos(a), 38 + (14.4f + l) * std::sin(a)}); } g.fig(q, c); };
        drop(1.6f, ink); drop(0, light);
        g.rect(49, 0, 15, 64, bark); for (float y : {10.4f, 37.4f, 60.6f}) { g.rect(49, y, 15, 2.4f, ring); g.rect(49, y + 2.4f, 15, 1.4f, mix(bark, {255, 255, 255}, 0.18f)); }
    }
    void petals() { // the round trees: three greens with a petal each, a rim of leaves, bark
        const float C[3][2] = {{0, 0}, {24, 0}, {0, 32}};
        for (const auto& c : C) {
            const Rgb out = at(c[0] + 2, c[1] + 28), in = at(c[0] + 12, c[1] + 20), top = at(c[0] + 2, c[1] + 3);
            g.rect(c[0], c[1], 24, 32, out); g.fig({{c[0], c[1]}, {c[0] + 24, c[1]}, {c[0] + 24, c[1] + 15}, {c[0] + 20.6f, c[1] + 12}, {c[0] + 3.4f, c[1] + 12}, {c[0], c[1] + 15}}, top);
            Pts q; for (int k = 0; k <= 16; k++) { const float a = 3.1415927f * (float)k / 16; q.push_back({c[0] + 12 + 8.6f * std::cos(a), c[1] + 14 + 15.6f * std::sin(a)}); } q.push_back({c[0] + 3.4f, c[1] + 11}); q.push_back({c[0] + 20.6f, c[1] + 11});
            g.fig(q, in);
        }
        for (float y : {32.f, 48.f}) { g.rect(24, y, 24, 16, at(26, y + 1)); const Rgb c = at(30, y + 12); g.rect(24, y + 6.6f, 24, 9.4f, c); g.fig(oval(31, y + 7, 3.6f, 3), c); g.fig(oval(39, y + 6.6f, 4.6f, 3.6f), c); }
        for (float x : {48.f, 56.f}) { g.rect(x, 0, 8, 32, at(x + 4, 10)); g.rect(x, 32, 8, 32, at(x + 4, 42)); }
    }
    void pipes() { // tubes, straps, a face: thin strips of it are on the bamboo and other small things
        for (float x = 0; x < 32; x++) { const Rgb a = at(x, 36); g.rect(x, 32, 1.02f, 32, a); }
        for (float x = 32; x < 64; x++) { g.rect(x, 0, 1.02f, 22, at(x, 10)); g.rect(x, 22, 1.02f, 10, at(x, 27)); }
        g.rect(0, 0, 32, 32, at(2, 24)); lined(oval(16, 8, 14, 7), 0.8f, at(16, 9));
        shade(32, 64, 32, 64, line_at(33, 63, 33), line_at(33, 59, 60));
        for (float x : {41.6f, 53.4f}) { ringed(x, 45.4f, 3.4f, 4.4f, 0.6f, {250, 250, 250}); g.fig(oval(x, 45.4f, 2, 3), dark()); }
        g.rect(60, 60, 4, 4, at(62, 62));
    }
    void bubbles() { // water and mud: round holes in a net
        const Rgb light = at(14, 14), mid = at(22, 14), edge = at(24, 12), deep = at(33, 2);
        g.rect(0, 0, 64, 64, light);
        static const float HOLE[][4] = {{33, 3.4f, 10, 9}, {49, 15.6f, 6.4f, 7.6f}, {24.4f, 23.4f, 7, 5}, {2.6f, 32, 9.4f, 9.6f}, {40.4f, 40, 9, 7.4f}, {17, 46.4f, 6.8f, 8.4f}, {33, 61, 10, 8.4f}, {1.4f, 2.4f, 6.4f, 6}, {62.4f, 2.4f, 6.6f, 6}, {2.4f, 62.4f, 6.4f, 5.4f}, {62.6f, 62, 6.6f, 6}, {63, 33.4f, 9.4f, 10}};
        const Rgb c[3] = {mid, edge, deep};
        for (int k = 0; k < 3; k++) for (const auto& h : HOLE) g.fig(oval(h[0], h[1], h[2] - 1.9f * (float)k + 0.6f, h[3] - 1.9f * (float)k + 0.6f, 24), c[k]);
    }
    void thatch() { // a picnic: a basket's weave, bread, what is in it
        const Rgb brown = at(2, 34), light = at(4, 11), deep = at(6, 6), cream = at(4, 41), crust = at(4, 52), low = at(4, 60);
        g.rect(0, 0, 64, 41, deep);
        for (int r = 0; r < 8; r++) for (float x = -4; x < 66; x += 4) { const float y = (float)r * 5, s = r & 1 ? 2.4f : -2.4f; g.fig({{x + 0.4f, y + 0.5f}, {x + 2.9f, y + 0.5f}, {x + 2.9f + s, y + 4.6f}, {x + 0.4f + s, y + 4.6f}}, r & 1 ? light : mix(light, brown, 0.5f)); }
        g.rect(0, 40, 42, 24, crust); g.rect(0, 56.6f, 42, 1.6f, ink); g.rect(0, 58.2f, 42, 6, low);
        for (float d : {0.9f, 0.f}) { g.rect(0, 40, 42, 5 + d, d > 0 ? ink : cream); for (float x : {8.f, 21.f, 34.f}) g.fig(oval(x, 45, 6.4f + d, 4.4f + d), d > 0 ? ink : cream); }
        g.rect(0, 39.4f, 64, 1, ink);
        static const struct { float y, h; } S[] = {{40, 6}, {46, 2.2f}, {48.2f, 4}, {52.2f, 2}, {54.2f, 2.4f}, {56.6f, 5.4f}, {62, 2.2f}};
        for (const auto& k : S) g.rect(42, k.y, 22, k.h, at(50, k.y + k.h / 2));
        for (float y : {47.9f, 56.4f}) g.rect(42, y, 22, 0.8f, ink);
    }
    void topiary() { const Rgb c = at(31, 13); g.fig(oval(31.2f, 12.8f, 10.2f, 10.2f, 28), c); g.soft(14, 21.6f, 34.6f, 19, 9.4f, c); g.soft(7, 39.8f, 49.6f, 22.8f, 11.2f, c); }
    void wheel() {
        const Rgb grey = at(50, 30), tyre = at(21, 7), leaf = at(4, 60);
        g.rect(0, 0, 64, 64, grey); g.fig(oval(21, 21, 17, 17, 36), ink); g.fig(oval(21, 21, 15, 15, 36), tyre); g.fig(oval(21, 21, 10.2f, 10.2f, 30), dark());
        shade(54, 64, 0, 12, at(58, 1), at(58, 10)); shade(54, 64, 37, 45, at(58, 38), at(58, 43)); g.rect(0, 55, 22, 9, leaf);
    }
    void cloth() {
        const Rgb pale = at(1, 8), light = at(6, 8), deep = at(5, 1);
        g.rect(0, 0, 64, 64, pale);
        for (int k = 0; k < 7; k++) { const float x = 4 + 9 * (float)k; g.rect(x, 0, 3, 64, deep); g.rect(x + 1, 0, 1.4f, 64, light); }
        for (int k = 0; k < 7; k++) { const float y = 3 + 9 * (float)k; g.rect(0, y, 64, 3, deep); g.rect(0, y + 0.9f, 64, 1.4f, light); }
    }
    void igloo(bool flag_left) { // the flag's cloth above, blocks of ice below
        const Rgb blue = at(30, 10); const Tones ice = {at(20, 40), {250, 253, 255}, at(20, 51)};
        g.rect(0, 0, 64, 28, ink); if (flag_left) g.rect(1.2f, -1, 64, 25.4f, blue); else g.rect(-1, -1, 62.6f, 25.4f, blue);
        const Rgb keep = ink; ink = by(at(0, 29), 0.62f);
        g.rect(0, 28, 64, 36, ink); row(28.4f, 52.4f, ice, {flag_left ? 42.6f : 21.6f}); row(52.4f, 78, ice, {flag_left ? 22.f : 43.f}); ink = keep;
    }
    void igloo_door() {
        const Tones ice = {at(20, 4), {250, 253, 255}, at(20, 11)};
        const Rgb keep = ink; ink = by(at(42, 5), 0.62f);
        g.rect(0, 0, 64, 64, ink); row(-10, 13.6f, ice, {42.6f}); row(13.6f, 38.4f, ice, {}, 0.4f, 64); row(38.4f, 63.4f, ice, {}, 0.4f, 64); ink = keep;
        g.fig(gate(28.6f, 18.6f, 14, 65), ink); g.fig(gate(28.6f, 17.4f, 15.2f, 65), dark());
    }
    void neon_box() { // the training's crate, as the game has it: black, a square in a square and their corners joined in violet light
        const Rgb glow = at(1, 30), black = at(32, 32);
        g.rect(0, 0, 64, 64, black);
        const int STEPS = 14;
        for (int k = 0; k <= STEPS; k++) { // the light fades to the black around: every line at once, from its widest
            const float t = (float)k / STEPS, w = 6.6f - 5.2f * t, e = 2 * w - 0.4f;
            const Rgb c = mix(black, glow, t * t);
            for (const auto& p : {std::array<float, 4>{0, 0, 13.6f, 13.6f}, {64, 0, 50.4f, 13.6f}, {0, 64, 13.6f, 50.4f}, {64, 64, 50.4f, 50.4f}}) stroke({{p[0], p[1]}, {p[2], p[3]}}, w * 0.8f, c);
            g.frame(13.6f, 13.6f, 36.8f, 36.8f, w, c); g.frame(0, 0, 64, 64, e * 0.8f, c);
        }
    }
    // the rocket's stand: bands of steel and a coloured one; `kind` 0: plain, 1: thin tubes, 2: a thick one, 3: where the coloured band turns
    void stand(int kind) {
        const Rgb steel = at(2, 5), white = {250, 250, 252}, low = at(60, 60), green = at(60, 17), light = at(60, 12);
        const Tones c = {steel, white, by(steel, 0.72f)};
        g.rect(0, 0, 64, 64, ink); block(-4, -4, 68, 7.8f, c); g.rect(0, 57.6f, 64, 3.6f, white); g.rect(0, 61.2f, 64, 3, low);
        auto green_band = [&] { g.rect(0, 8.6f, 64, 16.2f, by(green, 0.6f)); g.rect(0, 10, 64, 13.4f, green); g.rect(0, 11.6f, 64, 1.5f, light); };
        if (kind == 0) { green_band(); block(-4, 25.4f, 68, 40.8f, c); block(-4, 41, 68, 57, c); return; }
        if (kind == 3) {
            lined({{-2, -2}, {20, -2}, {20, 8}, {-2, 28}}, 0.6f, steel);
            solid({{0, 28.6f}, {20.6f, 9}, {65, 9}, {65, 24.6f}, {32, 24.6f}, {32, 55.4f}, {0, 55.4f}}, by(green, 0.6f)); solid({{1.4f, 29.4f}, {21.2f, 10.4f}, {65, 10.4f}, {65, 23.2f}, {30.6f, 23.2f}, {30.6f, 54}, {1.4f, 54}}, green);
            stroke({{3.6f, 53}, {3.6f, 30.4f}, {21.6f, 12.6f}, {65, 12.6f}}, 1.3f, light);
            solid({{34, 33}, {43.4f, 41.4f}, {43.4f, 55}, {34, 55}}, by(steel, 0.6f)); solid({{35, 25.6f}, {65, 25.6f}, {65, 40}, {44, 40}, {35, 31.4f}}, steel); g.rect(36.6f, 27, 30, 1.6f, white); block(44.8f, 41, 70, 56.4f, c); return;
        }
        green_band();
        for (float s : {-1.f, 1.f}) {
            auto X = [&](float a) { return 32 + s * a; };
            solid({{X(34), 25.8f}, {X(17), 25.8f}, {X(17), 31}, {X(26), 39.8f}, {X(34), 39.8f}}, steel); solid({{X(34), 27}, {X(18), 27}, {X(18), 28.6f}, {X(34), 28.6f}}, white);
            solid({{X(34), 41.4f}, {X(26.4f), 41.4f}, {X(26.4f), 55.4f}, {X(34), 55.4f}}, steel); g.rect(std::min(X(34), X(27)), 42.4f, 7, 1.5f, white);
            solid({{X(17), 33}, {X(24.6f), 40.4f}, {X(24.6f), 56}, {X(17), 56}}, by(steel, 0.6f));
        }
        if (kind == 2) { g.rect(16.6f, 25.4f, 30.8f, 35, ink); g.fill(Canvas::box(17.6f, 25.4f, 8, 35), [&](float x, float) { return x < 20 ? by(steel, 0.6f) : white; }); g.fill(Canvas::box(38.4f, 25.4f, 8, 35), [&](float x, float) { return x > 42 ? by(steel, 0.6f) : white; }); g.rect(25.4f, 25.4f, 13.2f, 35, white); g.rect(17.6f, 25.4f, 28.8f, 5.4f, by(steel, 0.75f)); g.rect(17.6f, 30.6f, 28.8f, 0.8f, ink); return; }
        g.rect(28, 25.4f, 8, 31, ink); g.rect(29, 29.6f, 6, 26, by(steel, 0.6f));
        for (float x : {15.4f, 23.4f, 40.6f, 48.6f}) { const float y = x > 20 && x < 44 ? 25.4f : 31; g.soft(x - 3.4f, y, 6.8f, 59.6f - y, 1.6f, ink); g.soft(x - 2.6f, y + 0.8f, 5.2f, 58 - y, 1.2f, steel); g.rect(x - 0.8f, y + 1.6f, 1.6f, 56 - y, white); }
    }
    void rocket() {
        const Rgb blue = at(30, 8), body = at(50, 41), pale = at(2, 1), mid = at(1, 14); const Tones c = {body, pale, by(body, 0.72f)};
        g.rect(0, 0, 64, 64, ink); g.rect(0, 0, 64, 3, pale); g.rect(0, 4, 64, 7.6f, blue); g.rect(0, 4, 64, 1.2f, by(blue, 0.7f));
        within(0, 12.4f, 64, 31.4f, [&] {
            for (float x : std::initializer_list<float>{-4, 23, 57}) block(x, 12.6f, x < 0 ? 8.6f : x < 30 ? 40.4f : 68, 20, c);
            for (float x : {-4.f, 29.f, 60.4f}) block(x, 20, x < 0 ? 4 : x < 40 ? 36 : 68, 28.6f, c);
            lined({{4.6f, 30}, {5.4f, 21}, {9.6f, 15.6f}, {21.6f, 15.6f}, {26, 21}, {27, 30}}, 0.8f, pale);
            g.soft(6.4f, 20, 10, 7, 1.6f, dark()); g.soft(20, 20, 6.4f, 7, 1.6f, dark()); g.rect(9.6f, 21.6f, 6, 1.2f, pale);
            for (float x : {40.6f, 45.4f, 53.4f}) { g.rect(x - 2.4f, 12, 4.8f, 18, ink); g.rect(x - 1.7f, 12, 3.4f, 18, mid); g.rect(x - 0.4f, 12, 1.4f, 18, pale); }
            g.rect(0, 28.6f, 64, 1.4f, pale);
        });
        within(0, 32, 32, 64, [&] {
            g.rect(0, 32, 32, 32, pale); lined({{-1, 45.4f}, {10, 36}, {33, 36}, {33, 43.4f}, {16, 43.4f}, {16, 60}, {-1, 60}}, 0.8f, blue);
            block(17.6f, 44.6f, 40, 51.6f, c); block(22.6f, 52, 40, 60, c); g.rect(17, 52, 5, 8, by(body, 0.6f)); g.rect(0, 60.6f, 32, 0.8f, ink); g.rect(0, 63, 32, 1, by(body, 0.6f));
        });
        within(32, 32, 64, 64, [&] {
            g.rect(32, 32, 32, 32, ink); for (float x : {35.8f, 41.f, 46.4f, 52.f, 57.6f}) { g.rect(x - 1.8f, 38, 3.6f, 24, mid); g.rect(x - 0.4f, 38, 1.4f, 24, pale); }
            g.rect(32, 32, 32, 5, pale); block(43, 33, 62, 47.6f, c, 2.4f); block(33.6f, 51, 62, 62, c, 2.4f); g.rect(32, 62.4f, 32, 2, pale);
        });
    }
    void leaves() { // a bush, a sprig of it, the stem
        const Rgb deep = at(16, 21), light = at(11, 8), stem = at(10, 57);
        auto leaf = [&](float x, float y, float turn) {
            const float a = turn * 0.0174533f, c = std::cos(a), s = std::sin(a);
            auto part = [&](float r, float w, float from, Rgb k) { Pts q; for (int i = 0; i <= 14; i++) { const float t = from + (from > 0 || from < 0 ? 3.1415927f : 6.2831853f) * (float)i / 14, u = r * std::cos(t), v = w * std::sin(t); q.push_back({x + u * c - v * s, y + u * s + v * c}); } g.fig(q, k); };
            part(7.6f, 4.4f, 0, ink); part(6.8f, 3.6f, 0, deep); part(6.8f, 3.6f, -3.1415927f, light);
        };
        for (const auto& p : {std::array<float, 3>{10.4f, 9, 90}, {31.4f, 11, 90}, {48.4f, 9, 90}, {20, 14, -50}, {41, 14, -55}, {56, 17, 0}, {8, 21, 40}, {17, 24, -45}, {27, 23, 45}, {39, 22, -45}, {50, 22, 45}, {8, 32, 45}, {17, 37, -45}, {28, 32, 45}, {38, 29, -40}, {38, 36, -30}, {49, 32, 45}, {35, 55, 0}, {46, 49, -50}, {56, 50, -45}, {51, 57, 45}}) leaf(p[0], p[1], p[2]);
        g.rect(0, 51, 23, 13, ink); g.rect(0, 52, 23, 11, by(stem, 0.7f)); g.rect(0, 55, 23, 4.6f, stem);
    }
};
