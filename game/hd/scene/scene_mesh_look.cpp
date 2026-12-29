// scene_mesh_look.cpp - the port's own look of the disc's models (scene_mesh_look.h)
#include "scene_mesh_look.h"
#include "game/battle/memory/game_records.h"
#include "scene_face_look.h"
#include "game/hd/models/picture_part.h"
#include "game/renderer/texpack.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <unordered_map>

namespace scene {
namespace {

using Vector = std::array<float, 3>;

// ---------------------------------------------------------------- the solid of a mesh
// The triangles of a face, by its corners' numbers. The disc's faces are seen from the side where these go around as
// HdSolid::one_sided says; their corners' normals do not tell it: on a sharp edge some point away from their own face
struct Triangle { u32 corners[3]; };
constexpr Triangle TRIANGLES[2] = {{{0, 2, 1}}, {{2, 3, 1}}};

HdBodyPoint point_of(const PaintedFace::Corner& corner, const PaintedFace& face, const Paintings& paintings) {
    constexpr float WHOLE = 32767;             // of the picture's width or height
    constexpr u8 ONCE = 1;                     // the picture is not repeated
    const std::array<float, 2> place = paintings.place(face.painting, corner.on);
    const s16 on_picture[2] = {(s16)std::lround(std::clamp(place[0], 0.f, 1.f) * WHOLE), (s16)std::lround(std::clamp(place[1], 0.f, 1.f) * WHOLE)};
    const float at[3] = {corner.at[0], corner.at[1], corner.at[2]}, normal[3] = {corner.normal[0], corner.normal[1], corner.normal[2]};
    return solid_textured_point(at, normal, on_picture, (u8)std::lround(face.dimmest * 255), ONCE);
}

std::unique_ptr<HdSolid> solid_of(const Mesh& mesh, const Look& look, const MeshStyle& style) {
    auto solid = std::make_unique<HdSolid>();
    Paintings paintings;
    const bool is_plain = style.plain != LOOK_NONE && !is_of_one_colour(look) && !level_has_pictures_for(mesh, look);
    std::vector<PaintedFace> faces = is_plain ? faces_of_plant(mesh, look, style, paintings) : faces_as_drawn(mesh, look, style, paintings);
    for (PaintedFace& face : faces) paintings.shown(face);
    solid->picture = paintings.paint();
    solid->one_sided = true;

    std::map<Rgb8, std::vector<Vector>> outlines;  // by the colour of the line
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

// ---------------------------------------------------------------- the solids that are kept
// By the hash of all they are made of: a mesh or a picture that changes where it lies gives another one
struct Kept {
    std::unique_ptr<HdSolid> solid;
    u32 unseen = 0;                            // for so many pictures
};
std::unordered_map<u64, Kept> s_kept;

class Hash {
public:
    void add(u64 word) { hash_ = (hash_ ^ word) * 1099511628211ull; }
    u64 result() const { return hash_; }
private:
    u64 hash_ = 1469598103934665603ull;
};

// All that the faces show of their picture
PicturePart picture_of(const Look& look, int left, int top, int right, int bottom) {
    return {look.picture, look.picture_colours, look.picture_moved + left, top, look.picture_moved + right, bottom};
}

// The same for a whole mesh, none: it has no face with a picture
std::optional<PicturePart> picture_of(const Look& look, const Mesh& mesh) {
    int left = 255, top = 255, right = 0, bottom = 0;
    for (const MeshFace& face : mesh.faces)
        for (u32 i = 0; face.has_picture && i < face.corner_count; i++) {
            const int x = face.picture[i].x, y = face.picture[i].y;
            left = std::min(left, x), top = std::min(top, y), right = std::max(right, x), bottom = std::max(bottom, y);
        }
    if (right < left) return std::nullopt;
    return picture_of(look, left, top, right, bottom);
}

void add_look(Hash& hash, const Look& look, const MeshStyle& style) {
    hash.add((u64)look.picture << 32 | look.picture_colours);
    hash.add((u32)look.picture_moved);
    hash.add(look.plain_colour);
    hash.add((u64)style.plain << 40 | (u64)style.on_crown << 32 | style.wood);
    for (const float along : style.up) hash.add((u64)(s64)along);
    hash.add((u64)(u32)style.paint.hull << 32 | (u32)style.paint.panel);
    float colour = 1, light = 1;               // how strong the map's colours are: another map, another tone
    if (style.is_of_the_map && !hd_ground_virtual()) hd_env_tone_by(1, colour, light);
    hash.add((u64)std::lround(colour * 1000) << 32 | (u64)std::lround(light * 1000));
}

u64 hash_of(const PlacedPart& part, const MeshStyle& style) {
    Hash hash;
    int left = 255, top = 255, right = 0, bottom = 0;
    for (u32 record = part.polygons; const u32 first_word = mem_read32(record);) {
        const bool is_face = first_word & polygons::IS_FACE, has_picture = is_face && first_word & polygons::HAS_PICTURE;
        const u32 size = !is_face ? polygon_corners::SIZE : has_picture ? polygon_face::PICTURE_SIZE : polygon_face::PLAIN_SIZE;
        for (u32 at = 0; at < size; at += 4) hash.add(mem_read32(record + at));
        const bool has_fourth = polygons::number_in(first_word, 3) != polygon_face::NO_FOURTH;
        for (u32 i = 0; has_picture && i < (has_fourth ? 4u : 3u); i++) {
            const int x = polygon_face::picture_x(record, i), y = polygon_face::picture_y(record, i);
            left = std::min(left, x), top = std::min(top, y), right = std::max(right, x), bottom = std::max(bottom, y);
        }
        record += size;
    }
    if (right >= left) hash.add(hash_of_picture_part(picture_of(part.look, left, top, right, bottom)));
    add_look(hash, part.look, style);
    return hash.result();
}

u64 hash_of(const PlacedMesh& placed, const MeshStyle& style) {
    Hash hash;
    for (const MeshCorner& corner : placed.mesh.corners)
        for (const shots::Vector& vector : {corner.at, corner.normal}) hash.add((u64)(u16)vector.x << 32 | (u64)(u16)vector.y << 16 | (u16)vector.z);
    for (const MeshFace& face : placed.mesh.faces) {
        hash.add((u64)face.has_picture << 32 | face.corner_count);
        for (u32 i = 0; i < face.corner_count; i++) hash.add((u64)face.corners[i] << 32 | (u32)(face.picture[i].x << 8 | face.picture[i].y));
    }
    if (const auto picture = picture_of(placed.look, placed.mesh)) hash.add(hash_of_picture_part(*picture));
    add_look(hash, placed.look, style);
    return hash.result();
}

template <class MakeMesh> const HdSolid& kept_solid(u64 hash, const Look& look, const MeshStyle& style, const MakeMesh& make_mesh) {
    Kept& kept = s_kept[hash];
    kept.unseen = 0;
    if (!kept.solid) kept.solid = solid_of(make_mesh(), look, style);
    return *kept.solid;
}

// ---------------------------------------------------------------- what is seen through
// Its light is even: it is glass, ice or a glow
void add_half_seen(Drawing& drawing, const PlacedMesh& placed) {
    constexpr u8 AS_IT_IS = 128;               // of a picture's colours
    constexpr u32 HOW_MIXED = 5;               // in the number of the picture's page
    Pictured pictured;
    const PicturePart picture = picture_of(placed.look, placed.mesh).value_or(PicturePart{});
    pictured.picture = kept_cut_out(picture, Dots::WHOLLY_THERE);
    pictured.half_seen = kept_cut_out(picture, Dots::HALF_SEEN);
    const auto on_picture = [&](const MeshFace::PicturePoint& point) {
        const float across = (float)(placed.look.picture_moved + point.x - picture.left), down = (float)(point.y - picture.top);
        return HdPictured::Place{across / (float)(picture.right - picture.left + 1), down / (float)(picture.bottom - picture.top + 1)};
    };
    pictured.how_mixed = thing_pictures::picture(placed.look.picture).page >> HOW_MIXED & 3;
    Triangles plain;
    plain.blend = pictured.how_mixed == 0 ? Blend::COVERS : pictured.how_mixed == 2 ? Blend::TAKEN_AWAY : Blend::ADDED;
    plain.share = 0.5f;
    const u32 colour = placed.look.plain_colour;
    float middle[3] = {};
    for (u32 row = 0; row < 3; row++) middle[row] = (float)placed.place.m[row][3];
    for (const MeshFace& face : placed.mesh.faces) {
        const PaintedFace bare = bare_face(placed.mesh, face);
        for (u32 number = 0; number + 2 < face.corner_count; number++) {
            for (const u32 corner : TRIANGLES[number].corners) {
                float at[3];
                for (u32 row = 0; row < 3; row++) {
                    const double (&m)[4] = placed.place.m[row];
                    const Vector& own = bare.corners[corner].at;
                    at[row] = (float)(m[0] * own[0] + m[1] * own[1] + m[2] * own[2] + m[3]);
                }
                if (face.has_picture) {
                    pictured.corners.push_back({{at[0], at[1], at[2]}, {AS_IT_IS, AS_IT_IS, AS_IT_IS}, on_picture(face.picture[corner])});
                } else plain.corners.push_back({{at[0], at[1], at[2]}, {(u8)colour, (u8)(colour >> 8), (u8)(colour >> 16)}});
            }
        }
    }
    if (!pictured.corners.empty()) drawing.pictured(placed.who, middle, std::move(pictured));
    if (!plain.corners.empty()) drawing.see_through(placed.who, middle, std::move(plain));
}

} // namespace

// ----------------------------------------------------------------
void add_mesh(Drawing& drawing, const PlacedPart& part, const MeshStyle& style) {
    if (!part.polygons) return;
    static std::set<std::pair<u32, u32>> told;   // PROBE, never merged: the disc's shapes that are drawn
    if (told.insert({part.polygons, part.look.picture}).second)
        plog("probe mesh %08X picture %s thing kind %u number %u part %u\n", hd_mesh_hash(part.polygons), thing_pictures::picture(part.look.picture).name.c_str(),
             hd_in_ram(part.who.at) ? mem_read8(part.who.at) : 0, hd_in_ram(part.who.at) && hd_in_ram(mem_read32(part.who.at + 284)) ? mem_read32(mem_read32(part.who.at + 284)) : 0, part.who.part);
    if (part.look.is_see_through) add_half_seen(drawing, {part.who, part.place, mesh_at(part.polygons), part.look});
    else drawing.solid(part.who, part.place, kept_solid(hash_of(part, style), part.look, style, [&] { return mesh_at(part.polygons); }));
}

void add_mesh(Drawing& drawing, const PlacedMesh& mesh, const MeshStyle& style) {
    if (mesh.look.is_see_through) add_half_seen(drawing, mesh);
    else drawing.solid(mesh.who, mesh.place, kept_solid(hash_of(mesh, style), mesh.look, style, [&] { return mesh.mesh; }));
}

// Asked of every part of every view, so each answer is kept as long as the pictures are the same
bool shows_pictures_of_level(const PlacedPart& part) {
    if (!texpack::active() || !part.polygons) return false;
    static u32 s_generation = 0;
    static std::unordered_map<u64, bool> s_answers;     // by the hash of the part
    static std::unordered_map<u32, bool> s_before_hit;  // by its shape: white for a moment, it has no picture to look for
    if (s_generation != texpack::generation()) {
        s_generation = texpack::generation();
        s_answers.clear();
        s_before_hit.clear();
    }
    if (is_of_one_colour(part.look)) return s_before_hit[part.polygons];
    const auto [answer, is_new] = s_answers.try_emplace(hash_of(part, {}));
    if (is_new) answer->second = level_has_pictures_for(mesh_at(part.polygons), part.look);
    return s_before_hit[part.polygons] = answer->second;
}

void forget_unseen_meshes() {
    constexpr u32 LONG = 1000;                 // pictures
    for (auto kept = s_kept.begin(); kept != s_kept.end();) kept = ++kept->second.unseen > LONG ? s_kept.erase(kept) : std::next(kept);
}

} // namespace scene
