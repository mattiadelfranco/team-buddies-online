// hd_textured.cpp - reads the HD look's models with a picture on them (hd_textured.h).
#include "hd_textured.h"
#include "tbmap.h"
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
const u8 OUTLINE_COLOUR[3] = {14, 13, 13};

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

// The outline is the model's far side, grown and black (hd_kept.h). All faces that meet at a place must move it the same way,
// also where the picture or the light has a seam and the record has several points there: so the places are joined first.
void add_outline(const Model& model, HdSolid& solid) {
    std::map<std::array<u16, 3>, u32> joined;    // a place, and its number among the outline's points
    std::vector<u32> number(model.points.size());
    std::vector<Vec> places, way;
    for (size_t i = 0; i < model.points.size(); i++) {
        const Point& p = model.points[i];
        const auto [found, fresh] = joined.insert({{p.at[0], p.at[1], p.at[2]}, (u32)places.size()});
        if (fresh) places.push_back(place_of(model.header, p));
        number[i] = found->second;
    }
    way.assign(places.size(), {0, 0, 0});

    // each face counts by its angle there: a square of two triangles counts as one
    std::vector<Vec> facing(model.corners.size() / 3);
    std::vector<float> angle(model.corners.size(), 0), angles(places.size(), 0);
    for (size_t face = 0; face < facing.size(); face++) {
        const u32* c = &model.corners[face * 3];
        const Vec at[3] = {places[number[c[0]]], places[number[c[1]]], places[number[c[2]]]};
        facing[face] = unit(cross(at[1] - at[0], at[2] - at[0]));
        for (int k = 0; k < 3; k++) {
            const Vec one = unit(at[(k + 1) % 3] - at[k]), other = unit(at[(k + 2) % 3] - at[k]);
            const float here = std::acos(std::clamp(dot(one, other), -1.f, 1.f));
            angle[face * 3 + (size_t)k] = here;
            angles[number[c[k]]] += here;
            way[number[c[k]]] = way[number[c[k]]] + facing[face] * here;
        }
    }
    for (Vec& w : way) w = unit(w);

    // at an edge the way is longer, so that the line is as thick there as along a face
    std::vector<float> straight(places.size(), 0);
    for (size_t k = 0; k < model.corners.size(); k++) {
        const u32 place = number[model.corners[k]];
        straight[place] += angle[k] * dot(facing[k / 3], way[place]);
    }
    const u32 first = (u32)solid.points.size();
    for (size_t i = 0; i < places.size(); i++) {
        const float longer = 1 / std::max(angles[i] > 0 ? straight[i] / angles[i] : 1, 0.5f); // solid_point() takes a way of up to 2
        const Vec grown = way[i] * longer;
        solid.points.push_back(solid_point({places[i].x, places[i].y, places[i].z}, {0, 0, 0}, {grown.x, grown.y, grown.z}, OUTLINE_COLOUR, 1, SOLID_INK));
    }
    for (u32 corner : model.corners) solid.order.push_back(first + number[corner]);
    solid.outline = (u32)solid.order.size();
}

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
    if (model.header.flags & FLAG_OUTLINE) add_outline(model, solid);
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
