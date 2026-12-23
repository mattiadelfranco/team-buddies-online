// hd_world.h - trial of the HD look (TB_HD): ground drawn as shapes, ink around the models (hd_source.cpp, hd_ground.cpp)
#pragma once
#include "psx.h"
#include <vector>

bool hd_on();          // TB_HD names a folder
float hd_ink();        // the ink's width around models, in lines of a 240 line picture (TB_HD_INK), 0 = none

// hd_source.cpp: what the game's drawing routines were drawing when they wrote the packet at addr
void hd_src_list(u32 first);   // sched.cpp: a list goes to the GPU, before its first packet
struct HdCamera { bool known = false; float x = 0, z = 0, m[3][4] = {}; }; // rows: x * w, y * w, w; columns: x and z from here, height, 1
struct HdPacket { int tile, order; int obj; const HdCamera* cam; bool tree = false; float w = 0, unit = 0; }; // ground square 0..4095 and the order of its corners, -1; model number, 0; the view's camera, null: not known; a model's middle distance and what one square adds to it, 0: not known
HdPacket hd_src_packet(u32 addr);
struct HdLeftOut { int tile, order; };
const std::vector<HdLeftOut>& hd_src_left_out(u32 addr); // triangles to draw before this packet: rounded, they may be in sight
enum { TREE_NONE, TREE_CROWN, TREE_TRUNK };
int hd_tree_face(int n, const u8 (*uv)[2], int light, u8 (&rgb)[3]); // a tree's face in one colour; TREE_NONE: it keeps its picture
bool hd_src_ink_due(int obj);  // true once per model and list
bool hd_src_held(u32 addr);    // this packet is drawn later: with those of hd_src_after() of another one
const std::vector<u32>& hd_src_after(u32 addr);
const std::vector<u32>& hd_src_model(int obj); // that model's packets, in the order they are drawn
extern const u8 k_hd_corners[8][4];            // per order: the corner of the square of each vertex (bit 0 x + 1, bit 1 z + 1)

// hd_ground.cpp: the shapes of one triangle of a square, by its corners as above; positions within the square, 0..1,
// and how far above the game's own triangle (in squares: the edges are rounded)
struct HdPoint { float x, z, up; u8 r, g, b; };
struct HdShape { u16 first, n; u8 lift; };     // a convex polygon: points first .. first + n - 1; drawn over those of a lower lift
struct HdPiece { std::vector<HdPoint> pts; std::vector<HdShape> shapes; bool made = false; };
bool hd_ground_ready(u32 tiles, u32 vertices); // the painted plan is this map's (the game's tables in RAM)
bool hd_ground_has(int tile);                  // false: the game's own picture stays (pads)
bool hd_ground_other_cut(int tile);             // cut from x + 1, z to x, z + 1
float hd_ground_height(int x, int z);           // of a corner, in squares
const HdPiece& hd_ground_piece(int tile, int a, int b, int c);
