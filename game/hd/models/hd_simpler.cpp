// hd_simpler.cpp - makes simpler versions of a model (hd_simpler.h).
//
// A point is taken out by drawing all triangles it has to a neighbour of it instead, and the cheapest one goes first. What that
// costs is known from planes (Garland and Heckbert, "Simplifying Surfaces with Color and Texture using Quadric Error Metrics", 1998):
// each triangle lies in one, and a point pays for how far it gets from those of the triangles it stands for. The planes lie in
// five dimensions, three of the place and two of the picture on it, so a picture that would slide over the surface costs as much
// as a surface that moves.
//
// A place may have several points, where the picture or the light has a seam. All of them go together, each to the one of the
// neighbour's points it shares a triangle with: a place on a seam can only go along the seam.
#include "hd_simpler.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <queue>

namespace {

const int DIMENSIONS = 5;              // x, y, z, and where in the picture, that in the model's units too
const size_t FEWEST_TRIANGLES = 48;    // no simpler than that
const size_t MOST_VERSIONS = 12;
const double BORDER_WEIGHT = 4;        // an open edge, or one along a seam, holds so much more than a face as long as wide
const double FARTHEST = 1.5;           // the planes give a mean; measured, the farthest point is about so many times as far off
const double LEAST_LIKENESS = 0.2;     // a triangle may turn by so much when it is drawn anew: the cosine of about 78 degrees

using Spot = std::array<double, DIMENSIONS>;
struct Vec { double x, y, z; };
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double length(Vec a) { return std::sqrt(dot(a, a)); }
Vec place_of(const Spot& s) { return {s[0], s[1], s[2]}; }

// The squared distance from some planes, each times its weight: s * square * s + 2 * line * s + rest
struct Planes {
    double square[DIMENSIONS][DIMENSIONS] = {}, line[DIMENSIONS] = {}, rest = 0, weight = 0;

    void add(const Planes& o) {
        for (int i = 0; i < DIMENSIONS; i++) {
            for (int k = 0; k < DIMENSIONS; k++) square[i][k] += o.square[i][k];
            line[i] += o.line[i];
        }
        rest += o.rest;
        weight += o.weight;
    }
    double at(const Spot& s) const {
        double sum = rest;
        for (int i = 0; i < DIMENSIONS; i++) {
            double row = 2 * line[i];
            for (int k = 0; k < DIMENSIONS; k++) row += square[i][k] * s[k];
            sum += row * s[i];
        }
        return std::max(sum, 0.0);
    }
};

double dot(const Spot& a, const Spot& b) {
    double sum = 0;
    for (int i = 0; i < DIMENSIONS; i++) sum += a[i] * b[i];
    return sum;
}
Spot minus(const Spot& a, const Spot& b, double times = 1) {
    Spot o;
    for (int i = 0; i < DIMENSIONS; i++) o[i] = a[i] - b[i] * times;
    return o;
}
bool make_unit(Spot& a) {
    const double size = std::sqrt(dot(a, a));
    if (size < 1e-12) return false;
    for (double& v : a) v /= size;
    return true;
}

// The plane a triangle lies in: what is left of a way from `a` once its parts along the plane are taken off
Planes plane_of(const Spot& a, const Spot& b, const Spot& c, double weight) {
    Planes o;
    Spot along = minus(b, a);
    if (!make_unit(along)) return o;
    Spot across = minus(c, a);
    across = minus(across, along, dot(across, along));
    if (!make_unit(across)) return o;
    const double a_along = dot(a, along), a_across = dot(a, across);
    for (int i = 0; i < DIMENSIONS; i++) {
        for (int k = 0; k < DIMENSIONS; k++) o.square[i][k] = weight * ((i == k) - along[i] * along[k] - across[i] * across[k]);
        o.line[i] = weight * (a_along * along[i] + a_across * across[i] - a[i]);
    }
    o.rest = weight * (dot(a, a) - a_along * a_along - a_across * a_across);
    o.weight = weight;
    return o;
}

// The plane through an edge that stands upright on its triangle: it holds the edge where it is
Planes wall_at(Vec from, Vec to, Vec facing) {
    Planes o;
    const Vec edge = to - from;
    Vec n = cross(edge, facing);
    const double size = length(n);
    if (size < 1e-12) return o;
    n = {n.x / size, n.y / size, n.z / size};
    const double weight = dot(edge, edge) * BORDER_WEIGHT, off = -dot(n, from), way[3] = {n.x, n.y, n.z};
    for (int i = 0; i < 3; i++) {
        for (int k = 0; k < 3; k++) o.square[i][k] = weight * way[i] * way[k];
        o.line[i] = weight * off * way[i];
    }
    o.rest = weight * off * off;
    return o;                          // no weight of its own: it adds to what the faces there cost
}

class Simplifier {
public:
    Simplifier(const std::vector<HdBodyPoint>& points, const std::vector<u32>& corners);
    std::vector<HdSimpler> versions();

private:
    struct Corner { u32 point, from; };  // `from`: where in the list of corners it was made from
    struct Triangle { Corner at[3]; bool gone = false; };
    struct Step { double cost; u32 from, to, from_age, to_age; };
    struct Dearer { bool operator()(const Step& a, const Step& b) const { return a.cost > b.cost; } };

    std::vector<Spot> spots;             // of each point
    std::vector<u32> place;              // of each point: points at one place have the same
    std::vector<Planes> planes;          // of each point
    std::vector<Triangle> triangles;
    std::vector<std::vector<u32>> around; // of each place: its triangles, some of them gone
    std::vector<u32> age;                // of each place: how often it changed
    std::vector<bool> taken;             // places that are gone
    std::priority_queue<Step, std::vector<Step>, Dearer> steps;
    size_t left = 0;                     // triangles
    double off = 0;

    void read_spots(const std::vector<HdBodyPoint>& points, const std::vector<u32>& corners);
    void read_planes();
    u32 place_at(const Triangle& t, int k) const { return place[t.at[k].point]; }
    bool has_place(const Triangle& t, u32 which) const { return place_at(t, 0) == which || place_at(t, 1) == which || place_at(t, 2) == which; }
    std::vector<u32> neighbours(u32 of) const;
    bool pairs_of(u32 from, u32 to, std::vector<std::pair<Corner, Corner>>& pairs) const;
    bool turns_over(u32 from, u32 to) const;
    void offer(u32 from, u32 to);
    void take_out(const Step& step);
    HdSimpler now() const;
};

Simplifier::Simplifier(const std::vector<HdBodyPoint>& points, const std::vector<u32>& corners) {
    read_spots(points, corners);
    for (size_t i = 0; i + 2 < corners.size(); i += 3) {
        Triangle t;
        for (u32 k = 0; k < 3; k++) t.at[k] = {corners[i + k], (u32)i + k};
        if (place_at(t, 0) == place_at(t, 1) || place_at(t, 1) == place_at(t, 2) || place_at(t, 2) == place_at(t, 0)) continue;
        for (int k = 0; k < 3; k++) around[place_at(t, k)].push_back((u32)triangles.size());
        triangles.push_back(t);
    }
    left = triangles.size();
    read_planes();
    for (u32 from = 0; from < around.size(); from++) for (u32 to : neighbours(from)) offer(from, to);
}

void Simplifier::read_spots(const std::vector<HdBodyPoint>& points, const std::vector<u32>& corners) {
    std::map<std::array<float, 3>, u32> places;
    for (const HdBodyPoint& p : points) {
        place.push_back(places.insert({{p.at[0], p.at[1], p.at[2]}, (u32)places.size()}).first->second);
        const double repeats = p.rgb[1];                 // solid_textured_point()
        spots.push_back({p.at[0], p.at[1], p.at[2], p.out[3] / 32767.0 * repeats, p.face[3] / 32767.0 * repeats});
    }
    around.resize(places.size());
    age.resize(places.size(), 0);
    taken.resize(places.size(), false);

    // how long the picture's side is on the model, on average
    double surface = 0, shown = 0;
    for (size_t i = 0; i + 2 < corners.size(); i += 3) {
        const Spot &a = spots[corners[i]], &b = spots[corners[i + 1]], &c = spots[corners[i + 2]];
        surface += length(cross(place_of(b) - place_of(a), place_of(c) - place_of(a)));
        shown += std::fabs((b[3] - a[3]) * (c[4] - a[4]) - (b[4] - a[4]) * (c[3] - a[3]));
    }
    const double side = shown > 1e-12 ? std::sqrt(surface / shown) : 0;
    for (Spot& s : spots) { s[3] *= side; s[4] *= side; }
}

void Simplifier::read_planes() {
    planes.resize(spots.size());
    // an edge inside the surface has the same two points on both its sides; the others are open, or on a seam
    std::map<std::pair<u32, u32>, int> sides;
    for (const Triangle& t : triangles) for (int k = 0; k < 3; k++) {
        const u32 one = t.at[k].point, other = t.at[(k + 1) % 3].point;
        sides[{std::min(one, other), std::max(one, other)}]++;
    }
    for (const Triangle& t : triangles) {
        const Vec a = place_of(spots[t.at[0].point]), b = place_of(spots[t.at[1].point]), c = place_of(spots[t.at[2].point]);
        const Vec facing = cross(b - a, c - a);
        const Planes own = plane_of(spots[t.at[0].point], spots[t.at[1].point], spots[t.at[2].point], length(facing) / 2);
        for (const Corner& corner : t.at) planes[corner.point].add(own);
        for (int k = 0; k < 3; k++) {
            const u32 one = t.at[k].point, other = t.at[(k + 1) % 3].point;
            if (sides[{std::min(one, other), std::max(one, other)}] == 2) continue;
            const Planes wall = wall_at(place_of(spots[one]), place_of(spots[other]), facing);
            planes[one].add(wall);
            planes[other].add(wall);
        }
    }
}

std::vector<u32> Simplifier::neighbours(u32 of) const {
    std::vector<u32> o;
    for (u32 i : around[of]) {
        if (triangles[i].gone) continue;
        for (int k = 0; k < 3; k++) if (const u32 p = place_at(triangles[i], k); p != of) o.push_back(p);
    }
    std::sort(o.begin(), o.end());
    o.erase(std::unique(o.begin(), o.end()), o.end());
    return o;
}

// Which of the points at `to` each of those at `from` becomes. false: one of them has none there, it is on the other side of a seam
bool Simplifier::pairs_of(u32 from, u32 to, std::vector<std::pair<Corner, Corner>>& pairs) const {
    pairs.clear();
    const auto known = [&](u32 point) { return std::any_of(pairs.begin(), pairs.end(), [&](const auto& pair) { return pair.first.point == point; }); };
    for (u32 i : around[from]) {
        const Triangle& t = triangles[i];
        if (t.gone || !has_place(t, to)) continue;
        Corner leaves = {}, stays = {};
        for (int k = 0; k < 3; k++) {
            if (place_at(t, k) == from) leaves = t.at[k];
            if (place_at(t, k) == to) stays = t.at[k];
        }
        if (!known(leaves.point)) pairs.push_back({leaves, stays});
    }
    for (u32 i : around[from]) {
        const Triangle& t = triangles[i];
        if (t.gone) continue;
        for (int k = 0; k < 3; k++) if (place_at(t, k) == from && !known(t.at[k].point)) return false;
    }
    return !pairs.empty();
}

// A triangle of `from` would face another way with that corner at `to`
bool Simplifier::turns_over(u32 from, u32 to) const {
    Vec there = {};
    for (u32 i : around[to]) for (int k = 0; k < 3; k++) if (!triangles[i].gone && place_at(triangles[i], k) == to) there = place_of(spots[triangles[i].at[k].point]);
    for (u32 i : around[from]) {
        const Triangle& t = triangles[i];
        if (t.gone || has_place(t, to)) continue;
        Vec was[3], is[3];
        for (int k = 0; k < 3; k++) {
            was[k] = place_of(spots[t.at[k].point]);
            is[k] = place_at(t, k) == from ? there : was[k];
        }
        const Vec before = cross(was[1] - was[0], was[2] - was[0]), after = cross(is[1] - is[0], is[2] - is[0]);
        if (dot(before, after) <= LEAST_LIKENESS * length(before) * length(after)) return true;
    }
    return false;
}

void Simplifier::offer(u32 from, u32 to) {
    std::vector<std::pair<Corner, Corner>> pairs;
    if (!pairs_of(from, to, pairs)) return;
    double cost = 0, weight = 0;
    for (const auto& [leaves, stays] : pairs) {
        cost += planes[leaves.point].at(spots[stays.point]);
        weight += planes[leaves.point].weight;
    }
    if (weight > 0) steps.push({cost / weight, from, to, age[from], age[to]});
}

void Simplifier::take_out(const Step& step) {
    std::vector<std::pair<Corner, Corner>> pairs;
    if (!pairs_of(step.from, step.to, pairs) || turns_over(step.from, step.to)) return;
    for (const auto& [leaves, stays] : pairs) planes[stays.point].add(planes[leaves.point]);
    for (u32 i : around[step.from]) {
        Triangle& t = triangles[i];
        if (t.gone) continue;
        if (has_place(t, step.to)) { t.gone = true; left--; continue; }
        for (Corner& corner : t.at) for (const auto& [leaves, stays] : pairs) if (corner.point == leaves.point) { corner = stays; break; }
        around[step.to].push_back(i);
    }
    taken[step.from] = true;
    around[step.from].clear();
    auto& there = around[step.to];
    there.erase(std::remove_if(there.begin(), there.end(), [&](u32 i) { return triangles[i].gone; }), there.end());
    age[step.to]++;
    off = std::max(off, std::sqrt(step.cost));
    for (u32 other : neighbours(step.to)) {
        offer(step.to, other);
        offer(other, step.to);
    }
}

HdSimpler Simplifier::now() const {
    HdSimpler o;
    o.off = (float)(off * FARTHEST);
    for (const Triangle& t : triangles) if (!t.gone) for (const Corner& corner : t.at) o.corners.push_back(corner.from);
    return o;
}

std::vector<HdSimpler> Simplifier::versions() {
    std::vector<HdSimpler> o;
    size_t next = left / 2;
    while (!steps.empty() && next >= FEWEST_TRIANGLES && o.size() < MOST_VERSIONS) {
        const Step step = steps.top();
        steps.pop();
        if (taken[step.from] || taken[step.to] || age[step.from] != step.from_age || age[step.to] != step.to_age) continue;
        take_out(step);
        if (left > next) continue;
        o.push_back(now());
        next = left / 2;
    }
    return o;
}

} // namespace

std::vector<HdSimpler> hd_simpler_versions(const std::vector<HdBodyPoint>& points, const std::vector<u32>& corners) {
    return Simplifier(points, corners).versions();
}
