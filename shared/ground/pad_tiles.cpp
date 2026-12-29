// pad_tiles.cpp - see pad_tiles.h
#include "pad_tiles.h"

namespace ground {
namespace {

struct Known { uint64_t hash; PadTile tile; };
constexpr PadPart CORNER = PadPart::CORNER, SIDE = PadPart::SIDE, MIDDLE = PadPart::MIDDLE;
constexpr Known KNOWN[] = {                    // the level editor's: its tools/tb_padart.py, _big_cells()
    {0x0568391288E45F75ull, {MIDDLE, false}},
    {0x206EC2A2D68889CDull, {SIDE, true}},
    {0x2D7F2932F7693AA9ull, {SIDE, true}},
    {0x434AF6EA07877A45ull, {MIDDLE, false}},
    {0x4A86994D01183770ull, {CORNER, false}},
    {0x4C8277A096E0F869ull, {SIDE, false}},
    {0x4EBBDE60242F061Bull, {CORNER, true}},
    {0x5773945C4FE339B8ull, {CORNER, true}},
    {0x78A3681602A24E55ull, {MIDDLE, true}},
    {0x82EA265A222A5389ull, {SIDE, true}},
    {0xAF4804532CC886C5ull, {MIDDLE, true}},
    {0xD0E42886B895ADB2ull, {CORNER, true}},
    {0xD87794299CF45635ull, {SIDE, false}},
    {0xE5BBD3DFD754E235ull, {MIDDLE, true}},
    {0xFDFFE6A5138605DEull, {CORNER, false}},
};

} // namespace

PadTile pad_tile(uint64_t hash) {
    for (const Known& known : KNOWN) if (known.hash == hash) return known.tile;
    return {PadPart::NONE, false};
}

} // namespace ground
