// hd_order.cpp - see hd_order.h
#include "hd_order.h"
#include <algorithm>
#include <cmath>

namespace hd_order {
namespace {

constexpr float NEAREST = 16;                  // the game's units before the camera where the picture begins

// One thing to draw. by: what it covers the round parts with where it is seen, before them (> 0) or behind (< 0), by their numbers
const int ROUNDS = 5, MOST = 10;
const float FAR_ENOUGH = 8;                    // units: that far before another it is wholly before it
const int MOST_CUTS = 3; // a thing is cut into pieces no more than so often
struct Spot { float x, y, by[ROUNDS]; };
struct Item {
    size_t of;                                 // the things' number
    int round = -1;                            // or which of the round parts it is
    std::vector<Spot> all;                     // of a model: all over what is seen of it
    float whole = 0;                           // how much that is
    Cut cut;
    int cuts = 0;
};

// The order that hides the least of what is before and shows the least of what is behind, as near to the game's as it can be;
// what: the items in it, wrong: how much each of them is still on the wrong side
float best_order(const std::vector<Item>& items, const float (&rounds)[ROUNDS][ROUNDS], std::vector<int>& what,
                 std::vector<float>& wrong) {
    const int n = (int)items.size();
    float w[MOST][MOST] = {}, plain[MOST][MOST] = {}; // [a][b]: the price of a drawn before b
    for (int a = 0; a < n; a++) for (int b = 0; b < n; b++) {
        const int ra = items[(size_t)a].round, rb = items[(size_t)b].round;
        if (a == b) continue;
        if (ra >= 0 && rb >= 0) plain[a][b] = rounds[ra][rb];
        else if (rb >= 0) for (const Spot& s : items[(size_t)a].all) plain[a][b] += std::max(s.by[rb], 0.f);
        else if (ra >= 0) for (const Spot& s : items[(size_t)b].all) plain[a][b] += std::max(-s.by[ra], 0.f);
        w[a][b] = plain[a][b] + (a > b ? 20 : 0); // they come in the game's order
    }
    std::vector<float> least((size_t)1 << n, 1e30f);
    std::vector<s8> last((size_t)1 << n, -1);
    least[0] = 0;
    for (u32 have = 0; have < 1u << n; have++) for (int b = 0; b < n; b++) if (!(have >> b & 1)) {
        float c = least[have];
        for (int a = 0; a < n; a++) if (have >> a & 1) c += w[a][b];
        if (float& o = least[have | 1u << b]; c < o) { o = c; last[have | 1u << b] = (s8)b; }
    }
    what.assign((size_t)n, 0);
    wrong.assign((size_t)n, 0);
    float all = 0;
    for (u32 have = (1u << n) - 1, k = (u32)n; k-- > 0;) {
        const int b = last[have];
        what[k] = b;
        have &= ~(1u << b);
        for (int a = 0; a < n; a++) if (have >> a & 1) {
            wrong[(size_t)a] += plain[a][b];
            wrong[(size_t)b] += plain[a][b];
            all += plain[a][b];
        }
    }
    return all;
}
// A thing that is partly on the wrong side wherever it comes is cut in two there, along a straight line on the screen: neither
// piece's outline lies over the other then. false: no line is of use
bool halve(const Item& it, const std::vector<Item>& items, const std::vector<int>& what, Item (&o)[2]) {
    bool after[ROUNDS] = {}, has[ROUNDS] = {};
    bool past = false;
    for (int i : what) {
        if (&items[(size_t)i] == &it) past = true;
        else if (const int r = items[(size_t)i].round; r >= 0) { has[r] = true; after[r] = !past; }
    }
    struct Bad { float x, y, by; };
    std::vector<Bad> bad; // where it is on the wrong side, and where on the right one (< 0); it does not matter elsewhere
    float most = 0, least = 1e30f, line[3] = {};
    for (const Spot& s : it.all) {
        float by = 0;
        for (int r = 0; r < ROUNDS; r++) if (has[r]) by += after[r] ? -s.by[r] : s.by[r];
        if (by != 0) bad.push_back({s.x, s.y, by});
        most += std::max(by, 0.f);
    }
    std::vector<std::pair<float, float>> along(bad.size());
    for (int k = 0; k < 24; k++) {
        const float a = std::cos((float)k * .26179939f), b = std::sin((float)k * .26179939f);
        for (size_t i = 0; i < along.size(); i++) along[i] = {bad[i].x * a + bad[i].y * b, bad[i].by};
        std::sort(along.begin(), along.end());
        float c = most; // of what stays; from the far end on they go
        for (size_t i = along.size(); i-- > 0;) {
            c -= along[i].second;
            if (c >= least - 1e-4f * it.whole) continue;
            least = c;
            line[0] = a; line[1] = b; line[2] = i ? -(along[i].first + along[i - 1].first) / 2 : 1 - along[i].first;
        }
    }
    if (least > .7f * most) return false;
    for (int h = 0; h < 2; h++) {
        o[h] = {it.of, -1, {}, it.whole, it.cut, it.cuts + 1};
        const float way = h ? -1.f : 1.f;
        o[h].cut.push_back({way * line[0], way * line[1], way * line[2]});
    }
    for (const Spot& s : it.all) o[s.x * line[0] + s.y * line[1] + line[2] < 0].all.push_back(s);
    return true;
}
// The spots of a model that are seen, and how far each is before the round parts or behind them
Item model_seen(size_t of, const Thing& thing, const std::vector<HdRound>& parts) {
    Item o = {of, -1, {}, 0, {}, 0};
    if (hd_arm_textured(thing.model)) o.cuts = MOST_CUTS;
    double eye[3];
    if (parts.empty() || thing.at[2] < NEAREST || !hd_eye_by(thing.m, thing.at, eye)) return o;
    for (const HdArmDot& d : hd_arm_dots(thing.model)) {
        const bool is_far = d.at[1] * eye[1] + d.at[2] * eye[2] < 0;
        if (thing.turn != HdPacket::WHOLE && is_far != (thing.turn == HdPacket::FAR_SIDE)) continue; // the other half's
        const float to[3] = {(float)eye[0] - d.at[0], (float)eye[1] - d.at[1], (float)eye[2] - d.at[2]};
        const float away = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
        const float seen = d.area * (to[0] * d.n[0] + to[1] * d.n[1] + to[2] * d.n[2]) / away;
        if (seen <= 0) continue;
        float at[3];
        for (int i = 0; i < 3; i++) at[i] = (float)(thing.m[i][0] * d.at[0] + thing.m[i][1] * d.at[1] + thing.m[i][2] * d.at[2] + thing.at[i]);
        if (at[2] < NEAREST) continue;
        o.whole += seen;
        Spot p{thing.ox + at[0] * thing.h * thing.wide / at[2], thing.oy + at[1] * thing.h / at[2], {}};
        float by;
        for (size_t i = 0; i < parts.size(); i++) if (parts[i].before(at, by)) p.by[i] = seen * std::clamp(by / FAR_ENOUGH, -1.f, 1.f);
        o.all.push_back(p);
    }
    return o;
}

// The price of drawing each of the round parts before each other
void compare_rounds(const std::vector<HdRound>& parts, float (&price)[ROUNDS][ROUNDS]) {
    for (size_t a = 0; a < parts.size(); a++) {
        if (parts[a].body) continue;
        for (size_t b = 0; b < parts.size(); b++) {
            if (!parts[b].body && b <= a) continue;
            parts[a].each([&](const float (&at)[3], float much) {
                float by;
                if (parts[b].before(at, by)) (by > 0 ? price[a][b] : price[b][a]) += much * std::min(std::fabs(by) / FAR_ENOUGH, 1.f);
            });
        }
    }
}

// The model that is the most on the wrong side and can still be cut; -1: none is worth it
int worst_of(const std::vector<Item>& items, const std::vector<float>& wrong) {
    constexpr float LITTLE = .01f;             // of all that is seen of it
    int worst = -1;
    for (size_t i = 0; i < items.size(); i++) {
        const Item& it = items[i];
        const bool may_be_cut = it.round < 0 && it.cuts < MOST_CUTS && wrong[i] > LITTLE * it.whole;
        if (may_be_cut && (worst < 0 || wrong[i] > wrong[(size_t)worst])) worst = (int)i;
    }
    return worst;
}

} // namespace

std::vector<Piece> of(const std::vector<Thing>& things) {
    std::vector<HdRound> parts;
    std::vector<Item> items;
    for (size_t i = 0; i < things.size() && items.size() < (size_t)MOST; i++) if (things[i].round) {
        HdRound r;
        if (parts.size() == (size_t)ROUNDS || !hd_buddy_round(*things[i].round, r)) continue;
        items.push_back({i, (int)parts.size(), {}, 0, {}, 0});
        parts.push_back(r);
    }
    for (size_t i = 0; i < things.size() && items.size() < (size_t)MOST; i++)
        if (!things[i].round && things[i].model >= 0) items.push_back(model_seen(i, things[i], parts));
    std::stable_sort(items.begin(), items.end(), [](const Item& one, const Item& other) { return one.of < other.of; });

    float rounds[ROUNDS][ROUNDS] = {};
    compare_rounds(parts, rounds);
    std::vector<int> what, next;
    std::vector<float> wrong, then;
    float all = best_order(items, rounds, what, wrong);
    while (items.size() < (size_t)MOST) {
        const int worst = worst_of(items, wrong);
        if (worst < 0) break;
        Item half[2];
        if (halve(items[(size_t)worst], items, what, half)) {
            constexpr float WORTH_IT = .3f;    // of what was wrong with it
            std::vector<Item> more = items;
            more[(size_t)worst] = half[0];
            more.insert(more.begin() + worst + 1, half[1]);
            const float now = best_order(more, rounds, next, then);
            if (now < all - WORTH_IT * wrong[(size_t)worst]) { items.swap(more); what.swap(next); wrong.swap(then); all = now; continue; }
        }
        items[(size_t)worst].cuts = MOST_CUTS;
    }
    std::vector<Piece> pieces;
    for (const int i : what) pieces.push_back({items[(size_t)i].of, items[(size_t)i].cut});
    return pieces;
}

namespace {

float beyond(const std::array<float, 3>& line, const HdVertex& v) { return v.x * line[0] + v.y * line[1] + line[2]; }

// The corner between a, within the line, and b, beyond it. On the screen its w is on a line with the corners' x * w and y * w
HdVertex on_line(const HdVertex& a, const HdVertex& b, float of_a, float of_b) {
    const float t = of_a / (of_a - of_b), u = t * a.w / ((1 - t) * b.w + t * a.w); // on the screen; in space
    HdVertex o = a;
    o.x = a.x + (b.x - a.x) * t;
    o.y = a.y + (b.y - a.y) * t;
    o.w = a.w + (b.w - a.w) * u;
    for (u8 HdVertex::* c : {&HdVertex::r, &HdVertex::g, &HdVertex::b}) o.*c = (u8)((float)(a.*c) + ((float)(b.*c) - (float)(a.*c)) * u + .5f);
    return o;
}

std::vector<HdVertex> within(const std::array<float, 3>& line, const std::vector<HdVertex>& all) {
    std::vector<HdVertex> left;
    for (size_t i = 0; i + 2 < all.size(); i += 3) {
        HdVertex p[4];
        int n = 0;
        for (int k = 0; k < 3; k++) {
            const HdVertex &a = all[i + (size_t)k], &b = all[i + (size_t)(k + 1) % 3];
            const float of_a = beyond(line, a), of_b = beyond(line, b);
            if (of_a >= 0) p[n++] = a;
            if ((of_a >= 0) == (of_b >= 0)) continue;
            p[n++] = of_a < 0 ? on_line(b, a, of_b, of_a) : on_line(a, b, of_a, of_b); // the same corner from both sides of the line
        }
        for (int k = 2; k < n; k++) left.insert(left.end(), {p[0], p[k - 1], p[k]});
    }
    return left;
}

} // namespace

void cut(HdShown& shown, const Cut& lines) {
    std::vector<HdVertex> all;
    hd_solid_all(shown, all);
    for (const auto& line : lines) all = within(line, all);
    shown.runs.clear();
    shown.order.clear();
    shown.v.clear();
    if (!all.empty()) {
        shown.begin(nullptr, 0);
        shown.v.swap(all);
        shown.end();
    }
    shown.rides = shown.empty() || shown.seen.empty() ? -1 : 0;
}

} // namespace hd_order
