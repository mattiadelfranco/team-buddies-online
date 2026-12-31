// scene_painted_solid.cpp - see scene_painted_solid.h
#include "scene_painted_solid.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace scene {
namespace {

HdBodyPoint point_of(const PaintedFace::Corner& corner, const PaintedFace& face, const Paintings& paintings) {
    constexpr float WHOLE = 32767;             // of the picture's width or height
    constexpr u8 ONCE = 1;                     // the picture is not repeated
    const std::array<float, 2> place = paintings.place(face.painting, corner.on);
    const s16 on_picture[2] = {(s16)std::lround(std::clamp(place[0], 0.f, 1.f) * WHOLE), (s16)std::lround(std::clamp(place[1], 0.f, 1.f) * WHOLE)};
    const float at[3] = {corner.at[0], corner.at[1], corner.at[2]}, normal[3] = {corner.normal[0], corner.normal[1], corner.normal[2]};
    return solid_textured_point(at, normal, on_picture, (u8)std::lround(face.dimmest * 255), ONCE);
}

} // namespace

std::unique_ptr<HdSolid> solid_of_faces(std::vector<PaintedFace> faces, Paintings& paintings) {
    auto solid = std::make_unique<HdSolid>();
    for (PaintedFace& face : faces) paintings.shown(face);
    solid->picture = paintings.paint();
    solid->one_sided = true;

    std::map<Rgb8, std::vector<std::array<float, 3>>> outlines;   // by the colour of the line
    std::vector<HdBodyPoint> points;
    std::vector<u32> order;
    for (const PaintedFace& face : faces) {
        const u32 first = (u32)points.size();
        for (const PaintedFace::Corner& corner : face.corners) points.push_back(point_of(corner, face, paintings));
        for (u32 number = 0; number + 2 < face.corners.size(); number++) {
            for (const u32 corner : TRIANGLES[number].corners) {
                order.push_back(first + corner);
                if (face.is_outlined) outlines[face.line].push_back(face.corners[corner].at);
            }
        }
    }
    for (const auto& [colour, corners] : outlines) hd_textured_outline(*solid, corners, colour);
    const u32 before = (u32)solid->points.size();
    solid->points.insert(solid->points.end(), points.begin(), points.end());
    for (const u32 corner : order) solid->order.push_back(before + corner);
    solid->versions.push_back({0, solid->outline, solid->outline, (u32)order.size(), 0});
    solid->done();
    return solid;
}

} // namespace scene
