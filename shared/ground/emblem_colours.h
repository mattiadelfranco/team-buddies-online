// emblem_colours.h - the colours that the drawing of an emblem (tile_look.h) takes from the game's picture of it.
#pragma once
#include "colours.h"
#include <array>
#include <vector>

namespace ground {

struct Emblem;
struct Tile;

int half_ground(const Emblem& e);              // at these corners of its picture (bit 0 the first) is what the ground there is; 0: nowhere
int ground_corner(const Emblem& e);            // the one of these that is nothing else

struct EmblemColours {
    std::array<Rgb, 7> part = {};              // of its parts, in the order of PARTS (emblem_colours.cpp)
    std::array<Rgb, 5> lamp = {};              // of a lamp's rings of light, from the outermost inwards
    Rgb stone = {}, side = {}, dent = {}, joint = {};   // of a wall of cut stone: its face, its side and its dents in the shade, what is between two
    std::array<Rgb, 3> bricks = {};            // of a wall of coloured bricks: yellow, pale, grey
    bool on_cobbles = false;                   // the ground beside it is not of one colour: the mean of its stones
    Rgb cobbles = {};
    bool on_white = false;                     // a station's floor lies beside it
};

EmblemColours emblem_colours(const Emblem& e, const Tile& tile);
std::vector<Rgb*> colours_used(const Emblem& e, EmblemColours& colours);     // those that this one has

} // namespace ground
