// hd_scene.h - the HD models a level brings with it (the hd/ folder of a .tbmap, docs/TBMAP_FORMAT.md): some stand in place of
// one of the level's own objects, some only decorate. They change what is seen and nothing else: the game does not know of them,
// so a thing is walked into as the original it hides, and a decoration not at all.
//
// They need the graphics card's depth buffer (Renderer::hd_textured). Without it the level's own objects are drawn.
#pragma once
#include "game/hd/ground/hd_world.h"

// The picked level's files of that folder, by their name in it. None: the level has none, or no level is picked
void hd_scene_level(const std::vector<std::pair<std::string, std::vector<u8>>>& files, const std::string& level);
// If the level has a model for the object of that name, and it can be drawn: where it stands.
// object: the game's record, which says where and how it is turned
bool hd_scene_instead(const char* name, u32 object, HdStanding& standing);
// All models of one view: those in place of its objects, which the view knows, and the decorations
void hd_scene_draw(const HdView& view, float ox, float oy, const GpuDrawState& st);
// The decorations that shade the ground, as the trees do: found(x, z, size), in squares; size: 1 as a tree's
void hd_scene_shades(const std::function<void(float x, float z, float size)>& found);
