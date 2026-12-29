// gpu_hw.h - the hardware renderer's part that knows no graphics API (the rest: gpu_sdlgpu.cpp): the vertex and constant
// layouts of gpu.hlsl, what waits to be drawn and in which order, and what of the HD look is worked out on the processor.
// A backend supplies the render targets and the drawing. The two pictures of a battle lie one below the other in one target
// (screen.h), and places are given in its dots, whatever the resolution is.
#pragma once
#include "game/console/psx.h"
#include "game/hd/models/hd_card.h"
#include "game/hd/models/hd_textured.h"
#include "game/hd/ground/hd_world.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

constexpr int TARGET_WIDE = 1024, TARGET_HIGH = 512;   // of what the renderer draws in, in the game's dots

struct HwVertex {
    float x, y, w;           // w: how far it is; the vertex shader multiplies the position by it
    u32 color;
    float u, v;              // on its picture
    u32 cell;                // of the backdrop's picture (hd_back), from 1 on; 0: it has only its colour
};
static_assert(sizeof(HwVertex) == 28, "the vertex layout of gpu_sdlgpu.cpp");

struct DrawCB {
    float strength;          // the drawn colours are multiplied by it
    s32 scale;
    s32 copy_off[2];
    float rect[4];
    float fill[4];
};
static_assert(sizeof(DrawCB) == 48, "gpu.hlsl's Draw");

struct HwRect { int x0, y0, x1, y1; }; // render target pixels, x1 / y1 exclusive

void write_png(const std::string& path, const u8* rgba, int w, int h, int pitch); // platform_common.cpp

// The vertices that wait to be drawn: what the renderers use of a vector, but the room resize(n) adds is left as it is, for
// the caller to write all of it (filling it first was a quarter of an in-between picture's time with the HD ground).
struct HwBatch {
    HwVertex* p = nullptr;
    size_t n = 0, room = 0;
    HwBatch() = default;
    HwBatch(const HwBatch&) = delete;
    HwBatch& operator=(const HwBatch&) = delete;
    ~HwBatch() { free(p); }
    void need(size_t m) {
        if (m <= room) return;
        room = std::max({m, room * 2, (size_t)4096});
        p = (HwVertex*)realloc(p, room * sizeof(HwVertex));
        if (!p) fatal("no memory for %zu vertices", room);
    }
    size_t size() const { return n; }
    bool empty() const { return !n; }
    HwVertex* data() { return p; }
    HwVertex& operator[](size_t i) { return p[i]; }
    void clear() { n = 0; }
    void push_back(const HwVertex& v) { const HwVertex o = v; need(n + 1); p[n++] = o; }
    void resize(size_t m) { need(m); n = m; }
};

struct HwRenderer : Renderer {
    int S = 1;
    int MS = 1;                    // samples per pixel of the render target (MSAA)
    int want_ms = 1;               // what the setting asked for when it was made (the GPU may give fewer)
    int want_s = 1;                // the same for S (may be smaller: video memory)
    int copy_off[2] = {0, 0};      // for the next constants (ps_copy)
    HwBatch batch;
    bool batch_mixed = false;     // with what is there, else it covers it
    int batch_mode = 0;           // how: an HdMix, or BLEND_TIMES
    float batch_over = 0, next_over = 0; // > 0: a see-through batch of the port's own, so much of it covers what is there (hd_model);
                                         // < 0: what is there times its colour, for an opacity of each corner's own (mode BLEND_TIMES)
    HdDeep batch_deep = DEEP_OFF;       // GpuDrawState's
    int batch_thing = 0;
    using Picture = std::shared_ptr<const HdPicture>;
    Picture batch_picture;              // of hd_pictured(); null: the batch has none of the HD look's
    int things = 0;                     // the last number given to a thing here (hd_as_one)
    struct Run { size_t from; bool mixed; int mode; float over; HwRect scissor; HdDeep deep; int thing; Picture picture; }; // a renderer that draws several in one pass (joins()): the
    std::vector<Run> runs; // batch's parts before the current one, which starts at run_from
    size_t run_from = 0;
    virtual bool joins() const { return false; }
    static constexpr int BLEND_TIMES = MIX_COUNT;
    // how much counts of what is drawn, and of what is there, in a see-through batch of that mode and `over`
    static float blend_source(int mode, float over) { static const float f[MIX_COUNT + 1] = {0.5f, 1.0f, 1.0f, 1.0f}; return over > 0 ? over : f[mode]; }
    static float blend_target(int mode, float over) { return over > 0 ? 1 - over : mode == MIX_HALVES ? 0.5f : 1.0f; }
    HwRect batch_scissor = {};
    // frame interpolation: in-between frames are drawn into a target covering only the displayed buffer; the
    // viewport is shifted so everything keeps its place
    bool redirect = false;          // drawing an in-between frame
    int tox = 0, toy = 0;           // that target's origin in render-target pixels

    // ------------------------------------------------------------ the backend
    virtual void create_targets(int scale, int samples) = 0; // sets S, MS, want_s, want_ms
    virtual void move_targets(int scale, int samples) = 0; // the same while the game runs: what the old ones show goes into the new
    virtual void fill_rect(int x, int y, int w, int h, const float* col) = 0;
    virtual void veil_save(int x, int y, int w, int h) = 0; // the target drawn into, there, is kept
    virtual void veil_mix(int x, int y, int w, int h) = 0;  // half of what was kept over what is there now

    // the resolution or the sample count changed since the targets were made
    bool targets_stale() const {
        return want_s != render_scale() || want_ms != aa_samples(settings_aa(g_settings));
    }

    DrawCB make_cb(float strength, const float* rect = nullptr, const float* fillc = nullptr) const {
        DrawCB c = {};
        c.strength = strength;
        c.scale = S;
        c.copy_off[0] = copy_off[0];
        c.copy_off[1] = copy_off[1];
        if (rect) memcpy(c.rect, rect, sizeof c.rect);
        if (fillc) memcpy(c.fill, fillc, sizeof c.fill);
        return c;
    }

    // ------------------------------------------------------------ batching
    // What is added to the batch next has this state: a new part of it begins when that is another
    void prepare(bool mixed, const GpuDrawState& st, const Picture& picture = nullptr) {
        if (targets_stale() && !redirect) rescale();
        const int mode = next_over > 0 ? MIX_ADD : next_over < 0 ? BLEND_TIMES : st.mix;
        const HwRect sc = {st.clip_x1 * S - tox, st.clip_y1 * S - toy, (st.clip_x2 + 1) * S - tox, (st.clip_y2 + 1) * S - toy};
        const bool is_mixed_otherwise = mixed != batch_mixed || (mixed && (mode != batch_mode || next_over != batch_over));
        if (!is_mixed_otherwise && !memcmp(&sc, &batch_scissor, sizeof sc) && st.hd_deep == batch_deep && st.hd_thing == batch_thing &&
            picture == batch_picture && batch.size() <= 600000) return;
        if (!joins() || batch.size() > 600000) flush();
        else if (batch.size() > run_from) { runs.push_back({run_from, batch_mixed, batch_mode, batch_over, batch_scissor, batch_deep, batch_thing, batch_picture}); run_from = batch.size(); }
        batch_mixed = mixed;
        batch_mode = mode;
        batch_over = next_over;
        batch_scissor = sc;
        batch_deep = st.hd_deep;
        batch_thing = st.hd_thing;
        batch_picture = picture;
    }

    static u32 opaque(u8 r, u8 g, u8 b) { return r | (g << 8) | (b << 16) | 0xFF000000u; }

    // ------------------------------------------------------------ the HD look (hd_world.h)
    bool hd() const override { return true; }

    // a triangle of the ground, drawn as the shapes painted for its square: they lie in its plane, so their points are
    // its corners' mix, in perspective when the corners have it. No texture: sharp at any size
    void hd_square(const VertexF* v, const GpuDrawState& st) override {
        const int c[3] = {v[0].u, v[1].u, v[2].u};
        const float* burnt[3]; // by corner; null where nothing on the map is
        for (int k = 0; k < 3; k++) burnt[k] = hd_ground_burnt(st.hd_tile, c[k]);
        hd_piece(v, st, hd_ground_piece(st.hd_tile, c[0], c[1], c[2]), c, burnt, (size_t)st.hd_tile * 4 + (size_t)(6 - c[0] - c[1] - c[2]));
    }
    // c: which corners of its square the triangle has; left: what is left there of the colours, null: all; which: as HdCard::put()
    void hd_piece(const VertexF* v, const GpuDrawState& st, const HdPiece& piece, const int (&c)[3], const float* const (&left)[3], size_t which) {
        const float x0 = std::min(v[0].x, std::min(v[1].x, v[2].x)), x1 = std::max(v[0].x, std::max(v[1].x, v[2].x));
        const float y0 = std::min(v[0].y, std::min(v[1].y, v[2].y)), y1 = std::max(v[0].y, std::max(v[1].y, v[2].y));
        const bool is_ahead = std::min(v[0].w, std::min(v[1].w, v[2].w)) > 0; // else a corner is behind the camera, and its x and y are no place on the screen
        if (is_ahead && (x1 < (float)st.clip_x1 || y1 < (float)st.clip_y1 || x0 > (float)st.clip_x2 + 1 || y0 > (float)st.clip_y2 + 1)) return; // out of this view
        prepare(false, st);
        const float ax = (float)(c[0] & 1), az = (float)(c[0] >> 1), bx = (c[1] & 1) - ax, bz = (c[1] >> 1) - az;
        const float cx = (c[2] & 1) - ax, cz = (c[2] >> 1) - az, det = bx * cz - bz * cx;
        if (det == 0) return;
        const float over = 1 / det; // of a square's corners: 1 or -1
        bool changed = false;
        for (const float* l : left) changed = changed || (l && (l[0] != 1 || l[1] != 1 || l[2] != 1));
        hd_net_points(piece);
        if (!piece.fan) return;
        if (card_holds(piece, which)) {
            HdCard::Tri t = {};
            t.corners = (u32)(c[0] | c[1] << 2 | c[2] << 4 | (changed ? 64 : 0));
            for (int k = 0; k < 3; k++) {
                t.at[k] = {v[k].x, v[k].y, v[k].w};
                for (int i = 0; i < 3; i++) t.burnt[k][i] = left[k] ? left[k][i] : 1;
            }
            card.tris.push_back(t);
            HdCard::Draw& d = card_among(HdCard::GROUND);
            d.first = (u32)card.tris.size() - 1;
            d.what = piece.card;
            d.whole = st.hd_tile < HD_PICTURE;
            d.net = piece.nets.empty() && card.draws.size() > 1 && (&d)[-1].how == HdCard::GROUND ? (&d)[-1].net : st.hd_net; // nothing of it moves: as before it
            return;
        }
        if (!hd_jobs.empty() && hd_jobs_net != st.hd_net) hd_wait(); // one net of light for all that wait
        // a liquid's points as they are now are kept with the piece: the in-between pictures of a frame draw the same
        bool light = false;
        if (!piece.nets.empty()) {
            if (piece.lit_at != st.hd_net) { piece.lit_at = st.hd_net; piece.lighting = light = true; }
            else if (piece.lighting) hd_wait(); // another triangle of what waits is working them out
        }
        hd_jobs_net = st.hd_net;
        HdJob& j = hd_jobs.emplace_back();
        j.light = light;
        j.at = batch.size();
        j.piece = &piece;
        for (int k = 0; k < 3; k++) { j.x[k] = v[k].x; j.y[k] = v[k].y; j.w[k] = v[k].w; }
        j.ax = ax; j.az = az; j.bx = bx; j.bz = bz; j.cx = cx; j.cz = cz; j.over = over;
        j.scorched = changed;
        if (changed) for (int k = 0; k < 3; k++) for (int i = 0; i < 3; i++) j.burnt[k][i] = left[k] ? left[k][i] : 1;
        batch.resize(j.at + piece.fan);
    }

    // The ground in the card's memory (hd_card.h). A renderer that can makes the buffers and draws card.draws among the batch.
    HdCard card;
    u64 solid_bytes = 0; // what the models with a picture of their own take of its memory
    virtual bool card_make(bool ahead) { return false; } // one more page; ahead: not in a battle, so there is time
    virtual bool card_models() { return false; } // room for card.models
    virtual bool card_body(int pic) { return false; } // that body is there, put there now if need be
    virtual bool card_solid(const HdSolid& s) { return false; } // that solid is there as it is now, put there now if need be

    HdCard::Draw& card_among(HdCard::How how) { // one more thing to draw, after what is in the batch now
        HdCard::Draw d = {};
        d.how = how;
        d.before = batch.size();
        d.deep = batch_deep; d.thing = batch_thing;
        d.x0 = batch_scissor.x0; d.y0 = batch_scissor.y0; d.x1 = batch_scissor.x1; d.y1 = batch_scissor.y1;
        card.draws.push_back(d);
        return card.draws.back();
    }

    bool card_grow(bool ahead = false) {
        if (!card.may_grow()) return false;
        if (card.count() >= HdCard::FEWEST_PAGES && (card.count() + 1) * HdCard::PAGE_BYTES + solid_bytes > hd_memory()) return false;
        if (card_make(ahead)) {
            card.add_page();
            if (const size_t n = card.count(); !(n & (n - 1))) plog("hd: %.1f MB on the graphics card for the ground\n", (double)n * HdCard::PAGE_BYTES / 1048576);
            return true;
        }
        plog("hd: no more memory on the graphics card for the ground\n");
        card.full = true;
        return false;
    }
    void hd_ahead(size_t points, size_t corners) override { // a page takes 5 ms on some drivers: not in the middle of the battle
        const size_t need = std::max(points * 9 / 8 / HdCard::POINTS, corners * 9 / 8 / (HdCard::POINTS * 3)) + 1;
        if (HdCard::on()) while (card.count() < std::min<size_t>(need, 16) && card_grow(true)) {}
    }
    void card_page() { // somewhere to put a piece
        if (card.next_page() || (card_grow() && card.next_page())) return;
        if (card.empty()) return; // not even one
        const u32 page = card.oldest();
        if (card.page_in_batch(page)) flush();
        card.begin_again(page);
    }

    bool card_holds(const HdPiece& piece, size_t which) { // on the card, put there now if need be
        if (!HdCard::on() || (card.full && card.empty())) return false;
        if (card.tris.size() >= HdCard::TRIS) flush();
        if (!card.holds(piece)) {
            if (card.in_batch(piece, which)) flush();
            if (!card.fits(piece, which)) card_page();
            if (card.empty()) return false;
            card.put(piece, which);
        }
        card.drawn(which);
        return true;
    }

    // The shapes of a square's triangle are worked out later, several triangles at a time on as many threads (hd_wait): on a
    // picture with much ground that is most of the work, and each one only fills its own part of the batch. What it reads
    // is kept until then: the piece as painted (hd_ground.cpp waits before it paints one anew) and one net of light.
    struct HdJob {
        size_t at; // where in the batch its corners go: piece->fan of them
        const HdPiece* piece;
        float x[3], y[3], w[3], ax, az, bx, bz, cx, cz, over;
        bool scorched, light; // light: it works out the piece's points on a liquid (piece->lit), which later ones read
        float burnt[3][3];
    };
    std::vector<HdJob> hd_jobs;
    float hd_jobs_net = 0;

    void hd_job(const HdJob& j, const float* net) {
        const HdPiece& piece = *j.piece;
        const HdPoint* pts = piece.pts.data();
        if (!piece.nets.empty()) { // a liquid: its points as they are now
            if (j.light) {
                piece.lit.resize(piece.pts.size());
                hd_net_light(piece, hd_jobs_net, net, piece.lit.data());
            }
            pts = piece.lit.data();
        }
        static thread_local std::vector<HwVertex> p; // the shape's points, kept to not ask for memory at every job
        p.clear();
        HwVertex* t = batch.data() + j.at;
        for (const HdShape& sh : piece.shapes) {
            const int n = sh.n;
            if (p.size() < (size_t)n) p.resize((size_t)n);
            for (int k = 0; k < n; k++) {
                const HdPoint& q = pts[(size_t)sh.first + k];
                const float dx = q.x - j.ax, dz = q.z - j.az, b1 = (dx * j.cz - dz * j.cx) * j.over, b2 = (j.bx * dz - j.bz * dx) * j.over;
                const float w0 = (1 - b1 - b2) * j.w[0], w1 = b1 * j.w[1], w2 = b2 * j.w[2], w = w0 + w1 + w2;
                p[k].x = (w0 * j.x[0] + w1 * j.x[1] + w2 * j.x[2]) / w;
                p[k].y = (w0 * j.y[0] + w1 * j.y[1] + w2 * j.y[2]) / w;
                p[k].color = q.r | (q.g << 8) | (q.b << 16) | 0xFF000000u;
                if (j.scorched) {
                    const auto left = [&](int i, u8 to) { return (u32)std::clamp(to * ((1 - b1 - b2) * j.burnt[0][i] + b1 * j.burnt[1][i] + b2 * j.burnt[2][i]) + 0.5f, 0.f, 255.f); };
                    p[k].color = left(0, q.r) | (left(1, q.g) << 8) | (left(2, q.b) << 16) | 0xFF000000u;
                }
                p[k].w = w;
            }
            for (int k = 2; k < n; k++) { *t++ = p[0]; *t++ = p[k - 1]; *t++ = p[k]; } // a fan
        }
    }

    // TB_HD_THREADS=n (test aid): n threads beside the game's; 0: none
    struct HdTeam {
        std::mutex mx;
        std::condition_variable cv, cv_done;
        std::function<void(size_t)> each;
        std::atomic<size_t> next{0};
        size_t n = 0, threads = 0, round = 0;
        int working = 0;
        static const size_t STEP = 16;
        HdTeam() {
            const char* e = getenv("TB_HD_THREADS");
            threads = e ? (size_t)std::clamp(atoi(e), 0, 16) : (size_t)std::clamp((int)std::thread::hardware_concurrency() - 2, 0, 4);
            for (size_t k = 0; k < threads; k++) std::thread([this] { loop(); }).detach(); // they run until the program ends
        }
        void work() { for (size_t i; (i = next.fetch_add(STEP)) < n;) for (size_t k = i; k < std::min(n, i + STEP); k++) each(k); }
        void loop() {
            size_t seen = 0;
            std::unique_lock<std::mutex> lock(mx);
            for (;;) {
                cv.wait(lock, [&] { return round != seen; });
                seen = round;
                lock.unlock();
                work();
                lock.lock();
                if (--working == 0) cv_done.notify_one();
            }
        }
        void run(size_t count, std::function<void(size_t)> f) { // f(0 .. count - 1), each once, in any order
            if (!threads || count < 2 * STEP) { for (size_t k = 0; k < count; k++) f(k); return; }
            std::unique_lock<std::mutex> lock(mx);
            each = std::move(f);
            n = count;
            next = 0;
            working = (int)threads;
            round++;
            lock.unlock();
            cv.notify_all();
            work();
            lock.lock();
            cv_done.wait(lock, [&] { return working == 0; });
        }
    };

    void hd_wait() override {
        if (hd_jobs.empty()) return;
        static HdTeam* const team = new HdTeam; // never freed: its threads run until the program ends
        bool light = false;
        for (const HdJob& j : hd_jobs) light = light || j.light;
        const float* net = light ? hd_net_table(hd_jobs_net) : nullptr;
        team->run(hd_jobs.size(), [&](size_t k) { hd_job(hd_jobs[k], net); });
        for (const HdJob& j : hd_jobs) if (j.light) j.piece->lighting = false;
        hd_jobs.clear();
    }

    // n vertices of card.models, for the state prepare() was last given, all moved by dx, dy; card_room() before that: false,
    // they go into the batch
    bool card_room(size_t n) {
        if (!HdCard::on() || n > HdCard::MODELS || !card_models()) return false;
        if (card.models.size() + n > HdCard::MODELS) flush();
        return true;
    }
    HdVertex* card_take(size_t n, float dx, float dy) {
        const HdCard::Draw::Moved moved = {dx, dy, {}};
        const size_t first = card.models.size();
        card.models.resize(first + n);
        const HwRect& c = batch_scissor;
        HdCard::Draw* l = card.draws.empty() ? nullptr : &card.draws.back();
        if (l && l->how == HdCard::MODEL && l->before == batch.size() && l->x0 == c.x0 && l->y0 == c.y0 && l->x1 == c.x1 && l->y1 == c.y1 && l->mixed == batch_mixed && l->deep == batch_deep && l->thing == batch_thing &&
            (!l->mixed || (l->mode == batch_mode && l->over == batch_over)) && !memcmp(&l->moved, &moved, sizeof moved)) l->n += (u32)n; // more of what came just before
        else {
            HdCard::Draw& d = card_among(HdCard::MODEL);
            d.first = (u32)first; d.n = (u32)n;
            d.mixed = batch_mixed; d.mode = batch_mode; d.over = batch_over;
            d.moved = moved;
        }
        return card.models.data() + first;
    }

    // a face with a picture of the port's own (hd_model.cpp), in the game's light
    void hd_own_picture(const VertexF* v, const GpuDrawState& st) override {
        if (st.hd_under >= 0) {
            VertexF g[3] = {v[0], v[1], v[2]};
            GpuDrawState s = st;
            s.hd_tile = st.hd_under;
            for (VertexF& q : g) q.u = q.r;
            hd_square(g, s);
        }
        int uv[3][2] = {{v[0].u, v[0].v}, {v[1].u, v[1].v}, {v[2].u, v[2].v}};
        if (!((uv[1][0] - uv[0][0]) * (uv[2][1] - uv[0][1]) - (uv[1][1] - uv[0][1]) * (uv[2][0] - uv[0][0]))) { // a point or a line of the picture: made a little wider
            const int a = uv[1][0] == uv[0][0] && uv[1][1] == uv[0][1] ? 2 : 1, b = 3 - a;
            if (uv[a][0] == uv[0][0] && uv[a][1] == uv[0][1]) uv[a][0]++;
            uv[b][uv[a][0] == uv[0][0] ? 0 : 1]++;
        }
        if (!((uv[1][0] - uv[0][0]) * (uv[2][1] - uv[0][1]) - (uv[1][1] - uv[0][1]) * (uv[2][0] - uv[0][0]))) return;
        const HdPiece& piece = hd_picture_piece(st.hd_tile - HD_PICTURE, uv);
        float light[3][3];
        const float* left[3];
        for (int k = 0; k < 3; k++) { std::fill(light[k], light[k] + 3, v[k].g / 240.f); left[k] = light[k]; }
        hd_piece(v, st, piece, {0, 1, 2}, left, piece.which);
    }

    void hd_model(const HdVertex* v, int n, float dx, float dy, const GpuDrawState& st, bool semi, float over) override {
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (int k = 0; k < n; k++) { x0 = std::min(x0, v[k].x); x1 = std::max(x1, v[k].x); y0 = std::min(y0, v[k].y); y1 = std::max(y1, v[k].y); }
        if (x1 < x0 || x1 - x0 > 2048 || y1 - y0 > 2048) return;
        const bool stream = card_room((size_t)n);
        next_over = over;
        prepare(semi || over != 0, st);
        next_over = 0;
        if (stream) {
            memcpy(card_take((size_t)n, dx, dy), v, (size_t)n * sizeof *v);
            return;
        }
        const size_t from = batch.size();
        batch.resize(from + (size_t)n);
        for (int k = 0; k < n; k++) batch[from + (size_t)k] = {v[k].x + dx, v[k].y + dy, v[k].w, opaque(v[k].r, v[k].g, v[k].b), 0, 0, 0};
    }

    virtual void card_picture(const Picture& picture) {} // it is there, put there now if need be

    void hd_pictured(const HdVertex* v, const HdPictured& shown, float dx, float dy, const GpuDrawState& st, bool semi) override {
        const size_t n = shown.corners.size();
        if (!n) return;
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        bool is_ahead = true; // else a corner is behind the camera, and its x and y are no place on the screen
        for (size_t k = 0; k < n; k++) {
            x0 = std::min(x0, v[k].x + dx); x1 = std::max(x1, v[k].x + dx); y0 = std::min(y0, v[k].y + dy); y1 = std::max(y1, v[k].y + dy);
            is_ahead = is_ahead && v[k].w > 0;
        }
        if (!is_ahead) { x0 = st.clip_x1; y0 = st.clip_y1; x1 = st.clip_x2; y1 = st.clip_y2; }
        if (x1 < (float)st.clip_x1 || y1 < (float)st.clip_y1 || x0 > (float)st.clip_x2 + 1 || y0 > (float)st.clip_y2 + 1) return; // out of this view
        card_picture(shown.picture);
        prepare(semi, st, shown.picture);
        for (size_t k = 0; k < n; k++)
            batch.push_back({v[k].x + dx, v[k].y + dy, v[k].w, opaque(v[k].r, v[k].g, v[k].b), shown.corners[k].across, shown.corners[k].down, 0});
    }

    struct SolidDrawn { u32 batch, made; };
    std::unordered_map<u32, SolidDrawn> solids_drawn; // by HdSolid::id: the last batch that draws it, and as what
    u32 seen_batch = 0;                       // in card.bodies, from seen_at on: how the thing now drawn is seen
    size_t seen_at = 0;

    // A run of a thing whose corners lie on the card (hd_kept.h), for the state prepare() is given here. false: not this one
    bool hd_card_run(const HdShown& o, const HdShown::Run& r, float dx, float dy, const GpuDrawState& st) {
        if (!HdCard::on() || (!r.fixed && r.n > HdCard::ORDER)) return false;
        SolidDrawn& last = solids_drawn[r.solid->id];
        if (last.batch == card.now() && (last.made != r.solid->made || !r.solid->changed.empty())) flush(); // what is waiting is to be drawn as it was
        if (!card_solid(*r.solid)) return false;
        if (!r.fixed && card.order.size() + r.n > HdCard::ORDER) flush();
        prepare(false, st);
        if (seen_batch != card.now()) {
            seen_batch = card.now();
            seen_at = card.bodies.size();
            for (const HdBodySeen& q : o.seen) {
                card.bodies.push_back(q);
                card.bodies.back().screen[0] += dx; card.bodies.back().screen[1] += dy;
            }
        }
        last = {card.now(), r.solid->made};
        HdCard::Draw& d = card_among(HdCard::SOLID);
        d.pic = r.solid->id;
        d.body = (u32)seen_at + r.seen;
        d.first = r.fixed ? r.first : (u32)card.order.size();
        d.n = r.n;
        d.fixed = r.fixed;
        d.picture = r.fixed && (r.solid->points[r.solid->order[r.first]].slot & 7) == SOLID_PICTURE;
        if (!r.fixed) card.order.insert(card.order.end(), o.order.begin() + r.first, o.order.begin() + r.first + r.n);
        return true;
    }

    // A solid with a picture of its own: the card alone draws it, however near or large it is
    void hd_textured_run(const HdShown& o, const HdShown::Run& r, float dx, float dy, const GpuDrawState& st) {
        float seen[4];
        const bool is_beside = hd_solid_box(*r.solid, o.seen[r.seen], seen) && (std::floor(seen[0] + dx) > (float)st.clip_x2 || std::floor(seen[1] + dy) > (float)st.clip_y2 ||
                                                                                 std::ceil(seen[2] + dx) < (float)st.clip_x1 || std::ceil(seen[3] + dy) < (float)st.clip_y1);
        if (is_beside || !hd_card_run(o, r, dx, dy, st)) return;
        const HdCard::Draw::Own faces = r.solid->painted ? HdCard::Draw::OWN_PAINT : r.solid->one_sided ? HdCard::Draw::OWN_NEAR_FACES : HdCard::Draw::OWN_FACES;
        card.draws.back().own = r.first < r.solid->outline ? HdCard::Draw::OWN_OUTLINE : faces;
    }

    void hd_shown_run(const HdShown& o, const HdShown::Run& r, float dx, float dy, const GpuDrawState& st) {
        static std::vector<HdVertex> v;
        if (!r.solid) { hd_model(o.v.data() + r.first, (int)r.n, dx, dy, st, false, 0); return; }
        if (r.solid->picture) { hd_textured_run(o, r, dx, dy, st); return; }
        float f[4];
        if (hd_solid_box(*r.solid, o.seen[r.seen], f) && f[2] - f[0] <= 2048 && f[3] - f[1] <= 2048) { // as hd_model() does
            if (hd_card_run(o, r, dx, dy, st)) return;
        }
        v.clear();
        hd_solid_run(o, r, v);
        hd_model(v.data(), (int)v.size(), dx, dy, st, false, 0);
    }
    GpuDrawState hd_as_one(const GpuDrawState& st) { // what is drawn with it is one thing of its own, when nothing says whose it is
        GpuDrawState s = st;
        if (s.hd_deep && !s.hd_thing) s.hd_thing = -++things;
        return s;
    }
    void hd_shown(const HdShown& o, float dx, float dy, const GpuDrawState& state) override {
        const GpuDrawState st = hd_as_one(state);
        seen_batch = 0;
        for (const HdShown::Run& r : o.runs) hd_shown_run(o, r, dx, dy, st);
    }

    bool hd_buddy(const HdBuddy& b, float dx, float dy, const GpuDrawState& state) override {
        const GpuDrawState st = hd_as_one(state);
        static HdShown o;
        HdBody body;
        const int pic = hd_buddy_pic(b);
        const bool card_has = hd_buddy_draw(b, o, HdCard::on() && pic >= 0 && card_body(pic) ? &body : nullptr);
        seen_batch = 0;
        for (size_t k = 0; k <= o.runs.size(); k++) {
            if (card_has && k == body.at) {
                prepare(false, st);
                body.seen.screen[0] += dx; body.seen.screen[1] += dy;
                HdCard::Draw& d = card_among(HdCard::BODY);
                d.pic = (u32)pic;
                d.body = (u32)card.bodies.size();
                card.bodies.push_back(body.seen);
            }
            if (k < o.runs.size()) hd_shown_run(o, o.runs[k], dx, dy, st);
        }
        return card_has || !o.empty();
    }

    // the backdrop (hd_back.cpp), all of it on the card or, worked out here, through hd_back()
    void hd_back_shown(const HdShown& o, float dx, float dy, const GpuDrawState& st) override {
        static std::vector<HdVertex> v;
        static std::vector<HdBackVertex> q;
        seen_batch = 0;
        for (const HdShown::Run& r : o.runs) {
            if (hd_card_run(o, r, dx, dy, st)) continue;
            v.clear(); q.clear();
            hd_solid_run(o, r, v);
            for (size_t k = 0; k < v.size(); k++) {
                const HdBodyPoint& p = r.solid->points[r.solid->order[r.first + k]];
                const bool pic = (p.slot & 7) == SOLID_PICTURE;
                q.push_back({v[k].x, v[k].y, v[k].w, (float)p.out[0] / 32767, (float)p.out[1] / 32767, {v[k].r, v[k].g, v[k].b}, (s8)(pic ? p.rgb[0] : -1)});
                if (pic) std::fill(q.back().rgb, q.back().rgb + 3, (u8)255);
            }
            hd_back(q.data(), (int)q.size(), dx, dy, st);
        }
    }

    // the backdrop: plain colours, or the picture hd_back_picture() was given, of 10 x 2 cells
    bool batch_back = false;
    void hd_back(const HdBackVertex* v, int n, float dx, float dy, const GpuDrawState& st) override {
        prepare(false, st);
        if (v->cell >= 0) flush();
        for (int k = 0; k < n; k++) batch.push_back({v[k].x + dx, v[k].y + dy, v[k].w, opaque(v[k].rgb[0], v[k].rgb[1], v[k].rgb[2]), v[k].u, v[k].v, (u32)(v[k].cell + 1)});
        if (v->cell < 0) return;
        batch_back = true;
        flush();
        batch_back = false;
    }

    void hd_veil(bool begin, const GpuDrawState& st) override {
        const int x0 = std::max<int>(st.clip_x1, tox / S), y0 = std::max<int>(st.clip_y1, toy / S), w = std::min<int>(st.clip_x2, 1023) + 1 - x0, h = std::min<int>(st.clip_y2, 511) + 1 - y0;
        if (w <= 0 || h <= 0) return;
        flush();
        if (!begin) { veil_mix(x0, y0, w, h); return; }
        veil_save(x0, y0, w, h);
    }

    // ------------------------------------------------------------ plain parts of a picture
    void make_black(int x, int y, int w, int h) override {
        flush();
        const float black[4] = {0, 0, 0, 0};
        if (w > 0 && h > 0) fill_rect(x, y, w, h, black);
    }

    void darken(int x, int y, int w, int h, u8 by, const GpuDrawState& state) override {
        GpuDrawState taken_away = state;
        taken_away.mix = MIX_TAKE_AWAY;
        prepare(true, taken_away);
        const auto corner = [&](int across, int down) { return HwVertex{(float)across, (float)down, 1, opaque(by, by, by), 0, 0, 0}; };
        const HwVertex corners[6] = {corner(x, y), corner(x + w, y), corner(x, y + h), corner(x + w, y), corner(x + w, y + h), corner(x, y + h)};
        for (const HwVertex& one : corners) batch.push_back(one);
    }

    // ------------------------------------------------------------ the picture on screen
    void rescale() {
        flush();
        move_targets(render_scale(), aa_samples(settings_aa(g_settings)));
    }

    bool interp_supported() const override { return true; }

    // once per shown vblank, before present() or interp_present(): in-between frames (frame_rate above the game's own) take
    // present()'s place
    void next_frame() override {
        flush();
        if (targets_stale()) rescale();
    }
};
