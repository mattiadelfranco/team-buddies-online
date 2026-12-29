// hd_pad_cells.cpp - the pads of 3 x 3 crates, known by their pictures. A file of its own because the ground (hd_land.cpp) and the
// things (hd_model.cpp) both ask, and the level editor builds each without the other.
#include "hd_tiles.h"
#include "hd_world.h"

namespace {
// the pictures such a pad is made of (the level editor's: tools/tb_padart.py, _big_cells()), by what they show: the pad's corner,
// a side's middle, its middle; the lamps off or lit
struct PadCell { u64 hash; u8 part; bool lit; };
const PadCell PAD_CELLS[] = {
    {0x0568391288E45F75ull, 2, false}, // middle
    {0x206EC2A2D68889CDull, 1, true}, // side
    {0x2D7F2932F7693AA9ull, 1, true}, // side
    {0x434AF6EA07877A45ull, 2, false}, // middle
    {0x4A86994D01183770ull, 0, false}, // corner
    {0x4C8277A096E0F869ull, 1, false}, // side
    {0x4EBBDE60242F061Bull, 0, true}, // corner
    {0x5773945C4FE339B8ull, 0, true}, // corner
    {0x78A3681602A24E55ull, 2, true}, // middle
    {0x82EA265A222A5389ull, 1, true}, // side
    {0xAF4804532CC886C5ull, 2, true}, // middle
    {0xD0E42886B895ADB2ull, 0, true}, // corner
    {0xD87794299CF45635ull, 1, false}, // side
    {0xE5BBD3DFD754E235ull, 2, true}, // middle
    {0xFDFFE6A5138605DEull, 0, false}, // corner
};
const PadCell* pad_cell(u64 hash) { for (const PadCell& c : PAD_CELLS) if (c.hash == hash) return &c; return nullptr; }
} // namespace

bool hd_pad_cell(u64 hash) { return pad_cell(hash) != nullptr; }

int hd_pad_part(const HdTile& tile, bool& lit) {
    const PadCell* const c = pad_cell(hd_tile_hash(tile));
    if (c) lit = c->lit;
    return c ? c->part : -1;
}
