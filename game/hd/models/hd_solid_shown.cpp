// hd_solid_shown.cpp - what is drawn of the solids of the HD look (hd_solid.h), whose corners the graphics card keeps
#include "hd_solid.h"
#include <map>

namespace hd {
namespace {

constexpr Rgb INK = {13, 13, 14};

// As the graphics card has it: three corners for each of its triangles, then those of its hulls
struct Kept {
    HdSolid solid;
    std::vector<std::vector<u16>> hulls;         // of each: three corners for each of its triangles
};

void add_point(HdSolid& solid, V3 at, V3 normal, V3 out, Rgb colour, float low, int kind) {
    const u8 rgb[3] = {(u8)(colour.r + .5f), (u8)(colour.g + .5f), (u8)(colour.b + .5f)};
    solid.points.push_back(solid_point({at.x, at.y, at.z}, {normal.x, normal.y, normal.z}, {out.x, out.y, out.z}, rgb, low, kind));
}

Kept made_of(const Solid& shape) {
    constexpr float FULL_LIGHT = 1;
    Kept kept;
    for (const Tri& face : shape.t) {
        const Part& part = shape.parts[(size_t)face.part];
        for (int corner = 0; corner < 3; corner++) {
            if (face.ink) add_point(kept.solid, face.p[corner], unit(face.n[corner]), {0, 0, 0}, INK, FULL_LIGHT, SOLID_OWN | SOLID_DARK);
            else add_point(kept.solid, face.p[corner], unit(face.n[corner]), {0, 0, 0}, part.c, part.low, SOLID_OWN);
        }
    }
    for (const Hull& hull : shape.hulls) {
        const size_t first = kept.solid.points.size();
        for (size_t i = 0; i < hull.p.size(); i++) add_point(kept.solid, hull.p[i], {0, 0, 0}, hull.out[i], INK, 0, SOLID_INK);
        std::vector<u16>& corners = kept.hulls.emplace_back();
        for (const auto& face : hull.t)
            for (const int corner : face) corners.push_back((u16)(first + (size_t)corner));
    }
    kept.solid.done();
    return kept;
}

const Kept& kept_of(const Solid& shape) {
    static std::map<const Solid*, Kept> all;
    const auto had = all.find(&shape);
    return had != all.end() ? had->second : all.emplace(&shape, made_of(shape)).first->second;
}

// The far side of each hull, grown by the line's width: what is seen of it is a line around the solid
void add_line(const Solid& shape, const Kept& kept, float wide, V3 eye, HdShown& shown) {
    for (size_t which = 0; which < shape.hulls.size(); which++) {
        const Hull& hull = shape.hulls[which];
        for (size_t face = 0; face < hull.t.size(); face++) {
            const size_t corner = (size_t)hull.t[face][0];
            if (dot(hull.face[face], eye - hull.p[corner] - hull.out[corner] * wide) >= 0) continue;
            const u16* corners = &kept.hulls[which][face * 3];
            shown.order.insert(shown.order.end(), corners, corners + 3);
        }
    }
}

void add_faces(const Solid& shape, V3 eye, HdShown& shown) {
    static std::vector<int> far_to_near;         // kept for its memory only
    far_to_near.clear();
    shape.order(eye, far_to_near);
    for (const int which : far_to_near) {
        const Tri& face = shape.t[(size_t)which];
        const bool is_turned_here = dot(face.face, eye - face.p[0]) > 0;
        if (is_turned_here == face.ink) continue;
        for (int corner = 0; corner < 3; corner++) shown.order.push_back((u16)(which * 3 + corner));
    }
}

} // namespace

bool solid_show(const Solid& solid, const HdBodySeen& seen, V3 eye, HdShown& shown) {
    const Kept& kept = kept_of(solid);
    if (!hd_solid_ahead(kept.solid, seen)) return false;
    shown.seen.push_back(seen);
    shown.begin(&kept.solid, (u32)shown.seen.size() - 1);
    add_line(solid, kept, seen.row[3], eye, shown);
    add_faces(solid, eye, shown);
    shown.end();
    return true;
}

} // namespace hd
