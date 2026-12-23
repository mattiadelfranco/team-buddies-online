// hd_world.h - trial of the HD look (TB_HD): ground drawn as shapes, ink around the models (hd_source.cpp, hd_ground.cpp)
#pragma once
#include "psx.h"
#include <vector>

bool hd_on();          // TB_HD names a folder
float hd_ink();        // the ink's width around models, in lines of a 240 line picture (TB_HD_INK), 0 = none

// hd_source.cpp: what the game's drawing routines were drawing when they wrote the packet at addr
void hd_src_list(u32 first);   // sched.cpp: a list goes to the GPU, before its first packet
struct HdCamera { bool known = false; double x = 0, z = 0, m[3][4] = {}; }; // rows: x * w, y * w, w; columns: x and z from here, height, 1
struct HdPacket { int tile, order; int obj; bool tree = false; const HdCamera* cam = nullptr; int model = -1; int ink = 0; bool pad = false; enum Turn : u8 { NONE, WHOLE, FAR_SIDE, NEAR_SIDE } turn = NONE; }; // ground square 0..4095 and the order of its corners, -1; model number, 0; the view's camera
bool hd_src_place(const HdPacket& h, int k, double (&at)[3]); // where the camera sees that corner of the square: x, y, w
HdPacket hd_src_packet(u32 addr);
enum { TREE_NONE, TREE_CROWN, TREE_TRUNK };
void hd_crown(float x, float y, u8 (&rgb)[3]); // a crown's colour at a point of its box on the screen
int hd_tree_face(int n, const u8 (*uv)[2], int light, u8 (&rgb)[3]); // a tree's face in one colour; TREE_NONE: it keeps its picture
bool hd_src_ink_due(int obj);  // true once per model and list
bool hd_src_held(u32 addr);    // this packet is drawn later: with those of hd_src_after() of another one
const std::vector<u32>& hd_src_after(u32 addr);
const std::vector<u32>& hd_src_model(int obj); // that model's packets, in the order they are drawn
extern const u8 k_hd_corners[8][4];            // per order: the corner of the square of each vertex (bit 0 x + 1, bit 1 z + 1)

// hd_model.cpp: the models drawn as round shapes of the port's own; all of one at its last (nearest) packet
void hd_model_open(u32 model, u32 clut, u32 page, u32 col, u32 pos); // its faces are written from here on...
void hd_model_close(u32 pos);                                        // ...to here
void hd_model_list();          // a list goes out
int hd_model_of(u32 addr);     // the model this packet is a face of, -1
enum class HdArm { NO, AMID, BELT, LAST, STUCK }; // when it is drawn: in the middle of the game's faces, in two halves around a body, after them all (a turret's body), as one with the body before it (its barrel)
HdArm hd_model_arm(int which); // ... is one of hd_arms.cpp's
struct HdLimb { u32 lo, hi; double up; bool seated; }; // a part of any model: its packets; its height in a turret; the trunk of a buddy sitting there
std::vector<HdLimb> hd_model_limbs(int turret);
bool hd_model_joined(int which); // a barrel: it is drawn with its body, which is `which` - 1
void hd_model_sent();
const std::vector<HdVertex>& hd_model_draw(int which, float line_w, int view, HdPacket::Turn turn = HdPacket::WHOLE); // triangles on the screen, and a line around it

// hd_arms.cpp: weapons and other things as the port's own drawings (TB_HD_ARMS names their file)
struct HdArmView { const double (&m)[3][3], (&at)[3]; float ox, oy, h, wide; double eye[3]; float light[3]; float ink; bool flash; HdPacket::Turn turn; float team[2][3]; };
HdArm hd_arm_when(int which);
int hd_arm_of(u32 hash, u32 mesh);           // the drawing for this mesh of the game's, -1
// stuck: another one's triangles as this gave them; they are cut where they go through this one, and each piece drawn at its place
bool hd_arm_draw(int which, const HdArmView& view, std::vector<HdVertex>& out, const std::vector<HdVertex>* stuck = nullptr);
void hd_arm_under(int which, const HdArmView& view, std::vector<HdVertex>& tris, std::vector<HdVertex>& under); // those under a turret's body go there
bool hd_arm_hood(int which, const HdArmView& view, std::vector<HdVertex>& tris); // only what is in front of who sits in it stays; false: from there it hides nothing of them
double hd_arm_up(int which, const double (&at)[3]);

// hd_ground.cpp: the shapes of one triangle of a square, by its corners as above; positions within the square, 0..1
struct HdPoint { float x, z; u8 r, g, b; };
struct HdShape { u16 first, n; };              // a convex polygon: points first .. first + n - 1
struct HdPiece { std::vector<HdPoint> pts; std::vector<HdShape> shapes; bool made = false, stale = false; };
bool hd_ground_ready(u32 tiles, u32 vertices); // the painted plan is this map's (the game's tables in RAM)
bool hd_ground_has(int tile);                  // false: the game's own picture stays (pads)
void hd_ground_tree(float x, float z, bool stands); // a tree seen there: it has a shadow while it stands
const HdPiece& hd_ground_piece(int tile, int a, int b, int c);

// hd_model.cpp: flat faces with the port's own pictures: crates, pads, bases. GpuDrawState::hd_tile = HD_PICTURE + number,
// the vertices' u, v = the game's within the picture
const int HD_PICTURE = 8192;
int hd_picture_of(u32 page, u32 clut, int u0, int v0, int u1, int v1, bool pad, float lx = 0, float ly = 0); // lx, ly: towards the light in a pad's picture
const HdPiece& hd_picture_piece(int n, const int (&uv)[3][2]);
void hd_model_camera(const HdCamera& c);                   // the view drawn from here on
float hd_picture_light(const HdVertex (&q)[3], int game);  // on a face by three of its corners; the game's light when they do not tell
bool hd_model_glow(float x, float y, float size);
const std::vector<HdVertex>& hd_model_shade(const HdVertex (&q)[4]);
std::vector<int> hd_model_over(const HdVertex (&q)[4], int view);
void hd_ground_glow(float& x, float& z); // hd_ground.cpp: towards the light on borders
