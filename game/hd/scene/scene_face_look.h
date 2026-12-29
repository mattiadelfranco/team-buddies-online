// scene_face_look.h - what is painted on each face of a mesh in the port's look (scene_mesh_look.h): which paintings it takes, and
// where the corners of the faces are in them.
#pragma once
#include "game/hd/models/hd_textured.h"
#include "game/hd/models/picture_sheet.h"
#include "scene_mesh_look.h"
#include <map>

namespace scene {

using Rgb8 = std::array<u8, 3>;

struct OnPainting { float x, y; };

// A face as it is drawn. Its corners are places, not numbers of the mesh's: some faces are none of the disc's
struct PaintedFace {
    struct Corner {
        std::array<float, 3> at, normal;       // in the part's own axes; the normal is 1 long
        OnPainting on;
    };
    std::vector<Corner> corners;               // 3 or 4, as MeshFace's. Seen from the side that (c - a) x (b - a) points to
    u32 painting = 0;                          // of FaceLooks
    float dimmest = 0.62f;                     // how light it is where it is turned away from the light
    bool is_outlined = true;
    Rgb8 line = HD_BLACK_LINE;                 // around it, where it is
};

// The paintings that the faces of one mesh take. A painting is named by what is on it, so that faces share it
class Paintings {
public:
    // What tells one from another: what kind it is, and numbers with their meaning for that kind
    using Name = std::array<u32, 6>;
    enum Kind : u32 { PLAIN, DRAWN, OF_GAME, CROWN, BURNT, TRIMMED, FLOWER };

    u32 plain(u32 rgb);                        // of one colour, 0xRRGGBB
    // `make` is asked for it when there is none of that name yet
    template <class Make> u32 named(const Name& name, const Make& make) {
        const auto [found, is_new] = numbers_.insert({name, (u32)all_.size()});
        if (is_new) all_.push_back({make(), 0, false});
        return found->second;
    }
    // A face shows this much of it, and so large in the game's units: the painting has to have all that its faces show
    void shown(PaintedFace& face);
    // Paints them all on one sheet; `place` then says where on it a corner's point is, 0 to 1
    std::shared_ptr<HdPicture> paint();
    std::array<float, 2> place(u32 painting, OnPainting on) const { return sheet_.place_of(painting, on.x, on.y); }
private:
    struct One { Painting painting; float dots_per_unit; bool is_shown; };
    std::map<Name, u32> numbers_;
    std::vector<One> all_;
    PictureSheet sheet_;
};

Rgb8 toned(Rgb8 colour, const MeshStyle& style);
Rgb8 own_colour(const Look& look, const MeshStyle& style);   // of the faces without a picture
// A picture as large as that, in units of the painting's own, in the light that the faces have
Painting painting_of_picture(std::shared_ptr<HdPicture> picture, float width, float height, const MeshStyle& style);
inline u32 packed(Rgb8 colour) { return (u32)colour[0] << 16 | (u32)colour[1] << 8 | colour[2]; }
inline HdPoint painted(float x, float y, Rgb8 colour) { return {x, y, colour[0], colour[1], colour[2]}; }

bool level_has_pictures_for(const Mesh& mesh, const Look& look);   // of its own (texpack.h): they are shown, not the port's

// The faces of a mesh, each with what is on it
std::vector<PaintedFace> faces_as_drawn(const Mesh& mesh, const Look& look, const MeshStyle& style, Paintings& paintings);
// The same for one of the looks in plain colours (scene_plants.cpp), with what grows on it
std::vector<PaintedFace> faces_of_plant(const Mesh& mesh, const Look& look, const MeshStyle& style, Paintings& paintings);
// A face with its corners where the mesh has them, in one light all over, and nothing on it yet
PaintedFace bare_face(const Mesh& mesh, const MeshFace& face);

}
