// scene_plants.cpp - trees and rocks in the port's look: plain colours whatever their picture, a crown of soft greens with
// its fruits, the snow on a rock (scene_face_look.h)
#include "scene_face_look.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>

namespace scene {
namespace {

using Vector = std::array<float, 3>;
Vector operator+(Vector a, Vector b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
Vector operator-(Vector a, Vector b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vector operator*(Vector a, float times) { return {a[0] * times, a[1] * times, a[2] * times}; }
Vector cross(Vector a, Vector b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
float dot(Vector a, Vector b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
float length(Vector a) { return std::sqrt(dot(a, a)); }
Vector unit(Vector a) { return a * (1 / std::max(length(a), 1e-6f)); }

Rgb8 between(Rgb8 a, Rgb8 b, float share) {
    Rgb8 colour;
    for (u32 i = 0; i < 3; i++) colour[i] = (u8)((float)a[i] + ((float)b[i] - (float)a[i]) * share + 0.5f);
    return colour;
}
Rgb8 unpacked(u32 rgb) { return {(u8)(rgb >> 16), (u8)(rgb >> 8), (u8)rgb}; }

// ---------------------------------------------------------------- the picture the disc has on the face
// Its texels tell the faces of such a model apart, though none of them is shown
struct Texels {
    int left = 255, top = 255, right = 0, bottom = 0;
    explicit Texels(const MeshFace& face) {
        for (u32 i = 0; i < face.corner_count; i++) {
            left = std::min<int>(left, face.picture[i].x);
            top = std::min<int>(top, face.picture[i].y);
            right = std::max<int>(right, face.picture[i].x);
            bottom = std::max<int>(bottom, face.picture[i].y);
        }
    }
    int high() const { return bottom - top; }
    bool is_a_few() const { return right - left <= 24 && high() <= 8; }   // a stump's burnt top, the snow on top of a rock
};
// Corners 1 and 3 of a square face are above, 0 and 2 below them
bool is_upright(const MeshFace& face) {
    return face.corner_count == 4 && face.picture[1].y < face.picture[0].y && face.picture[3].y < face.picture[2].y;
}

// ---------------------------------------------------------------- trunks, stumps and rocks
struct Plain { Rgb8 colour; float dimmest; };
constexpr Plain STUMPS_TOP = {{78, 58, 47}, 0.52f}, ROCK = {{174, 100, 48}, 0.60f}, STONE = {{158, 165, 172}, 0.61f}, SNOW = {{244, 247, 250}, 0.69f};
constexpr float WOOD_DIMMEST = 0.62f;

Plain plain_of(const MeshStyle& style, const Texels& texels) {
    if (style.plain == LOOK_ROCK) return ROCK;
    if (style.plain == LOOK_SNOW_ROCK) return texels.is_a_few() ? SNOW : STONE;
    if (style.plain == LOOK_STUMP && texels.is_a_few()) return STUMPS_TOP;
    return {unpacked(style.wood), WOOD_DIMMEST};
}

// The side of a stump: black above, where the tree burnt down
void put_burnt(PaintedFace& painted_face, const MeshFace& face, const Texels& texels, Rgb8 wood, Paintings& paintings) {
    constexpr Rgb8 SOOT = {8, 8, 8};
    constexpr float SHARE_OF_WOOD = 0.2f;
    Rgb8 burnt = SOOT;
    for (u32 i = 0; i < 3; i++) burnt[i] = (u8)(burnt[i] + (float)wood[i] * SHARE_OF_WOOD);
    painted_face.painting = paintings.named({Paintings::BURNT, packed(wood)}, [&] {
        Painting painting;
        painting.shapes = {{painted(0, 0, burnt), painted(1, 0, burnt), painted(1, 1, wood), painted(0, 1, wood)}};
        return painting;
    });
    for (u32 i = 0; i < face.corner_count; i++)
        painted_face.corners[i].on = {i & 1 ? 1.f : 0.f, face.picture[i].y < (texels.top + texels.bottom) / 2 ? 0.f : 1.f};
}

// A square painting for an upright face: 0, 0 its corner 1, across to corner 3, down to corner 0
void put_square(PaintedFace& face) {
    constexpr OnPainting CORNERS[4] = {{0, 1}, {0, 0}, {1, 1}, {1, 0}};
    for (u32 i = 0; i < 4; i++) face.corners[i].on = CORNERS[i];
}
using Line = std::vector<OnPainting>;
// What hangs from the upper edge of the square down to this line
void add_hanging(Painting& painting, const Line& line, const std::function<Rgb8(float y)>& colour) {
    for (size_t i = 0; i + 1 < line.size(); i++) {
        const OnPainting a = line[i], b = line[i + 1];
        painting.shapes.push_back({painted(a.x, 0, colour(0)), painted(b.x, 0, colour(0)), painted(b.x, b.y, colour(b.y)), painted(a.x, a.y, colour(a.y))});
    }
}

// The snow that runs down the side of a rock
void put_snow(PaintedFace& face, const MeshStyle& style, Paintings& paintings) {
    static const Line EDGE = {{0, .08f}, {.1f, .24f}, {.2f, .34f}, {.32f, .32f}, {.42f, .2f}, {.52f, .18f}, {.62f, .3f}, {.72f, .44f}, {.82f, .42f}, {.92f, .22f}, {1, .08f}};
    const Rgb8 stone = toned(STONE.colour, style), snow = toned(SNOW.colour, style);
    face.painting = paintings.named({Paintings::TRIMMED, packed(stone)}, [&] {
        Painting painting;
        painting.shapes = {{painted(0, 0, stone), painted(1, 0, stone), painted(1, 1, stone), painted(0, 1, stone)}};
        add_hanging(painting, EDGE, [&](float) { return snow; });
        return painting;
    });
    put_square(face);
}

// ---------------------------------------------------------------- crowns
// Its colours go by how far down a place is on it: 0 its top, 1 its lowest leaves
class Crown {
public:
    Crown(const Mesh& mesh, const MeshStyle& style) : style_(style) {
        Vector least = {1e9f, 1e9f, 1e9f}, most = {-1e9f, -1e9f, -1e9f};
        for (const MeshFace& face : mesh.faces)
            for (u32 i = 0; i < face.corner_count; i++) {
                const shots::Vector& corner = mesh.corners[face.corners[i]].at;
                const Vector at = {(float)corner.x, (float)corner.y, (float)corner.z};
                for (u32 axis = 0; axis < 3; axis++) {
                    least[axis] = std::min(least[axis], at[axis]);
                    most[axis] = std::max(most[axis], at[axis]);
                }
                top_ = std::max(top_, dot(at, style.up));
                bottom_ = std::min(bottom_, dot(at, style.up));
            }
        middle_ = (least + most) * 0.5f;
    }
    float down(const PaintedFace::Corner& corner) const { return (top_ - dot(corner.at, style_.up)) / std::max(top_ - bottom_, 1.f); }

    // The light goes over it as over a ball, without the edges of its few faces
    void round_off(PaintedFace& face) const {
        for (PaintedFace::Corner& corner : face.corners) corner.normal = unit(corner.at - middle_);
    }

    // Light above, a deep green below. is_pale: the top of a park's tree
    Rgb8 colour(float down, bool is_pale) const {
        constexpr Rgb8 PALE = {150, 240, 96};
        constexpr float SHARE_OF_PALE = 0.34f;
        u32 next = 1;
        while (next + 1 < std::size(GREENS) && down > GREENS[next].down) next++;
        const Green &above = GREENS[next - 1], &below = GREENS[next];
        const Rgb8 green = between(above.colour, below.colour, std::clamp((down - above.down) / (below.down - above.down), 0.f, 1.f));
        return toned(is_pale ? between(green, PALE, SHARE_OF_PALE) : green, style_);
    }
    void add_greens(Painting& painting, bool is_pale) const {
        for (u32 i = 0; i + 1 < std::size(GREENS); i++) {
            const float above = GREENS[i].down, below = GREENS[i + 1].down;
            const Rgb8 upper = colour(above, is_pale), lower = colour(below, is_pale);
            painting.shapes.push_back({painted(0, above, upper), painted(1, above, upper), painted(1, below, lower), painted(0, below, lower)});
        }
    }
private:
    struct Green { float down; Rgb8 colour; };
    static constexpr Green GREENS[] = {{0, {140, 232, 122}}, {0.25f, {76, 196, 76}}, {0.6f, {28, 150, 44}}, {1, {8, 104, 34}}};
    MeshStyle style_;
    Vector middle_;
    float top_ = -1e9f, bottom_ = 1e9f;
};
constexpr float CROWN_DIMMEST = 0.72f;
constexpr Rgb8 CROWNS_LINE = {6, 64, 20};

void put_greens(PaintedFace& face, const Crown& crown, bool is_pale, Paintings& paintings) {
    face.painting = paintings.named({Paintings::CROWN, is_pale}, [&] {
        Painting painting;
        painting.enough_dots = 128;
        crown.add_greens(painting, is_pale);
        return painting;
    });
    for (PaintedFace::Corner& corner : face.corners) corner.on = {0.5f, crown.down(corner)};
}

// The paler petals at the top of a park tree's crown, one on each side
void put_petal(PaintedFace& face, const Crown& crown, Paintings& paintings) {
    static const Line EDGE = {{0, .36f}, {.2f, .22f}, {.8f, .22f}, {1, .36f}};
    static const Line PETAL = {{.2f, .2f}, {.16f, .42f}, {.18f, .6f}, {.27f, .79f}, {.4f, .93f}, {.5f, .97f}, {.6f, .93f}, {.73f, .79f}, {.82f, .6f}, {.84f, .42f}, {.8f, .2f}};
    const float above = crown.down(face.corners[1]), below = crown.down(face.corners[0]);
    const auto green = [&](float y, bool is_pale) { return crown.colour(above + (below - above) * y, is_pale); };
    const auto in_hundredths = [](float share) { return (u32)std::lround(share * 100); };
    face.painting = paintings.named({Paintings::TRIMMED, in_hundredths(above), in_hundredths(below)}, [&] {
        Painting painting;
        painting.shapes = {{painted(0, 0, green(0, false)), painted(1, 0, green(0, false)), painted(1, 1, green(1, false)), painted(0, 1, green(1, false))}};
        add_hanging(painting, EDGE, [&](float y) { return green(y, true); });
        PaintedShape petal;
        for (const OnPainting& point : PETAL) petal.push_back(painted(point.x, point.y, green(point.y, true)));
        painting.shapes.push_back(petal);
        return painting;
    });
    put_square(face);
}

bool is_cap(const MeshFace& face, const Texels& texels) { return face.corner_count == 3 && texels.high() < 8; }
bool is_petal(const MeshFace& face, const Texels& texels) {   // narrower above: not the crown's underside
    return is_upright(face) && texels.high() > 16 && std::abs(face.picture[0].x - face.picture[2].x) > std::abs(face.picture[1].x - face.picture[3].x) + 4;
}

// ---------------------------------------------------------------- what grows on a crown
// The game has apples, lemons and blue flowers in the crown's picture, in the same places of each square of 64 texels: there the
// port has a ball or a flower of its own
constexpr OnPainting BALLS[] = {{13.4f, 17.6f}, {44.2f, 30.6f}, {21.3f, 35.6f}, {51.2f, 48.4f}, {13.4f, 50.5f}};
struct Flower { OnPainting middle, petals[3]; };
constexpr Flower FLOWERS[] = {
    {{15.5f, 16.3f}, {{10, 13}, {19.5f, 13}, {14.3f, 21.5f}}}, {{46, 17.3f}, {{42, 14}, {50.5f, 14}, {45, 22}}},
    {{20, 33}, {{14, 32.7f}, {23, 27.7f}, {22, 38.3f}}}, {{42, 35.3f}, {{36.3f, 34.8f}, {45, 30}, {44, 40.5f}}},
    {{15.3f, 51.6f}, {{16, 46}, {10.5f, 55}, {19.7f, 55}}}, {{50.4f, 53.4f}, {{51, 47.8f}, {46.3f, 56.7f}, {55.5f, 56.7f}}}};

// A place on a crown where something grows, and what a texel is there: a way along the face for each side of the picture
struct Growth {
    u32 which;                                 // of BALLS or FLOWERS
    Vector at, across, down, outwards;
    float texel() const { return std::sqrt(length(cross(across, down))); }
};

// On a triangle of a face, by the corners' places in the picture. Nothing: that place is not on it
std::optional<Growth> growth_on(const Vector (&at)[3], const OnPainting (&on)[3], OnPainting place) {
    const float bx = on[1].x - on[0].x, by = on[1].y - on[0].y, cx = on[2].x - on[0].x, cy = on[2].y - on[0].y;
    const float area = bx * cy - by * cx;
    constexpr float SMALLEST = 40;             // the plain top has one row of the picture all over
    if (std::fabs(area) < SMALLEST) return {};
    const float x = place.x - on[0].x, y = place.y - on[0].y, to_b = (x * cy - y * cx) / area, to_c = (bx * y - by * x) / area;
    if (to_b < 0 || to_c < 0 || to_b + to_c > 1) return {};
    const Vector b = at[1] - at[0], c = at[2] - at[0];
    Growth growth = {};
    growth.at = at[0] + b * to_b + c * to_c;
    growth.across = (b * cy - c * by) * (1 / area);
    growth.down = (c * bx - b * cx) * (1 / area);
    return growth;
}

template <size_t COUNT, class Place> void add_growths(std::vector<Growth>& all, const PaintedFace& bare, const MeshFace& face, const Texels& texels, const Place (&places)[COUNT]) {
    constexpr int SQUARE = 64;
    for (u32 first = 0; first + 2 < face.corner_count; first++) {
        Vector at[3];
        OnPainting on[3];
        for (u32 i = 0; i < 3; i++) {
            at[i] = bare.corners[first + i].at;
            on[i] = {(float)(face.picture[first + i].x - texels.left / SQUARE * SQUARE), (float)(face.picture[first + i].y - texels.top / SQUARE * SQUARE)};
        }
        for (u32 which = 0; which < COUNT; which++) {
            OnPainting place;
            if constexpr (std::is_same_v<Place, Flower>) place = places[which].middle; else place = places[which];
            std::optional<Growth> growth = growth_on(at, on, place);
            if (!growth) continue;
            const bool is_there = std::any_of(all.begin(), all.end(), [&](const Growth& one) { return one.which == which && length(one.at - growth->at) < 1; });
            if (is_there) continue;            // it is on the edge of two faces
            growth->which = which;
            growth->outwards = unit(bare.corners[0].normal + bare.corners[1].normal + bare.corners[2].normal);
            all.push_back(*growth);
        }
    }
}

// All of a tree's are of one size: the picture is stretched more on some faces than on others
float usual_texel(const std::vector<Growth>& all) {
    std::vector<float> sizes;
    for (const Growth& one : all) sizes.push_back(one.texel());
    std::nth_element(sizes.begin(), sizes.begin() + (std::ptrdiff_t)sizes.size() / 2, sizes.end());
    return sizes[sizes.size() / 2];
}

// An apple or a lemon: eight sides, flat above and below
void add_ball(std::vector<PaintedFace>& faces, Vector middle, float radius, u32 painting) {
    constexpr u32 SIDES = 8, RINGS = 4;
    struct Ring { float wide, down; };
    constexpr Ring SHAPE[RINGS] = {{0.38f, -0.92f}, {0.92f, -0.4f}, {0.92f, 0.4f}, {0.38f, 0.92f}};
    constexpr float DIMMEST = 0.68f;
    const float turn = 2 * std::acos(-1.f) / SIDES;
    const auto place = [&](u32 ring, u32 side) {
        const float angle = turn * ((float)(side % SIDES) + 0.5f);
        return Vector{SHAPE[ring].wide * std::cos(angle), SHAPE[ring].down, SHAPE[ring].wide * std::sin(angle)};
    };
    const auto add = [&](const std::vector<Vector>& corners) {
        Vector outwards = {};
        for (const Vector& corner : corners) outwards = outwards + corner;
        PaintedFace face;
        for (const Vector& corner : corners) face.corners.push_back({middle + corner * radius, unit(outwards), {0.5f, 0.5f}});
        face.painting = painting;
        face.dimmest = DIMMEST;
        faces.push_back(face);
    };
    for (u32 side = 0; side < SIDES; side++) {
        for (u32 ring = 0; ring + 1 < RINGS; ring++) add({place(ring, side), place(ring, side + 1), place(ring + 1, side), place(ring + 1, side + 1)});
        add({{0, SHAPE[0].down, 0}, place(0, side + 1), place(0, side)});
        add({{0, SHAPE[RINGS - 1].down, 0}, place(RINGS - 1, side), place(RINGS - 1, side + 1)});
    }
}

// Three round petals and a yellow middle, each half in the light, with a black line around them
Painting painting_of(const Flower& flower) {
    constexpr Rgb8 INK = {13, 13, 14}, BLUE = {58, 124, 220}, SKY = {92, 176, 250}, AMBER = {246, 164, 0}, SUN = {252, 220, 24};
    constexpr float PETAL = 3.8f, HEART = 3.1f, LINE = 0.95f;   // how wide they are, in texels
    constexpr float CLOSER = 0.92f;            // the petals are to the middle than in the picture: the line takes room
    constexpr u32 SIDES = 8;
    Painting painting;
    const auto add_disc = [&](OnPainting middle, float radius, Rgb8 dark, Rgb8 light) {
        const float turn = 2 * std::acos(-1.f) / SIDES;
        const auto rim = [&](u32 side) {
            const float angle = turn * ((float)side + 0.5f);
            return OnPainting{radius * std::cos(angle), radius * std::sin(angle)};
        };
        for (u32 side = 0; side < SIDES; side++) {
            const OnPainting a = rim(side), b = rim(side + 1);
            const Rgb8 colour = a.x + b.x + 2 * (a.y + b.y) < 0 ? light : dark;
            painting.shapes.push_back({painted(middle.x, middle.y, colour), painted(middle.x + a.x, middle.y + a.y, colour), painted(middle.x + b.x, middle.y + b.y, colour)});
        }
    };
    OnPainting petals[3];
    for (u32 i = 0; i < 3; i++) petals[i] = {(flower.petals[i].x - flower.middle.x) * CLOSER, (flower.petals[i].y - flower.middle.y) * CLOSER};
    for (const OnPainting& petal : petals) add_disc(petal, PETAL + LINE, INK, INK);
    for (const OnPainting& petal : petals) add_disc(petal, PETAL, BLUE, SKY);
    add_disc({0, 0}, HEART + LINE, INK, INK);
    add_disc({0, 0}, HEART, AMBER, SUN);
    return painting;
}

void add_flower(std::vector<PaintedFace>& faces, const Growth& growth, Paintings& paintings) {
    constexpr float REACH = 13;                // texels from its middle to the edge of the square it is painted on
    constexpr float OFF_THE_LEAVES = 1;        // texels
    PaintedFace face;
    for (const OnPainting on : {OnPainting{-REACH, -REACH}, OnPainting{REACH, -REACH}, OnPainting{-REACH, REACH}, OnPainting{REACH, REACH}})
        face.corners.push_back({growth.at + growth.across * on.x + growth.down * on.y + growth.outwards * (OFF_THE_LEAVES * growth.texel()), growth.outwards, on});
    const bool is_mirrored = dot(cross(growth.down, growth.across), growth.outwards) < 0;   // the picture, on this side of the crown
    if (is_mirrored) {
        std::swap(face.corners[0], face.corners[1]);
        std::swap(face.corners[2], face.corners[3]);
    }
    face.painting = paintings.named({Paintings::FLOWER, growth.which}, [&] { return painting_of(FLOWERS[growth.which]); });
    face.dimmest = CROWN_DIMMEST;
    face.is_outlined = false;                  // it has its own
    faces.push_back(face);
}

void add_what_grows(std::vector<PaintedFace>& faces, const std::vector<Growth>& growths, const MeshStyle& style, Paintings& paintings) {
    if (growths.empty()) return;
    if (style.on_crown == ON_CROWN_FLOWERS) {
        for (const Growth& growth : growths) add_flower(faces, growth, paintings);
        return;
    }
    constexpr Rgb8 APPLE = {222, 62, 32}, LEMON = {247, 220, 0};
    constexpr float RADIUS = 6.3f;             // texels
    const u32 painting = paintings.plain(packed(toned(style.on_crown == ON_CROWN_APPLES ? APPLE : LEMON, style)));
    const float radius = RADIUS * usual_texel(growths);
    constexpr float OUT_OF_THE_LEAVES = 0.85f; // of its radius: it hangs there, and its black line goes all around it
    for (const Growth& growth : growths) add_ball(faces, growth.at + growth.outwards * (radius * OUT_OF_THE_LEAVES), radius, painting);
}

} // namespace

// ----------------------------------------------------------------
std::vector<PaintedFace> faces_of_plant(const Mesh& mesh, const Look& look, const MeshStyle& style, Paintings& paintings) {
    const Crown crown(mesh, style);
    std::vector<PaintedFace> faces;
    std::vector<Growth> growths;
    for (const MeshFace& face : mesh.faces) {
        PaintedFace one = bare_face(mesh, face);
        const Texels texels(face);
        if (!face.has_picture) {               // a brown rock: its model says its colour
            one.painting = paintings.plain(packed(own_colour(look, style)));
        } else if (style.plain == LOOK_CROWN) {
            const bool has_petals = style.on_crown == ON_CROWN_CAP;
            one.dimmest = CROWN_DIMMEST;
            one.line = CROWNS_LINE;
            crown.round_off(one);
            if (has_petals && is_petal(face, texels)) put_petal(one, crown, paintings);
            else put_greens(one, crown, has_petals && is_cap(face, texels), paintings);
            if (style.on_crown == ON_CROWN_FLOWERS) add_growths(growths, one, face, texels, FLOWERS);
            else if (style.on_crown == ON_CROWN_APPLES || style.on_crown == ON_CROWN_LEMONS) add_growths(growths, one, face, texels, BALLS);
        } else if (style.plain == LOOK_SNOW_ROCK && is_upright(face) && texels.high() > 24) {
            put_snow(one, style, paintings);
            one.dimmest = STONE.dimmest;
        } else {
            const Plain plain = plain_of(style, texels);
            const Rgb8 colour = toned(plain.colour, style);
            one.dimmest = plain.dimmest;
            if (style.plain == LOOK_STUMP && texels.high() > 8) put_burnt(one, face, texels, colour, paintings);
            else one.painting = paintings.plain(packed(colour));
        }
        faces.push_back(std::move(one));
    }
    add_what_grows(faces, growths, style, paintings);
    return faces;
}

} // namespace scene
