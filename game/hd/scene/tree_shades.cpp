// tree_shades.cpp - the trees of the map and how large a shade each has on the painted ground (hd_ground_tree)
#include "tree_shades.h"
#include "game/battle/memory/battle_storage.h"
#include "game/hd/ground/hd_world.h"
#include "game/hd/models/hd_scene.h"
#include <cstring>
#include <unordered_map>

namespace {

struct Tree { float x, z, size; };           // where, in squares, and how large its shade is
std::unordered_map<u32, Tree> s_trees;       // those known so far, by object

// An object of the scenery has its own address at +116, its model at the start of what +100 points to; 0: it is not one
u32 model_of(u32 object) {
    if ((mem_read32(object + 116) ^ object) & 0x1FFFFFFF) return 0;
    const u32 entry = mem_read32(object + 100);
    if (!hd_in_ram(entry)) return 0;
    const u32 model = mem_read32(entry);
    return hd_in_ram(model) && mem_read32(model + 32) >> 24 == 0x80 ? model : 0;
}
using ModelName = char[33];
void name_of(u32 model, ModelName& name) {
    for (u32 k = 0; k < 32; k++) name[k] = (char)mem_read8(model + k);
    name[32] = 0;
}

// How large the shade is that a tree has on the ground, 0: it is no tree with a round crown. One that burns down keeps its model
// and turns from type 3 into type 1
float shade_of(u32 object) {
    constexpr float WHOLE = 1, STUMPS = 0.45f;
    constexpr u32 TYPE = 120, STANDS = 3;
    const u32 model = model_of(object);
    if (!model) return 0;
    ModelName name;
    name_of(model, name);
    const auto begins = [&](const char* with) { return !strncmp(name, with, strlen(with)); };
    if (!begins("INF_TREE_") && !begins("FRN_TREELONG_") && !begins("FRN_TREE_ROUND")) return 0;
    return mem_read32(object + TYPE) == STANDS ? WHOLE : STUMPS;
}

Tree tree_of(u32 object, float size) {
    return {hd_mid() + (s16)mem_read16(object + 8) / 512.f, hd_mid() + (s16)mem_read16(object + 12) / 512.f, size};
}

} // namespace

// A tree that burns down while it is seen gets a smaller shade, and one that is gone has none
void note_tree(u32 object) {
    if (const float size = shade_of(object); size > 0) s_trees[object] = tree_of(object, size);
    else if (const auto known = s_trees.find(object); known != s_trees.end()) known->second.size = 0;
}

void paint_tree_shades() {
    for (auto tree = s_trees.begin(); tree != s_trees.end();) {
        hd_ground_tree(tree->second.x, tree->second.z, tree->second.size);
        tree = tree->second.size > 0 ? std::next(tree) : s_trees.erase(tree);
    }
}

// A shade that waits for its tree to come into view arrives in pieces: all of a new map's trees are looked for at once, by
// the address of its own that every object of the scenery holds. What the game has not in use is passed over, and so is one
// that the map before had at the same address and place: it may be what is left of it.
void hd_find_trees(const std::function<void(float, float, float)>& found) {
    const auto before = std::move(s_trees);
    s_trees.clear();
    const battle_storage::Space unused = battle_storage::free_space();
    int n = 0, left = 0;
    for (u32 at = 0x10000; at < (PORT_RAM & RAM_MASK) - 256; at += 4) {
        if (at >= unused.from && at < unused.to) at = unused.to;
        const u32 own = mem_read32(0x80000000u | (at + 116));
        if ((own & 0x1FFFFFFF) != at) continue;
        const u32 object = 0x80000000u | at;
        const float size = shade_of(object);
        if (size == 0) continue;
        const Tree t = tree_of(object, size);
        if (t.x <= 0 || t.z <= 0 || t.x >= hd_side() || t.z >= hd_side()) continue;
        if (const auto b = before.find(object); b != before.end() && b->second.x == t.x && b->second.z == t.z) { left++; continue; }
        s_trees[object] = t;
        found(t.x, t.z, t.size);
        n++;
    }
    hd_scene_shades(found);
    plog("hd: %d trees on this map, %d passed over\n", n, left);
}
