// hd_card.h - what of the HD look the graphics card works out from its own memory, drawn among the ordinary batch.
// The ground: each painted piece of a square goes there once, when it is first seen; per picture and triangle only the three
// corners the game has worked out follow, and vs_ground (gpu.hlsl) does there what HwRenderer::hd_job() does on the processor.
// Buddies' bodies are there as well (vs_body), and things of flat faces that keep their shape (vs_solid, hd_kept.h); other models follow anew for every picture (vs_model).
// This is what is kept where; gpu_hw.h fills it, the renderers draw it.
// TB_HD_CARD=0 (test aid): worked out on the processor, as where the card has no room for it.
#pragma once
#include "game/hd/buddies/hd_buddy.h"
#include "game/hd/ground/hd_world.h"
#include <algorithm>
#include <cstdlib>
#include <vector>

const int HD_NETS = (HD_NET + 1) * (HD_NET + 1);

struct HdCard {
    // one triangle of the ground in one picture: vs_ground's GroundIn, beside its points
    struct Corner { float x, y, w; };
    struct Tri { Corner at[3]; float burnt[3][3]; u32 corners, attr; };
    static_assert(sizeof(Tri) == 80 && sizeof(HdPoint) == 12, "the vertex layouts of the renderers");
    // what the triangles of one picture of the liquids share: gpu.hlsl's Ground
    struct Shared { float net[(HD_NETS + 3) / 4 * 4], at[4], tone[4]; };
    static_assert(sizeof(Shared) == 75 * 16, "gpu.hlsl's Ground");
    enum How : u8 { GROUND, MODEL, BODY, SOLID };
    struct Draw { // drawn before that vertex of the batch
        How how; size_t before; int x0, y0, x1, y1; // the scissor
        u32 first, n;                    // GROUND: its triangle, MODEL: its vertices, SOLID: its corners
        HdPlace what; float net;         // GROUND
        int kind, mode; float over;      // MODEL: as HwBatch's Run
        struct Moved { float x, y; u32 attr, none; } moved; // MODEL: gpu.hlsl's Model
        u32 pic, body;                   // BODY: hd_buddy_pic(), SOLID: HdSolid::id; and its place among bodies
        HdDeep deep; int thing;          // GpuDrawState's
        bool whole;                      // GROUND: its shapes cover all of the triangle
        bool fixed, picture;             // SOLID: its corners are the solid's own `order`, not among these here; it has the backdrop's picture
        enum Own : u8 { NOT_OWN, OWN_OUTLINE, OWN_FACES, OWN_NEAR_FACES, OWN_PAINT } own; // SOLID: of a solid with a picture of its own, which writes how far it is as it is drawn; NEAR: HdSolid::one_sided; PAINT: HdSolid::painted, which does not write it
    };

    // Pages of so many points (12 bytes each) and thrice as many corners of triangles (2 bytes): 4.5 MB. More ground seen is one
    // more page, which takes a moment where one large buffer made anew took a tenth of a second on some drivers.
    static const u32 POINTS = 1u << 18, PAGES = 128, FEWEST_PAGES = 8; // FEWEST: however little memory there is
    static const u64 PAGE_BYTES = (u64)POINTS * (sizeof(HdPoint) + 3 * sizeof(u16));
    static const size_t TRIS = 16384;  // in one batch

    std::vector<Draw> draws;
    std::vector<Tri> tris;             // one for each draw of the ground
    // Models, effects and what else is plain triangles worked out on the processor: 16 bytes for a corner, as hd_model() is
    // given them, instead of the 40 of HwVertex. vs_model adds what they share.
    static const size_t MODELS = 1u << 17; // vertices in one batch
    std::vector<HdVertex> models;
    std::vector<HdBodySeen> bodies;    // how buddies' bodies (hd_buddy.h) and solids are seen, which lie on the card since each was first seen
    static const size_t ORDER = 1u << 18; // corners in one batch
    std::vector<u16> order;            // which corners of the solids, one triangle after the other
    std::vector<HdPoint> new_points;   // painted since the last batch, and their corners: what goes where there
    std::vector<u16> new_corners;
    struct Part { u32 page, to, n; };  // so many of them, one after the other, go there
    std::vector<Part> to_points, to_corners;
    bool full = false;                 // no memory on the card for more; without any page the processor does it

    static bool on() { static const bool v = [] { const char* e = getenv("TB_HD_CARD"); return !e || *e != '0'; }(); return v; }

    bool holds(const HdPiece& p) const { return p.card.made && pages[p.card.page].age == p.card.made; }
    // A piece painted anew takes its old place again if that is large enough, else one behind all the others. Its old place
    // may be read by what this batch draws: that is to be drawn first.
    bool in_batch(const HdPiece& p, size_t which) const { return refits(p, which) && places[which].batch == batch; }
    bool fits(const HdPiece& p, size_t which) const {
        return refits(p, which) || (!pages.empty() && pages[open].points + spare(p.pts.size()) <= POINTS && pages[open].corners + spare(p.fan) <= POINTS * 3);
    }
    bool may_grow() const { return !full && pages.size() < PAGES; }
    bool empty() const { return pages.empty(); }
    size_t count() const { return pages.size(); }
    void add_page() { pages.push_back({++ages}); }
    bool next_page() { // one made and not begun yet
        if (open + 1 >= pages.size() || pages[open + 1].points) return pages.size() == 1 && !pages[0].points;
        open++;
        return true;
    }
    // No more pages: the one not drawn for longest is begun again. In this batch: that is to be drawn first.
    u32 oldest() const { return (u32)(std::min_element(pages.begin(), pages.end(), [](const Page& a, const Page& b) { return a.batch < b.batch; }) - pages.begin()); }
    bool page_in_batch(u32 page) const { return pages[page].batch == batch; }
    void begin_again(u32 page) { open = page; pages[page] = {++ages}; }

    void put(const HdPiece& p, size_t which) { // which: of all the pieces of the map
        if (which >= places.size()) places.resize(which + 1);
        Place& l = places[which];
        size_t np = p.pts.size(), nc = even(p.fan); // how many are sent: the room left behind a new one too, so that they follow one another
        if (!refits(p, which)) {
            Page& g = pages[open];
            l = {g.age, open, g.points, spare(np), g.corners, spare(nc), 0};
            g.points += l.points_room;
            g.corners += l.corners_room;
            np = l.points_room;
            nc = l.corners_room;
        }
        p.card = {l.age, l.page, l.points, l.corners, p.fan};
        part(to_points, l.page, l.points, (u32)np);
        part(to_corners, l.page, l.corners, (u32)nc);
        const size_t from = new_points.size(), from_c = new_corners.size();
        new_points.insert(new_points.end(), p.pts.begin(), p.pts.end());
        new_points.resize(from + np);
        for (const HdShape& s : p.shapes)
            for (int k = 2; k < s.n; k++) for (int c : {0, k - 1, k}) new_corners.push_back((u16)(s.first + c)); // a fan
        new_corners.resize(from_c + nc);
    }
    void drawn(size_t which) { places[which].batch = pages[places[which].page].batch = batch; }
    void uploaded() { new_points.clear(); new_corners.clear(); to_points.clear(); to_corners.clear(); }
    void sent() { draws.clear(); tris.clear(); models.clear(); bodies.clear(); order.clear(); batch++; }
    u32 now() const { return batch; }

    static Shared shared(float at) {
        Shared s = {};
        const float* t = hd_net_table(at);
        std::copy(t, t + HD_NETS, s.net);
        s.at[0] = at;
        hd_env_tone_by(1, s.tone[0], s.tone[1]);
        hd_env_tone_by(0.5f, s.tone[2], s.tone[3]);
        return s;
    }

private:
    // age: what the page holds, begun again it is another; a piece's place is there only as long as it has the page's.
    // batch: the last one that drew it
    struct Page { u32 age = 0, points = 0, corners = 0, batch = 0; };
    struct Place { u32 age = 0, page = 0, points = 0, points_room = 0, corners = 0, corners_room = 0, batch = 0; };
    std::vector<Page> pages;
    std::vector<Place> places; // each piece's, as last put
    u32 open = 0;              // the page that is being filled
    u32 ages = 0, batch = 1;
    static u32 even(size_t n) { return (u32)(n + 1) & ~1u; } // corners: whole pairs, 4 bytes, are copied fastest
    static u32 spare(size_t n) { return even(n + n / 8); }
    bool refits(const HdPiece& p, size_t which) const {
        if (which >= places.size()) return false;
        const Place& l = places[which];
        return l.age && l.age == pages[l.page].age && p.pts.size() <= l.points_room && even(p.fan) <= l.corners_room;
    }
    static void part(std::vector<Part>& to, u32 page, u32 at, u32 n) {
        if (!to.empty() && to.back().page == page && to.back().to + to.back().n == at) to.back().n += n;
        else to.push_back({page, at, n});
    }
};
