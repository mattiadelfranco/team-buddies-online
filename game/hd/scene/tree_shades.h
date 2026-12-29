// tree_shades.h - the shades of the trees on the painted ground (tree_shades.cpp)
#pragma once
#include "game/console/psx.h"

void note_tree(u32 object);      // a piece of the scenery is in view: if it is a tree, its shade is as the tree is now
void paint_tree_shades();        // the ground of this map is ready: the shades noted go onto it
