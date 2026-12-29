// hd_textured.h - the HD look's models with a picture on them: any number of faces, in no particular order. The graphics card's
// depth buffer sorts them, so without one such a model is not drawn (Renderer::hd_textured) and something else stands in its place.
//
// A model is a record of bytes, which tools/hd_textured_obj.py makes; docs/TBWEAPONS_FORMAT.md describes it. It may come from
// another player's PC, with that player's weapon set: hd_textured_read() trusts nothing in it.
#pragma once
#include "hd_kept.h"
#include "hd_simpler.h"
#include <array>
#include <string>

// The picture on a solid (HdSolid::picture), as the graphics card takes it
struct HdPicture {
    int w = 0, h = 0;
    std::vector<u32> rgba;   // from the top left; see-through where its opacity is under half
    bool repeats = false;    // it goes on beyond its edges; else its edge does
};

// What triangles that are worked out on the processor (HdVertex) show of a picture, for Renderer::hd_pictured
struct HdPictured {
    struct Place { float across, down; };    // in the picture: 0 to 1 from its left and from its top
    std::shared_ptr<const HdPicture> picture;
    std::vector<Place> corners;              // one for each of theirs
};

// Makes `solid` of a record: its outline first (HdSolid::outline), then its faces. false: it is not one, `why` says what is wrong
bool hd_textured_read(const std::vector<u8>& record, HdSolid& solid, std::string& why);
// Puts a line around a solid that has no faces yet: its far side, grown. corners: three for each of its triangles, which go
// around as HdSolid::one_sided says. Can be asked again, for another part of it with a line of another colour
constexpr std::array<u8, 3> HD_BLACK_LINE = {14, 13, 13};
void hd_textured_outline(HdSolid& solid, const std::vector<std::array<float, 3>>& corners, const std::array<u8, 3>& colour = HD_BLACK_LINE);
// Gives such a solid, which has none yet, the simpler versions made from its faces: from its corners in `order` behind HdSolid::outline
void hd_textured_add(HdSolid& solid, const std::vector<HdSimpler>& simpler);
// What it takes of the graphics card's memory: its picture, with the smaller ones the card makes of it, and all else
u64 hd_textured_picture_bytes(const HdSolid& solid);
u64 hd_textured_shape_bytes(const HdSolid& solid);
// To take less: its picture at half its width and height; no longer its first `versions`, but always the last one
void hd_textured_halve_picture(HdSolid& solid);
void hd_textured_drop(HdSolid& solid, size_t versions);
// What is drawn of such a solid as it is `seen`: its outline, if it has a line to show, and its faces. Of its versions the
// simplest that shows no difference there.
void hd_textured_show(const HdSolid& solid, const HdBodySeen& seen, HdShown& out);
