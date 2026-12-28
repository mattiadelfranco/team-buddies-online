// scene_face_look.cpp - what is painted on each face of a mesh in the port's look (scene_face_look.h)
#include "scene_face_look.h"
#include "game/hd/models/video_picture.h"
#include <algorithm>
#include <cmath>

namespace scene {
namespace {

// So many dots of a painting are as wide as one of the game's units, of which a square of the ground has 512
constexpr float DOTS_PER_UNIT = 1;
constexpr int SHEET = 64;                      // texels a side of the pictures that the port has drawings of
// The game's light is never full: what is as its picture has it, or in the colour its model says, gets so much of it at most
constexpr float FULL_LIGHT = 0.88f;

// ---------------------------------------------------------------- the picture of a face
// The texels it shows, first and last ones, counted from the corner of the page
struct Box {
    int left = 255, top = 255, right = 0, bottom = 0;
    int width() const { return right - left; }
    int height() const { return bottom - top; }
};
Box box_of(const MeshFace& face, const Look& look) {
    Box box;
    for (u32 i = 0; i < face.corner_count; i++) {
        const int x = (u8)(look.picture_x + face.picture[i].x), y = (u8)(look.picture_y + face.picture[i].y);
        box = {std::min(box.left, x), std::min(box.top, y), std::max(box.right, x), std::max(box.bottom, y)};
    }
    return box;
}

int drawing_of(const Look& look, const Box& box, const MeshStyle& style) {
    return hd_picture_of(look.picture_page, look.picture_palette, box.left, box.top, box.right, box.bottom, false, 0, 0, style.paint);
}

// Some faces go up to the first texel of the next picture: this one's last is meant
Box ended_in_its_picture(Box box) {
    if (box.right % SHEET == 0 && box.width() > 0 && box.width() <= SHEET) box.right--;
    if (box.bottom % SHEET == 0 && box.height() > 0 && box.height() <= SHEET) box.bottom--;
    return box;
}

// The port's drawing for a face, by hd_picture_of's numbers, -1 it has none; and the box, changed if that found it.
int drawing_for(const MeshFace& face, const Look& look, const MeshStyle& style, Box& box) {
    int drawing = drawing_of(look, box, style);
    if (drawing < 0) {
        const Box ended = ended_in_its_picture(box);
        drawing = drawing_of(look, ended, style);
        if (drawing >= 0) box = ended;
    }
    if (drawing < 0) return drawing;
    // One line of a picture all across the face - a gable's beams, the boards of a roof - looks like a plain colour, and is not
    constexpr int LONG = 8, HALF_SHEET = 32;
    const auto beside = [](int texel) { return texel % HALF_SHEET == HALF_SHEET - 1 ? texel - 1 : texel + 1; };
    Box wider = box;
    if (box.height() == 0 && box.width() > LONG && hd_picture_widens(drawing)) wider.bottom = beside(box.bottom);
    else if (box.width() == 0 && box.height() > LONG && (face.corner_count == 3 ? hd_picture_plain(drawing) : hd_picture_widens(drawing))) wider.right = beside(box.right);
    else return drawing;
    if (wider.bottom < wider.top) std::swap(wider.top, wider.bottom);
    if (wider.right < wider.left) std::swap(wider.left, wider.right);
    return drawing_of(look, wider, style);
}

void put_drawing(PaintedFace& painted_face, const MeshFace& face, const Look& look, int drawing, Paintings& paintings) {
    int across[4] = {}, down[4] = {};
    const bool is_double = hd_picture_half(drawing);
    const int texels = is_double ? 2 * SHEET : SHEET;
    for (u32 i = 0; i < face.corner_count; i++) {
        across[i] = (u8)(look.picture_x + face.picture[i].x) % texels;
        down[i] = (u8)(look.picture_y + face.picture[i].y) % texels;
    }
    if (!is_double) hd_picture_across(drawing, (int)face.corner_count, across, down);
    const float size = HD_PICTURE_TEXEL / (is_double ? 2 : 1);
    for (u32 i = 0; i < face.corner_count; i++) painted_face.corners[i].on = {(float)across[i] * size, (float)down[i] * size};
    painted_face.painting = paintings.named({Paintings::DRAWN, (u32)drawing}, [&] {
        Painting painting;
        painting.shapes = hd_picture_shapes(drawing);
        return painting;
    });
}

// The picture that is there, dot by dot
void put_video_picture(PaintedFace& painted_face, const MeshFace& face, const Look& look, const Box& box, const MeshStyle& style, Paintings& paintings) {
    for (u32 i = 0; i < face.corner_count; i++) {
        const float x = (float)((u8)(look.picture_x + face.picture[i].x) - box.left), y = (float)((u8)(look.picture_y + face.picture[i].y) - box.top);
        const auto from_edge_to_edge = [](float texel, int last) { return last ? texel * (float)(last + 1) / (float)last : 0.5f; };
        painted_face.corners[i].on = {from_edge_to_edge(x, box.width()), from_edge_to_edge(y, box.height())};
    }
    painted_face.painting = paintings.named({Paintings::FROM_VIDEO, (u32)box.left, (u32)box.top, (u32)box.right, (u32)box.bottom}, [&] {
        const auto picture = video_picture({look.picture_page, look.picture_palette, box.left, box.top, box.right, box.bottom});
        for (u32& dot : picture->rgba) {
            Rgb8 colour;
            for (u32 i = 0; i < 3; i++) colour[i] = (u8)((float)(dot >> 8 * i & 255) * FULL_LIGHT + 0.5f);
            colour = toned(colour, style);
            dot = (dot & 0xFF000000u) | (u32)colour[2] << 16 | (u32)colour[1] << 8 | colour[0];
        }
        Painting painting;
        painting.width = (float)(box.width() + 1);
        painting.height = (float)(box.height() + 1);
        painting.dots = picture;
        return painting;
    });
}

float length(const std::array<float, 3>& a, const std::array<float, 3>& b) { return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]); }

} // namespace

// ----------------------------------------------------------------
Rgb8 toned(Rgb8 colour, const MeshStyle& style) {
    constexpr float SHARE = 0.5f;              // of what the ground gets
    if (style.is_of_the_map && hd_env_toned() && !hd_ground_virtual()) hd_env_tone(colour[0], colour[1], colour[2], SHARE);
    return colour;
}

static const u16* palette_of(const Look& look) {
    return gpu_vram() + (look.picture_palette >> 6 & 511) * 1024 + (look.picture_palette & 63) * 16;
}

Rgb8 colour_of_palette(const Look& look, u32 number) {
    const u16 colour = palette_of(look)[number];
    Rgb8 rgb;
    for (u32 i = 0; i < 3; i++) rgb[i] = (u8)((colour >> 5 * i & 31) * 255 / 31);
    return rgb;
}

bool is_of_one_colour(const Look& look) {
    constexpr int COLOURS = 16, FIRST = 1, EVERY_OTHER = 2;
    constexpr u16 NEARLY_WHITE = 0x6318;
    const u16* palette = palette_of(look);
    for (int number = FIRST; number < COLOURS; number += EVERY_OTHER)
        if ((palette[number] & NEARLY_WHITE) != NEARLY_WHITE) return false;
    return true;
}

static Rgb8 plain_colour(const Look& look, float times) {
    Rgb8 colour;
    for (u32 i = 0; i < 3; i++) colour[i] = (u8)std::min((float)(look.plain_colour >> 8 * i & 255) * times + 0.5f, 255.f);
    return colour;
}
Rgb8 own_colour(const Look& look, const MeshStyle& style) { return toned(plain_colour(look, FULL_LIGHT), style); }

u32 Paintings::plain(u32 rgb) {
    return named({PLAIN, rgb}, [&] {
        const Rgb8 colour = {(u8)(rgb >> 16), (u8)(rgb >> 8), (u8)rgb};
        Painting painting;
        painting.shapes = {{painted(-1, -1, colour), painted(2, -1, colour), painted(2, 2, colour), painted(-1, 2, colour)}};
        return painting;
    });
}

void Paintings::shown(PaintedFace& face) {
    One& one = all_[face.painting];
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f, units = 0;
    for (size_t i = 0; i < face.corners.size(); i++) {
        const PaintedFace::Corner &here = face.corners[i], &next = face.corners[(i + 1) % face.corners.size()];
        left = std::min(left, here.on.x);
        top = std::min(top, here.on.y);
        right = std::max(right, here.on.x);
        bottom = std::max(bottom, here.on.y);
        const float on_painting = std::hypot(here.on.x - next.on.x, here.on.y - next.on.y);
        if (on_painting > 0) units = std::max(units, length(here.at, next.at) / on_painting);
    }
    if (one.painting.dots) {                   // all of it is shown, dot for dot: so large that they have sharp edges
        one.dots_per_unit = std::max({one.dots_per_unit, std::ceil(units * DOTS_PER_UNIT), (float)one.painting.dots->w / one.painting.width});
        return;
    }
    constexpr float FEWEST_DOTS = 4;           // of a painting, for a face that shows only a line or a point of it
    one.dots_per_unit = std::max(one.dots_per_unit, units * DOTS_PER_UNIT);
    const float least = one.dots_per_unit > 0 ? FEWEST_DOTS / one.dots_per_unit : 1;
    const auto at_least = [&](float& from, float& to) {
        if (to - from >= least) return;
        const float middle = (from + to) / 2;
        from = middle - least / 2;
        to = middle + least / 2;
    };
    at_least(left, right);
    at_least(top, bottom);
    Painting& painting = one.painting;
    if (one.is_shown) {
        left = std::min(left, painting.left);
        top = std::min(top, painting.top);
        right = std::max(right, painting.left + painting.width);
        bottom = std::max(bottom, painting.top + painting.height);
    }
    painting.left = left;
    painting.top = top;
    painting.width = right - left;
    painting.height = bottom - top;
    one.is_shown = true;
}

std::shared_ptr<HdPicture> Paintings::paint() {
    constexpr float OF_ONE_COLOUR = 4;         // dots a unit, where no face says how large it is
    for (One& one : all_) sheet_.add(std::move(one.painting), one.dots_per_unit > 0 ? one.dots_per_unit : OF_ONE_COLOUR);
    return sheet_.paint();
}

PaintedFace bare_face(const Mesh& mesh, const MeshFace& face) {
    PaintedFace bare;
    for (u32 i = 0; i < face.corner_count; i++) {
        const MeshCorner& corner = mesh.corners[face.corners[i]];
        PaintedFace::Corner one = {{(float)corner.at.x, (float)corner.at.y, (float)corner.at.z},
                                   {(float)corner.normal.x, (float)corner.normal.y, (float)corner.normal.z}, {0.5f, 0.5f}};
        const float long_ = std::max(std::hypot(one.normal[0], one.normal[1], one.normal[2]), 1e-6f);
        for (float& number : one.normal) number /= long_;
        bare.corners.push_back(one);
    }
    return bare;
}

// Its corners' normals are the face's own, on the side it is seen from (TRIANGLES in scene_mesh_look.cpp)
void light_evenly(PaintedFace& face) {
    using Vector = std::array<float, 3>;
    const auto way = [](const PaintedFace::Corner& from, const PaintedFace::Corner& to) { return Vector{to.at[0] - from.at[0], to.at[1] - from.at[1], to.at[2] - from.at[2]}; };
    const Vector one = way(face.corners.front(), face.corners.back()), other = way(face.corners[2], face.corners[1]);
    Vector out = {one[1] * other[2] - one[2] * other[1], one[2] * other[0] - one[0] * other[2], one[0] * other[1] - one[1] * other[0]};
    const float long_ = std::hypot(out[0], out[1], out[2]);
    if (long_ == 0) return;                    // it is a line
    for (float& number : out) number /= long_;
    for (PaintedFace::Corner& corner : face.corners) corner.normal = out;
}

std::vector<PaintedFace> faces_as_drawn(const Mesh& mesh, const Look& look, const MeshStyle& style, Paintings& paintings) {
    constexpr float PICTURE_AS_IT_IS = 255 / 128.f;    // this much of a plain colour, times the white of the picture
    const bool is_plain = is_of_one_colour(look);
    std::vector<PaintedFace> faces;
    for (const MeshFace& face : mesh.faces) {
        PaintedFace one = bare_face(mesh, face);
        if (style.has_edges) light_evenly(one);
        if (!face.has_picture || is_plain) {
            one.painting = paintings.plain(packed(face.has_picture ? plain_colour(look, PICTURE_AS_IT_IS) : own_colour(look, style)));
        } else {
            Box box = box_of(face, look);
            const int drawing = drawing_for(face, look, style, box);
            if (drawing >= 0) {
                put_drawing(one, face, look, drawing, paintings);
                one.is_outlined = !hd_picture_open(drawing, box.bottom);   // that part has gaps, and a line of its own around its shapes
            } else put_video_picture(one, face, look, box, style, paintings);
        }
        faces.push_back(std::move(one));
    }
    return faces;
}

} // namespace scene
