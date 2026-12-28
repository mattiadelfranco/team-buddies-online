// hd_hill.h - the ground in the middle of the story map's islands, one for each world: the game's own shape made round and smooth, iced as
// the island around it is. Included by hd_arms.cpp. The axis is the mesh's x; it is 256 from its foot to the island's top, 768 across.
struct HillLook {
    u32 hash; float foot;     // where its mesh begins
    Rgb8 ground, pale, dark;  // the icing, what is lighter on it, and darker
    float bed;                // the water's height over the foot, the slopes that go down to it are caramel; 0: none
    float mounds;             // over this height it is a mound, 0: none; what sticks out of it hides what is behind: drawn at its own place
    std::array<u8, 4> own;    // where in the picture the ground's faces are: u, v from and to; the others stay the game's (a temple, rocks)
};
const HillLook HILLS[] = {
    {0x12F3EC19, -256, {60, 168, 74}, {116, 208, 104}, {42, 138, 66}, 281, 0, {0, 0, 255, 255}},
    {0xC7AEB0BF, 0, {228, 208, 162}, {250, 238, 204}, {204, 180, 130}, 0, 410, {0, 0, 255, 255}},
    {0xEAC3C5EB, 0, {64, 184, 70}, {126, 222, 104}, {42, 152, 60}, 0, 0, {0, 48, 20, 63}},
    {0x3B2DF894, 0, {38, 140, 72}, {88, 184, 104}, {26, 110, 62}, 256, 0, {0, 0, 255, 255}},
    {0xA0B00B3C, 0, {240, 246, 253}, {255, 255, 255}, {206, 224, 242}, 0, 0, {20, 0, 32, 12}},
    {0xFF986A3A, 0, {108, 184, 58}, {164, 216, 88}, {78, 152, 50}, 0, 0, {12, 0, 28, 12}},
    {0xDA7D46B6, 0, {248, 194, 62}, {255, 226, 124}, {222, 158, 44}, 0, 330, {0, 0, 255, 255}},
    {0x68626BB2, 0, {74, 204, 122}, {138, 232, 160}, {46, 172, 100}, 0, 0, {20, 0, 40, 12}},
};
const HillLook* hill_look(u32 hash) {
    for (const HillLook& h : HILLS) if (h.hash == hash) return &h;
    return nullptr;
}
bool hill_own(const HillLook& h, int u0, int v0, int u1, int v1) { return u0 >= h.own[0] && v0 >= h.own[1] && u1 <= h.own[2] && v1 <= h.own[3]; }

struct HillMesh {
    struct V { float p[3]; float n[3] = {}, even[3] = {}; float in[3] = {}; bool lip = false; }; // even: the plane it lies in; lip: on the edge of a slope down to water, `in` the way there
    struct F { int n, c[4]; bool own; };
    std::vector<V> v;
    std::vector<F> f;
    int corner(const float (&p)[3]) {
        for (size_t i = 0; i < v.size(); i++) if (std::fabs(v[i].p[0] - p[0]) < 2 && std::fabs(v[i].p[1] - p[1]) < 2 && std::fabs(v[i].p[2] - p[2]) < 2) return (int)i;
        V q; for (int k = 0; k < 3; k++) q.p[k] = p[k];
        v.push_back(q);
        return (int)v.size() - 1;
    }
    HillMesh(u32 a, const HillLook& look) { // the game's model: corners by number, then faces of them
        int at[64] = {};
        for (int guard = 0; guard < 4096; guard++) {
            const u32 w = mem_read32(a);
            if (!w) break;
            const int i[4] = {(int)(w & 63), (int)(w >> 6 & 63), (int)(w >> 12 & 63), (int)(w >> 18 & 63)};
            if (!(w >> 31)) {
                auto half = [&](int k, int up) { return (float)(s16)(mem_read32(a + 4 * (u32)k) >> (16 * up)); };
                const float z[3] = {half(9, 0), half(4, 0), half(4, 1)};
                for (int k = 0; k < 3; k++) at[i[k]] = corner({half(1 + k, 0) - look.foot, half(1 + k, 1), z[k]});
                a += 40;
                continue;
            }
            F q{i[3] ? 4 : 3, {at[i[0]], at[i[1]], at[i[2]], at[i[3]]}, true};
            a += 4;
            if (w >> 30 & 1) {
                int u0 = 255, v0 = 255, u1 = 0, v1 = 0;
                for (int k = 0; k < q.n; k++) {
                    const u32 t = mem_read32(a + 4 * (u32)(k / 2)) >> (16 * (k % 2));
                    u0 = std::min(u0, (int)(t & 255)); u1 = std::max(u1, (int)(t & 255)); v0 = std::min(v0, (int)(t >> 8 & 255)); v1 = std::max(v1, (int)(t >> 8 & 255));
                }
                q.own = hill_own(look, u0, v0, u1, v1);
                a += 8;
            }
            f.push_back(q);
        }
    }
};

Arm hill(const HillLook& look, u32 mesh) {
    Arm a;
    a.hash = look.hash; a.when = HdArm::GROUND; a.round = true;
    enum { TOP, PALE, DARK, SIDE, LOW, LINE, BANK, RISE };
    auto of = [](Rgb8 c, u8 low, u8 ink) { return Look{c.r, c.g, c.b, low, ink, 0}; };
    a.looks = {of(look.ground, 150, 0), of(look.pale, 190, 0), of(look.dark, 150, 0), {214, 142, 62, 120, 1, 0}, {164, 94, 38, 120, 1, 0}, {92, 48, 22, 200, 1, 0}, {206, 136, 60, 130, 1, 0}, of(look.ground, 150, 1)};
    HillMesh m(mesh, look);
    const float WIDE = 768, HIGH = 256;
    auto wide = [](const float* p) { return std::hypot(p[1], p[2]); };
    float way = 1; // which way round its faces go: the ground looks up
    auto normal = [&](const HillMesh::F& q, int i, float (&n)[3]) {
        const float *o = m.v[(size_t)q.c[0]].p, *s = m.v[(size_t)q.c[1]].p, *t = m.v[(size_t)q.c[2]].p;
        if (i) { o = m.v[(size_t)q.c[1]].p; s = m.v[(size_t)q.c[2]].p; t = m.v[(size_t)q.c[3]].p; }
        const float e[3] = {s[0] - o[0], s[1] - o[1], s[2] - o[2]}, g[3] = {t[0] - o[0], t[1] - o[1], t[2] - o[2]};
        for (int k = 0; k < 3; k++) n[k] = e[(k + 1) % 3] * g[(k + 2) % 3] - e[(k + 2) % 3] * g[(k + 1) % 3];
        for (float& c : n) c *= (i ? -way : way);
    };
    auto unit3 = [](float (&n)[3]) { const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); if (l > 0) for (float& c : n) c /= l; };
    auto side_of = [&](const HillMesh::F& q) { for (int k = 0; k < q.n; k++) if (m.v[(size_t)q.c[k]].p[0] < 200) return true; return false; };
    auto bank_of = [&](const HillMesh::F& q) {
        float low = 1e9f, high = 0;
        for (int k = 0; k < q.n; k++) { const float h = m.v[(size_t)q.c[k]].p[0]; low = std::min(low, h); high = std::max(high, h); if (wide(m.v[(size_t)q.c[k]].p) > 750) return false; }
        return look.bed > 0 && low < look.bed + 6 && high > low + 20;
    };
    std::vector<const HillMesh::F*> ground;
    for (const auto& q : m.f) if (q.own && !side_of(q)) ground.push_back(&q);
    float up_ = 0;
    for (const auto* q : ground) { float n[3]; normal(*q, 0, n); up_ += n[0]; }
    if (up_ < 0) way = -1;
    for (const auto* q : ground) for (int i = 0; i < q->n - 2; i++) {
        float n[3];
        normal(*q, i, n);
        const bool bank = bank_of(*q);
        for (int k = i; k < i + 3; k++) { auto& v = m.v[(size_t)q->c[k]]; for (int c = 0; c < 3; c++) { v.even[c] += n[c]; if (!bank) v.n[c] += n[c]; else if (c) v.in[c] += n[c]; } v.lip = v.lip || bank; }
    }
    for (auto& v : m.v) {
        unit3(v.even); unit3(v.n); unit3(v.in);
        const float r = wide(v.p);
        if (r > 755) { v.even[0] = 1; v.even[1] = v.even[2] = 0; v.n[0] = 0.5f; v.n[1] = 0.866f * v.p[1] / r; v.n[2] = 0.866f * v.p[2] / r; }
    }
    // the mounds: pieces that hang together of what is higher than the ground
    int mounds = 0;
    std::vector<u8> around;
    if (look.mounds) {
        auto high = [&](const HillMesh::F& q) { float h = 0; for (int k = 0; k < q.n; k++) h = std::max(h, m.v[(size_t)q.c[k]].p[0]); return h > look.mounds; };
        std::vector<int> of_face(ground.size(), 0);
        for (size_t s = 0; s < ground.size(); s++) {
            if (of_face[s] || !high(*ground[s]) || mounds == HILL_MOUNDS) continue;
            of_face[s] = ++mounds;
            for (bool more = true; more;) {
                more = false;
                for (size_t i = 0; i < ground.size(); i++) if (!of_face[i] && high(*ground[i])) for (size_t j = 0; j < ground.size() && !of_face[i]; j++) if (of_face[j] == mounds)
                    for (int x = 0; x < ground[i]->n; x++) for (int y = 0; y < ground[j]->n; y++) if (ground[i]->c[x] == ground[j]->c[y]) { of_face[i] = mounds; more = true; }
            }
        }
        for (size_t i = 0; i < ground.size(); i++) if (of_face[i]) {
            a.mound.push_back({of_face[i] - 1, ground[i]->n, {}});
            for (int k = 0; k < ground[i]->n; k++) { const float* p = m.v[(size_t)ground[i]->c[k]].p; a.mound.back().at[k] = {p[0] + look.foot, p[1], p[2]}; }
        }
        a.mounds = of_face;
        around.assign(ground.size(), 0);
        for (size_t i = 0; i < ground.size(); i++) if (!of_face[i]) for (size_t j = 0; j < ground.size(); j++) if (of_face[j])
            for (int x = 0; x < ground[i]->n; x++) for (int y = 0; y < ground[j]->n; y++) if (ground[i]->c[x] == ground[j]->c[y]) around[i] = (u8)of_face[j];
    }
    auto put = [&](const float (&p)[3], const float (&n)[3], const float (&out)[3]) {
        a.corners.push_back({{p[0] + look.foot, p[1], p[2]}, {n[0], n[1], n[2]}, {out[0], out[1], out[2]}});
        return (u16)(a.corners.size() - 1);
    };
    auto face = [&](int look_, u8 part, std::initializer_list<u16> c) {
        a.faces.push_back({(u8)look_, false, (u16)c.size(), (u32)a.index.size()});
        a.index.insert(a.index.end(), c);
        a.part.push_back(part);
    };
    struct Tri { float p[3][3]; bool bank; };
    std::vector<Tri> tops; // for what lies on the ground
    // each triangle in 16, drawn out toward the planes its corners lie in, and the 16 sides made a circle
    auto bent = [&](const HillMesh::V* const (&c)[3], const float (&b)[3], float (&p)[3]) {
        float flat[3] = {}, to[3] = {};
        for (int k = 0; k < 3; k++) for (int i = 0; i < 3; i++) flat[k] += b[i] * c[i]->p[k];
        for (int i = 0; i < 3; i++) {
            float d = 0;
            if (!c[i]->lip) for (int k = 0; k < 3; k++) d += (flat[k] - c[i]->p[k]) * c[i]->even[k];
            for (int k = 0; k < 3; k++) to[k] += b[i] * (flat[k] - d * c[i]->even[k]);
        }
        for (int k = 0; k < 3; k++) p[k] = flat[k] + 0.7f * (to[k] - flat[k]);
        for (int i = 0; i < 3; i++) { // along a lip an arc from corner to corner
            const HillMesh::V *s = c[i], *t = c[(i + 1) % 3];
            if (!s->lip || !t->lip || std::fabs(s->p[0] - t->p[0]) > 12) continue;
            float bow = 0;
            for (int k = 1; k < 3; k++) bow -= (t->in[k] - s->in[k]) * (t->p[k] - s->p[k]) / 8;
            for (int k = 1; k < 3; k++) p[k] -= 4 * b[i] * b[(i + 1) % 3] * bow * (s->in[k] + t->in[k]) / 2;
        }
        const float r = wide(p), step = 0.39269908f, t = std::atan2(p[2], p[1]), off = t - step * (std::floor(t / step) + 0.5f), chord = WIDE * std::cos(step / 2) / std::cos(off);
        const float w = std::clamp((r - 560) / (chord - 560), 0.f, 1.f), k = 1 + (WIDE / chord - 1) * w;
        p[1] *= k; p[2] *= k;
    };
    const int N = 4;
    for (size_t g = 0; g < ground.size(); g++) for (int i = 0; i < ground[g]->n - 2; i++) {
        const HillMesh::F& q = *ground[g];
        const bool bank = bank_of(q);
        const HillMesh::V* const c[3] = {&m.v[(size_t)q.c[i]], &m.v[(size_t)q.c[i + 1]], &m.v[(size_t)q.c[i + 2]]};
        float own[3];
        normal(q, i, own); unit3(own);
        u16 at[N + 1][N + 1];
        float where[N + 1][N + 1][3];
        for (int y = 0; y <= N; y++) for (int x = 0; x + y <= N; x++) {
            const float b[3] = {1 - (float)(x + y) / N, (float)x / N, (float)y / N};
            float n[3] = {}, e[3] = {};
            bent(c, b, where[y][x]);
            for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) { n[k] += b[j] * (bank ? own[k] * 0.4f + c[j]->even[k] * 0.6f : c[j]->n[k]); e[k] += b[j] * c[j]->even[k]; }
            unit3(n); unit3(e);
            at[y][x] = put(where[y][x], n, e);
        }
        const u8 part = !a.mounds.empty() && a.mounds[g] ? (u8)(HILL_MOUND + a.mounds[g] - 1) : (u8)HILL_TOP;
        for (int y = 0; y < N; y++) for (int x = 0; x + y < N; x++) for (int up = 0; up < (x + y < N - 1 ? 2 : 1); up++) {
            const int t[3][2] = {{up ? y + 1 : y, up ? x + 1 : x}, {y, x + 1}, {y + 1, x}};
            a.foot.resize(a.faces.size() + 1, 0);
            if (!around.empty()) a.foot.back() = around[g];
            face(bank ? BANK : part == HILL_TOP ? TOP : RISE, part, {at[t[0][0]][t[0][1]], at[t[1][0]][t[1][1]], at[t[2][0]][t[2][1]]});
            if (part != HILL_TOP) continue;
            Tri o; o.bank = bank || (!around.empty() && around[g]);
            for (int j = 0; j < 3; j++) for (int k = 0; k < 3; k++) o.p[j][k] = where[t[j][0]][t[j][1]][k];
            tops.push_back(o);
        }
        if (!bank) continue;
        // under the water a bed, where the bank's round edge leaves the water's straight one; along its top the icing, thicker
        for (int s = 0; s < 3; s++) {
            const HillMesh::V *p = c[s], *r = c[(s + 1) % 3];
            const bool low = p->p[0] < look.bed + 6 && r->p[0] < look.bed + 6, high = p->p[0] > look.bed + 12 && r->p[0] > look.bed + 12;
            if (!low && !high) continue;
            u16 in[N + 1], out[N + 1];
            for (int j = 0; j <= N; j++) {
                float b[3] = {}, w[3], way[3] = {0, 0, 0}, to[3];
                b[s] = 1 - (float)j / N; b[(s + 1) % 3] = (float)j / N;
                bent(c, b, w);
                for (int k = 1; k < 3; k++) way[k] = b[s] * p->in[k] + b[(s + 1) % 3] * r->in[k];
                unit3(way);
                const float up[3] = {1, 0, 0}, reach = low ? 40.f : -20.f;
                for (int k = 0; k < 3; k++) to[k] = w[k] + way[k] * reach;
                w[0] += low ? -2 : 2; to[0] += low ? -2 : 2;
                in[j] = put(w, up, up); out[j] = put(to, up, up);
            }
            for (int j = 0; j < N; j++) face(low ? BANK : PALE, low ? HILL_BED : HILL_LAID, {in[j], in[j + 1], out[j + 1], out[j]});
        }
    }
    // the side: caramel, the icing runs down it
    const int LOBES = 24, STEPS = 6, M = LOBES * STEPS;
    float turn[M + 1], drip[M + 1];
    for (int i = 0; i <= M; i++) {
        static const float LONG[6] = {104, 60, 86, 118, 66, 92};
        const float d = -std::cos(3.1415927f * (float)(i % STEPS) / STEPS);
        turn[i] = 6.2831853f * ((float)(i / STEPS) + (d + 1) / 2) / LOBES;
        drip[i] = 176 - LONG[i / STEPS % 6] * std::sqrt(std::max(0.f, 1 - d * d));
    }
    auto band = [&](int look_, auto from, auto to) {
        auto on = [&](float h, int i) { const float y = std::cos(turn[i]), z = std::sin(turn[i]), r = h > HIGH ? WIDE - 10 : WIDE, up = h > 250 ? 0.5f : 0.f, o = h > 250 ? 0.866f : 1.f; return put({h, r * y, r * z}, {up, o * y, o * z}, {h > 128 ? 0.7f : -0.7f, y, z}); };
        for (int i = 0; i < M; i++) face(look_, HILL_SIDE, {on(from(i), i), on(from(i + 1), i + 1), on(to(i + 1), i + 1), on(to(i), i)});
    };
    band(LOW, [](int) { return 0.f; }, [](int) { return 34.f; });
    band(SIDE, [](int) { return 34.f; }, [&](int i) { return drip[i] - 12; });
    band(LINE, [&](int i) { return drip[i] - 12; }, [&](int i) { return drip[i]; });
    band(TOP, [&](int i) { return drip[i]; }, [&](int) { return HIGH; });
    band(TOP, [&](int) { return HIGH; }, [&](int) { return HIGH + 6; }); // under the ground's edge
    for (int i = 0; i < M; i++) { // seen from below while it comes
        auto low = [&](float r, int j) { return put({0, r * std::cos(turn[j]), r * std::sin(turn[j])}, {-1, 0, 0}, {-1, 0, 0}); };
        face(LOW, HILL_SIDE, {low(WIDE, i), low(WIDE, i + 1), low(0, i)});
    }
    // the patches, as on the island, wherever the ground is even enough
    auto height = [&](float y, float z, float& h) {
        for (const Tri& t : tops) {
            const float (*p)[3] = t.p;
            const float d = (p[1][1] - p[0][1]) * (p[2][2] - p[0][2]) - (p[2][1] - p[0][1]) * (p[1][2] - p[0][2]);
            if (std::fabs(d) < 1e-3f) continue;
            const float u = ((y - p[0][1]) * (p[2][2] - p[0][2]) - (p[2][1] - p[0][1]) * (z - p[0][2])) / d, v = ((p[1][1] - p[0][1]) * (z - p[0][2]) - (y - p[0][1]) * (p[1][2] - p[0][2])) / d;
            if (u < -0.01f || v < -0.01f || u + v > 1.01f) continue;
            h = p[0][0] + u * (p[1][0] - p[0][0]) + v * (p[2][0] - p[0][0]);
            return !t.bank;
        }
        return false;
    };
    struct Blot { float t, half, r, w; };
    std::vector<Blot> laid;
    for (int k = 0; k < 90 && laid.size() < 9; k++) {
        const Blot b{(float)k * 2.399963f, k % 3 ? 0.10f + 0.05f * (float)(k % 4) : 0.2f, 330.f + (float)(k * 83 % 330), 26.f + (float)(k * 7 % 5) * 6};
        auto spot = [&](float s, float w, float& y, float& z) { // around its outline, 0 to 1
            const float half = b.half * 480 / b.r, l = 4 * half * b.r, c = 6.2831853f * w;
            float d = s * (l + c), t, r;
            const float straight = l / 2, bow = c / 2;
            if (d < straight) { t = b.t - half + 2 * half * d / straight; r = b.r + w; }
            else if (d < straight + bow) { const float e = 3.1415927f * (d - straight) / bow; y = b.r * std::cos(b.t + half) + w * std::cos(b.t + half + e); z = b.r * std::sin(b.t + half) + w * std::sin(b.t + half + e); return; }
            else if (d < 2 * straight + bow) { t = b.t + half - 2 * half * (d - straight - bow) / straight; r = b.r - w; }
            else { const float e = 3.1415927f * (d - 2 * straight - bow) / bow; y = b.r * std::cos(b.t - half) + w * std::cos(b.t - half + 3.1415927f + e); z = b.r * std::sin(b.t - half) + w * std::sin(b.t - half + 3.1415927f + e); return; }
            y = r * std::cos(t); z = r * std::sin(t);
        };
        const int K = 48;
        float low = 1e9f, high = -1e9f;
        bool good = true;
        for (int i = 0; i < K && good; i++) for (float w : {b.w + 30, b.w * 0.4f}) {
            float y, z, h = 0;
            spot((float)i / K, w, y, z);
            good = good && std::hypot(y, z) < 725 && height(y, z, h);
            low = std::min(low, h); high = std::max(high, h);
        }
        for (const Blot& o : laid) {
            const float d = std::hypot(b.r * std::cos(b.t) - o.r * std::cos(o.t), b.r * std::sin(b.t) - o.r * std::sin(o.t));
            if (d < 250) good = false;
        }
        if (!good || high - low > 26) continue;
        laid.push_back(b);
        for (int over = 0; over < 2; over++) {
            const float w = b.w + (over ? 0 : 9), up[3] = {1, 0, 0};
            u16 edge[K], mid[K];
            for (int i = 0; i < K; i++) {
                float y, z, h = high;
                spot((float)i / K, w, y, z); height(y, z, h);
                edge[i] = put({h + 1, y, z}, up, up);
                spot((float)i / K, 0, y, z); height(y, z, h);
                mid[i] = put({h + 1, y, z}, up, up);
            }
            for (int i = 0; i < K; i++) face(over ? DARK : PALE, HILL_LAID, {edge[i], edge[(i + 1) % K], mid[(i + 1) % K], mid[i]});
        }
    }
    for (Corner& c : a.corners) for (float& v : c.out) v = std::clamp(v, -1.98f, 1.98f);
    return a;
}

// Its parts as the camera sees them: the farther ones first
void hill_draw(const Arm& a, const HdArmView& v, const std::function<void(const Face&, bool)>& put) {
    struct Seen { u32 i; bool ink; float far_; };
    static std::vector<Seen> seen;
    std::array<std::array<float, 3>, HILL_MOUNDS> middle{};
    std::array<int, HILL_MOUNDS> count{};
    for (const Arm::Mound& m : a.mound) { count[(size_t)m.which]++; for (size_t k = 0; k < 3; k++) middle[(size_t)m.which][k] += (m.at[0][k] - middle[(size_t)m.which][k]) / (float)count[(size_t)m.which]; }
    auto go = [&](int part) {
        seen.clear();
        for (size_t i = 0; i < a.faces.size(); i++) {
            const bool around = part >= HILL_MOUND && i < a.foot.size() && a.foot[i] == part - HILL_MOUND + 1; // what the game has under the ground before it stays under it
            if (a.part[i] != part && !around) continue;
            const Face& f = a.faces[i];
            const float *p = a.corners[a.index[f.first]].p, *q = a.corners[a.index[f.first + 1]].p, *r = a.corners[a.index[f.first + 2]].p, *m = a.corners[a.index[f.first]].n;
            const double u[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, w[3] = {r[0] - p[0], r[1] - p[1], r[2] - p[2]};
            const double n[3] = {u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]};
            double toward = 0, way = 0, d = 0;
            for (int k = 0; k < 3; k++) toward += n[k] * (v.eye[k] - p[k]), way += n[k] * m[k], d += std::pow((p[k] + q[k] + r[k]) / 3 - v.eye[k], 2);
            if (around) {
                const std::array<float, 3>& c = middle[(size_t)(part - HILL_MOUND)];
                if ((p[1] - c[1]) * (v.eye[1] - c[1]) + (p[2] - c[2]) * (v.eye[2] - c[2]) < 0) continue;
            }
            if (v.turn == HdPacket::APRON) { // only what lies between the pad and the camera
                const double e = std::hypot(v.eye[1], v.eye[2]), y = (p[1] + q[1] + r[1]) / 3, z = (p[2] + q[2] + r[2]) / 3;
                if ((y * v.eye[1] + z * v.eye[2]) / e < 300 || std::hypot(y, z) < 420 || std::fabs(y * v.eye[2] - z * v.eye[1]) / e > 330) continue;
            }
            const bool ink = (toward > 0) != (way > 0);
            if (!ink || (v.ink > 0 && a.looks[f.look].ink && v.turn != HdPacket::APRON)) seen.push_back({(u32)i, ink, (float)d});
        }
        if (part != HILL_LAID && part != HILL_SIDE) std::sort(seen.begin(), seen.end(), [](const Seen& x, const Seen& y) { return x.far_ > y.far_; });
        else std::stable_partition(seen.begin(), seen.end(), [](const Seen& x) { return x.ink; });
        for (const Seen& s : seen) put(a.faces[s.i], s.ink);
    };
    if (v.turn == HdPacket::BED) go(HILL_BED);
    else if (v.turn >= HdPacket::MOUND) go(HILL_MOUND + v.turn - HdPacket::MOUND);
    else {
        if (v.turn == HdPacket::WHOLE) go(HILL_SIDE);
        go(HILL_TOP); go(HILL_LAID);
    }
}
