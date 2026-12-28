// hd_textured.h - the HD look's models with a picture on them: any number of faces, in no particular order. The graphics card's
// depth buffer sorts them, so without one such a model is not drawn (Renderer::hd_textured) and something else stands in its place.
//
// A model is a record of bytes, which tools/hd_textured_obj.py makes; docs/TBWEAPONS_FORMAT.md describes it. It may come from
// another player's PC, with that player's weapon set: hd_textured_read() trusts nothing in it.
#pragma once
#include "hd_kept.h"
#include <string>

// The picture on a solid (HdSolid::picture), as the graphics card takes it
struct HdPicture {
    int w = 0, h = 0;
    std::vector<u32> rgba;   // from the top left; see-through where its opacity is under half
    bool repeats = false;    // it goes on beyond its edges; else its edge does
};

// Makes `solid` of a record: its outline first (HdSolid::outline), then its faces. false: it is not one, `why` says what is wrong
bool hd_textured_read(const std::vector<u8>& record, HdSolid& solid, std::string& why);
// What is drawn of such a solid, whole, as it is `seen`: its outline, if it has a line to show, and its faces
void hd_textured_show(const HdSolid& solid, const HdBodySeen& seen, HdShown& out);
