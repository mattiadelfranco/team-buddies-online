// hd_textured.cpp - reads the HD look's models with a picture on them (hd_textured.h).
#include "hd_textured.h"
#include "game/battle/memory/places_routines.h"
#include "shared/tbmap.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>

namespace {

const u32 MAGIC = 0x54484254;          // "TBHT"
const u16 VERSION = 1;
const u16 FLAG_OUTLINE = 1;            // a black line around it, as the port's own drawings have
const u16 FLAGS_KNOWN = FLAG_OUTLINE;
const u32 MOST_POINTS = 1u << 20;      // a record's size stops it long before; this keeps the sums below within 32 bits
const u32 MOST_PICTURE_SIDE = 2048;    // pixels
const float MOST_REACH = 1e6f;         // a model's own units: far beyond the largest map
const u32 POINTS_OF_SHORT_CORNERS = 65536; // up to so many points a corner names its point with two bytes, else with four

// The record as it lies in the file, little-endian, without gaps
struct Header {
    u32 magic;
    u16 version, flags;
    u8 dimmest;                        // how light a face is where it is turned away from the light, of 255
    u8 repeats;                        // the texture coordinates go from minus this to plus this
    u16 unused;
    u32 points, corners, picture_bytes;
    float lowest[3], size[3];          // the box the points lie in
};
struct Point {
    u16 at[3];                         // in the box: 0 its lowest corner, 65535 its highest
    s8 normal[3];                      // 127: one
    u8 bone;                           // for models that bend; 0 as long as none do
    s16 texture[2];                    // 32767: Header::repeats; from the picture's top left
};
static_assert(sizeof(Header) == 48 && sizeof(Point) == 14, "the record's layout");

struct Vec {
    float x, y, z;
    Vec operator+(Vec o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec operator-(Vec o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec operator*(float k) const { return {x * k, y * k, z * k}; }
};
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Vec unit(Vec a) {
    const float length = std::sqrt(dot(a, a));
    return length > 1e-9f ? a * (1 / length) : Vec{0, 0, 0};
}

// What a record says, once all of it has been checked
struct Model {
    Header header;
    std::vector<Point> points;
    std::vector<u32> corners;          // three for each triangle
    std::vector<u8> png;
};

bool header_ok(const Header& h, std::string& why) {
    if (h.magic != MAGIC) { why = "it is not a textured model"; return false; }
    if (h.version != VERSION || (h.flags & ~FLAGS_KNOWN) || h.unused) { why = "it is of another version"; return false; }
    if (!h.points || h.points > MOST_POINTS || !h.corners || h.corners % 3 || !h.repeats) { why = "its numbers are out of range"; return false; }
    for (int axis = 0; axis < 3; axis++) {
        const bool finite = std::isfinite(h.lowest[axis]) && std::isfinite(h.size[axis]);
        if (!finite || std::fabs(h.lowest[axis]) > MOST_REACH || h.size[axis] < 0 || h.size[axis] > MOST_REACH) { why = "its box is out of range"; return false; }
    }
    return true;
}

bool parse(const std::vector<u8>& record, Model& model, std::string& why) {
    Header& h = model.header;
    if (record.size() < sizeof h) { why = "it is cut short"; return false; }
    memcpy(&h, record.data(), sizeof h);
    if (!header_ok(h, why)) return false;

    const size_t corner_bytes = h.points <= POINTS_OF_SHORT_CORNERS ? 2 : 4;
    const u64 whole = sizeof h + (u64)h.points * sizeof(Point) + (u64)h.corners * corner_bytes + h.picture_bytes;
    if (whole != record.size()) { why = "its size is not what it says"; return false; }

    const u8* at = record.data() + sizeof h;
    model.points.resize(h.points);
    memcpy(model.points.data(), at, h.points * sizeof(Point));
    at += h.points * sizeof(Point);
    model.corners.assign(h.corners, 0);
    for (u32& corner : model.corners) {
        memcpy(&corner, at, corner_bytes);
        at += corner_bytes;
        if (corner >= h.points) { why = "a face has a corner that is not there"; return false; }
    }
    model.png.assign(at, at + h.picture_bytes);
    for (const Point& p : model.points) if (p.bone) { why = "it bends, which this version cannot draw"; return false; }
    return true;
}

Vec place_of(const Header& h, const Point& p) {
    const auto along = [&](int axis) { return h.lowest[axis] + h.size[axis] * (float)p.at[axis] / 65535.f; };
    return {along(0), along(1), along(2)};
}
Vec normal_of(const Point& p) { return unit({(float)p.normal[0], (float)p.normal[1], (float)p.normal[2]}); }

void add_faces(const Model& model, HdSolid& solid) {
    const Header& h = model.header;
    const u32 first = (u32)solid.points.size();
    for (const Point& p : model.points) {
        const Vec at = place_of(h, p), n = normal_of(p);
        solid.points.push_back(solid_textured_point({at.x, at.y, at.z}, {n.x, n.y, n.z}, p.texture, h.dimmest, h.repeats));
    }
    for (u32 corner : model.corners) solid.order.push_back(first + corner);
}

// The card tells a face's front by the way its corners go around, and the outline shows only from behind: they must go around
// as the normals say, whatever the program that made the model does.
void wind_by_normals(Model& model) {
    for (size_t k = 0; k + 2 < model.corners.size(); k += 3) {
        const Point& a = model.points[model.corners[k]];
        const Point& b = model.points[model.corners[k + 1]];
        const Point& c = model.points[model.corners[k + 2]];
        const Vec corner = place_of(model.header, a);
        const Vec facing = cross(place_of(model.header, b) - corner, place_of(model.header, c) - corner);
        if (dot(facing, normal_of(a) + normal_of(b) + normal_of(c)) < 0) std::swap(model.corners[k + 1], model.corners[k + 2]);
    }
}

} // namespace

// The line is the far side of the shape grown a little. Where the shape is open there is no far side, and `solid` needs more:
struct Edge { u32 from, to; Vec facing; };      // of one face alone, which faces that way; it goes around it from there to there

static std::vector<Edge> open_edges(const std::vector<Vec>& places, const std::vector<u32>& corners) {
    std::map<std::pair<u32, u32>, Vec> edges;
    for (size_t face = 0; face + 2 < corners.size(); face += 3) {
        const u32* c = &corners[face];
        const Vec facing = unit(cross(places[c[1]] - places[c[0]], places[c[2]] - places[c[0]]));
        for (int k = 0; k < 3; k++) edges[{c[k], c[(k + 1) % 3]}] = facing;
    }
    std::vector<Edge> open;
    for (const auto& [ends, facing] : edges)
        if (ends.first != ends.second && !edges.count({ends.second, ends.first})) open.push_back({ends.first, ends.second, facing});
    return open;
}

// a flat hole that the faces around it stand on - a trunk has nothing under it - is closed: a face from its middle to each of its
// edges. Those edges are no longer open; what is left are the edges of thin things, whose faces lie in the hole's own plane: a
// leaf's, or a frame's, which is seen through
static void close_flat_holes(std::vector<Vec>& places, std::vector<u32>& corners, std::vector<Edge>& open) {
    constexpr float FLAT = 0.02f;                // so far from one plane at most, of how far its corners are from its middle
    constexpr float LIES_IN_IT = 0.9f;           // a face's way out along that of the hole's plane, from this on
    std::vector<Edge> thin, left = open;
    while (!left.empty()) {
        std::vector<Edge> rim = {left.back()};
        left.pop_back();
        while (rim.back().to != rim.front().from) {
            const auto next = std::find_if(left.begin(), left.end(), [&](const Edge& edge) { return edge.from == rim.back().to; });
            if (next == left.end()) break;
            rim.push_back(*next);
            left.erase(next);
        }
        Vec middle = {0, 0, 0}, across = {0, 0, 0};
        for (const Edge& edge : rim) middle = middle + places[edge.from] * (1 / (float)rim.size());
        for (const Edge& edge : rim) across = across + cross(places[edge.from] - middle, places[edge.to] - middle);
        across = unit(across);
        const bool is_thin = std::all_of(rim.begin(), rim.end(), [&](const Edge& edge) { return std::fabs(dot(edge.facing, across)) > LIES_IN_IT; });
        float off = 0, reach = 0;
        for (const Edge& edge : rim) {
            const Vec way = places[edge.from] - middle;
            off = std::max(off, std::fabs(dot(way, across)));
            reach = std::max(reach, std::sqrt(dot(way, way)));
        }
        if (is_thin || rim.size() < 3 || rim.back().to != rim.front().from || off > FLAT * reach) {
            thin.insert(thin.end(), rim.begin(), rim.end());
            continue;
        }
        places.push_back(middle);
        for (const Edge& edge : rim) corners.insert(corners.end(), {edge.to, edge.from, (u32)places.size() - 1});
    }
    open = thin;
}

// along the edges of a thin thing: a band that goes on from it outwards, as wide as the line
static void add_bands(HdSolid& solid, const std::vector<Vec>& places, const std::vector<Edge>& edges, const std::array<u8, 3>& colour) {
    const auto outwards = [&](const Edge& edge) { return unit(cross(places[edge.to] - places[edge.from], edge.facing)); };
    std::map<u32, Vec> way;                      // of a corner, between those of its edges
    for (const Edge& edge : edges) for (const u32 end : {edge.from, edge.to}) way[end] = way.insert({end, {0, 0, 0}}).first->second + outwards(edge);
    const u8 rgb[3] = {colour[0], colour[1], colour[2]};
    std::map<u32, u32> first;                    // of a corner's two points: where it is, and where the line ends
    const auto add_point = [&](const Vec& at, const Vec& grown) {
        solid.points.push_back(solid_point({at.x, at.y, at.z}, {0, 0, 0}, {grown.x, grown.y, grown.z}, rgb, 1, SOLID_INK));
    };
    for (const auto& [corner, sum] : way) {
        const auto its_edge = std::find_if(edges.begin(), edges.end(), [&, one = corner](const Edge& edge) { return edge.from == one || edge.to == one; });
        const Vec between = unit(sum);
        first[corner] = (u32)solid.points.size();
        add_point(places[corner], {0, 0, 0});
        add_point(places[corner], between * (1 / std::max(dot(between, outwards(*its_edge)), 0.5f)));   // longer at a point
    }
    for (const Edge& edge : edges) {             // the line shows from behind: they go around the other way
        const u32 from = first[edge.from], to = first[edge.to];
        solid.order.insert(solid.order.end(), {from, to, to + 1, from, to + 1, from + 1});
    }
}

// All faces that meet at a place must move it the same way, also where the picture or the light has a seam: so the places are
// joined first
void hd_textured_outline(HdSolid& solid, const std::vector<std::array<float, 3>>& corners, const std::array<u8, 3>& colour) {
    std::map<std::array<float, 3>, u32> joined;  // a place, and its number among the outline's points
    std::vector<u32> number;
    std::vector<Vec> places;
    for (const std::array<float, 3>& corner : corners) {
        const auto [found, fresh] = joined.insert({corner, (u32)places.size()});
        if (fresh) places.push_back({corner[0], corner[1], corner[2]});
        number.push_back(found->second);
    }
    std::vector<Edge> open = open_edges(places, number);
    close_flat_holes(places, number, open);
    std::vector<Vec> way(places.size(), {0, 0, 0});

    // each face counts by its angle there: a square of two triangles counts as one
    std::vector<Vec> facing(number.size() / 3);
    std::vector<float> angle(number.size(), 0), angles(places.size(), 0);
    for (size_t face = 0; face < facing.size(); face++) {
        const u32* c = &number[face * 3];
        const Vec at[3] = {places[c[0]], places[c[1]], places[c[2]]};
        facing[face] = unit(cross(at[1] - at[0], at[2] - at[0]));
        for (int k = 0; k < 3; k++) {
            const Vec one = unit(at[(k + 1) % 3] - at[k]), other = unit(at[(k + 2) % 3] - at[k]);
            const float here = std::acos(std::clamp(dot(one, other), -1.f, 1.f));
            angle[face * 3 + (size_t)k] = here;
            angles[c[k]] += here;
            way[c[k]] = way[c[k]] + facing[face] * here;
        }
    }
    for (Vec& w : way) w = unit(w);

    // at an edge the way is longer, so that the line is as thick there as along a face
    std::vector<float> straight(places.size(), 0);
    for (size_t k = 0; k < number.size(); k++) straight[number[k]] += angle[k] * dot(facing[k / 3], way[number[k]]);
    const u32 before = (u32)solid.points.size();
    const u8 rgb[3] = {colour[0], colour[1], colour[2]};
    for (size_t i = 0; i < places.size(); i++) {
        const float longer = 1 / std::max(angles[i] > 0 ? straight[i] / angles[i] : 1, 0.5f); // solid_point() takes a way of up to 2
        const Vec grown = way[i] * longer;
        solid.points.push_back(solid_point({places[i].x, places[i].y, places[i].z}, {0, 0, 0}, {grown.x, grown.y, grown.z}, rgb, 1, SOLID_INK));
    }
    for (const u32 place : number) solid.order.push_back(before + place);
    add_bands(solid, places, open, colour);
    solid.outline = (u32)solid.order.size();
}

bool hd_textured_read(const std::vector<u8>& record, HdSolid& solid, std::string& why) {
    Model model;
    if (!parse(record, model, why)) return false;
    tbmap::Image image;
    if (!tbmap::png_read(model.png.data(), model.png.size(), image, MOST_PICTURE_SIDE)) { why = "its picture is not a PNG this game reads"; return false; }
    auto picture = std::make_shared<HdPicture>();
    picture->w = image.w;
    picture->h = image.h;
    picture->rgba = std::move(image.rgba);
    picture->repeats = model.header.repeats > 1;

    wind_by_normals(model);
    solid = {};
    solid.picture = picture;
    if (model.header.flags & FLAG_OUTLINE) {
        std::vector<std::array<float, 3>> corners;
        for (u32 corner : model.corners) {
            const Vec at = place_of(model.header, model.points[corner]);
            corners.push_back({at.x, at.y, at.z});
        }
        hd_textured_outline(solid, corners);
    }
    add_faces(model, solid);
    solid.versions.push_back({0, solid.outline, solid.outline, (u32)solid.order.size() - solid.outline, 0});
    solid.done();
    return true;
}

void hd_textured_add(HdSolid& solid, const std::vector<HdSimpler>& simpler) {
    // all outlines come first in `order`, then all faces. A corner's point in the outline is the one at the same place in it
    const std::vector<u32> outline(solid.order.begin(), solid.order.begin() + solid.outline);
    const std::vector<u32> faces(solid.order.begin() + solid.outline, solid.order.end());
    solid.order = outline;
    for (const HdSimpler& version : simpler) {
        const u32 first = (u32)solid.order.size();
        if (!outline.empty()) for (u32 corner : version.corners) solid.order.push_back(outline[corner]);
        solid.versions.push_back({first, (u32)solid.order.size() - first, 0, (u32)version.corners.size(), version.off});
    }
    solid.outline = (u32)solid.order.size();
    solid.versions[0].faces = solid.outline;
    solid.order.insert(solid.order.end(), faces.begin(), faces.end());
    for (size_t i = 0; i < simpler.size(); i++) {
        solid.versions[i + 1].faces = (u32)solid.order.size();
        for (u32 corner : simpler[i].corners) solid.order.push_back(faces[corner]);
    }
    solid.done();
}

u64 hd_textured_picture_bytes(const HdSolid& solid) {
    return solid.picture ? (u64)solid.picture->w * solid.picture->h * 4 * 4 / 3 : 0; // the smaller ones: a third more
}
u64 hd_textured_shape_bytes(const HdSolid& solid) { return solid.points.size() * sizeof solid.points[0] + solid.order.size() * sizeof solid.order[0]; }

void hd_textured_halve_picture(HdSolid& solid) {
    const HdPicture& whole = *solid.picture;
    auto half = std::make_shared<HdPicture>();
    half->w = std::max(whole.w / 2, 1);
    half->h = std::max(whole.h / 2, 1);
    half->repeats = whole.repeats;
    half->rgba.reserve((size_t)half->w * half->h);
    for (int y = 0; y < half->h; y++) for (int x = 0; x < half->w; x++) {
        // the mean of four; a colour counts by its opacity, so that what lies under see-through places does not come out
        u32 colour[3] = {}, opacity = 0;
        for (int k = 0; k < 4; k++) {
            const int from_x = std::min(x * 2 + (k & 1), whole.w - 1), from_y = std::min(y * 2 + (k >> 1), whole.h - 1);
            const u32 pixel = whole.rgba[(size_t)from_y * whole.w + from_x], alpha = pixel >> 24;
            for (int c = 0; c < 3; c++) colour[c] += (pixel >> (8 * c) & 255) * alpha;
            opacity += alpha;
        }
        u32 mean = (opacity + 2) / 4 << 24;
        for (int c = 0; c < 3 && opacity; c++) mean |= (colour[c] + opacity / 2) / opacity << (8 * c);
        half->rgba.push_back(mean);
    }
    solid.picture = half;
    solid.id = 0;                      // for the card another one, whose picture it does not have yet
    solid.done();
}

void hd_textured_drop(HdSolid& solid, size_t versions) {
    versions = std::min(versions, solid.versions.size() - 1);
    if (!versions) return;
    solid.versions.erase(solid.versions.begin(), solid.versions.begin() + (long)versions);
    // what is left of `order`, all outlines first, and the points that has
    std::vector<u32> order, renamed(solid.points.size(), ~0u);
    std::vector<HdBodyPoint> points;
    const auto keep = [&](u32& from, u32 count) {
        const u32 first = (u32)order.size();
        for (u32 k = from; k < from + count; k++) {
            u32& name = renamed[solid.order[k]];
            if (name == ~0u) {
                name = (u32)points.size();
                points.push_back(solid.points[solid.order[k]]);
            }
            order.push_back(name);
        }
        from = first;
    };
    for (HdSolid::Version& version : solid.versions) keep(version.outline, version.outline_n);
    solid.outline = (u32)order.size();
    for (HdSolid::Version& version : solid.versions) keep(version.faces, version.faces_n);
    solid.order = std::move(order);
    solid.points = std::move(points);
    solid.done();
}

// How many pixels of the picture that is drawn one unit of the model is wide at most, as it is seen: where its box is nearest
static float pixels_of_unit(const HdSolid& solid, const HdBodySeen& seen) {
    float longest = 0, depth = seen.m[2][3];
    for (int axis = 0; axis < 3; axis++) {
        const float across = seen.m[0][axis], down = seen.m[1][axis], deep = seen.m[2][axis];
        longest = std::max(longest, std::sqrt(across * across + down * down + deep * deep));
        depth += deep * solid.mid[axis] - std::fabs(deep) * solid.half[axis];
    }
    if (depth <= 0) return INFINITY;                     // some of it is beside or behind the camera
    return longest * seen.screen[2] / depth * (float)render_scale();
}

static const HdSolid::Version& version_for(const HdSolid& solid, const HdBodySeen& seen) {
    // TB_HD_SIMPLER (test aid): how many pixels a version may be off; 0: always the model as it is
    static const float MOST_PIXELS = [] { const char* text = getenv("TB_HD_SIMPLER"); return text ? (float)atof(text) : 0.75f; }();
    const float pixels = pixels_of_unit(solid, seen);
    size_t best = 0;
    while (best + 1 < solid.versions.size() && solid.versions[best + 1].off * pixels <= MOST_PIXELS) best++;
    return solid.versions[best];
}

void hd_textured_show(const HdSolid& solid, const HdBodySeen& seen, HdShown& out) {
    const u32 how = (u32)out.seen.size();
    const HdSolid::Version& version = version_for(solid, seen);
    out.seen.push_back(seen);
    const bool outlined = version.outline_n && seen.row[3] > 0;
    if (outlined) out.runs.push_back({&solid, how, version.outline, version.outline_n, true});
    out.runs.push_back({&solid, how, version.faces, version.faces_n, true});
}
