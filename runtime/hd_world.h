// hd_world.h - trial of the HD look (TB_HD): ground drawn as shapes, ink around the models (hd_source.cpp, hd_ground.cpp)
#pragma once
#include "psx.h"
#include "hd_squares.h"
#include "scene_camera.h"
#include "scene_drawing.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// the loaded map's side in squares (64 on the game's own maps; hd_on() lets only square maps through) and its middle
inline int hd_side() { return (int)MAP_W; }
inline int hd_mid() { return (int)MAP_W / 2; }
// That is where a record of the game can lie: past its kernel, a whole word. A big custom level's lie above the PlayStation's 2 MB
inline bool hd_in_ram(u32 at) { return (at & 0x7FFFFFFF) >= 0x10000 && (at & 0x7FFFFFFF) < RAM_BYTES - 64 && !(at & 3); } // the game keeps some without the top bit
bool hd_on();          // the HD look is on, and this map can take it (hd_source.cpp)
std::string hd_file(const char* name); // where one of its files is
float hd_ink();        // the ink's width around models, in lines of a 240 line picture (TB_HD_INK), 0 = none

// hd_source.cpp: what the game's drawing routines were drawing when they wrote the packet at addr
void hd_src_list(u32 first);   // sched.cpp: a list goes to the GPU, before its first packet
struct HdView;                 // below: a view's camera
struct HdPacket { int tile, order; int obj; int look = 0; const HdView* cam = nullptr; int model = -1; int ink = 0; bool strip = false; enum Turn : u8 { NONE, WHOLE, FAR_SIDE, NEAR_SIDE, NEAR_OPEN, COLLAR, BED, APRON, MOUND } turn = NONE; bool fx = false, veil = false; }; // a square of the ground with a picture of its own (a pad) and the order of its corners, -1; model number, 0; the view's camera
bool hd_src_place(const HdPacket& h, int k, double (&at)[3]); // where the camera sees that corner of the pad: x, y, w
HdPacket hd_src_packet(u32 addr);
int hd_src_views();           // views drawn so far, the one being drawn among them
int hd_src_views_of_a_frame(); // a view has the number it had a frame before and these
std::string hd_src_name(u32 object); // of the model it has, or its sort and kind
const std::vector<struct HdTurn>& hd_src_turns(u32 addr); // what the port draws where that packet is
enum HdLook { LOOK_NONE, LOOK_CROWN, LOOK_TRUNK, LOOK_STUMP, LOOK_ROCK, LOOK_SNOW_ROCK }; // scenery drawn in plain colours
void hd_crown(float x, float y, u8 (&rgb)[3]); // a crown's colour at a point of its box on the screen
void hd_plain_face(int look, bool little, int light, u8 (&rgb)[3], int obj = 0); // such a face's one colour; little: it shows a few texels only; obj: the tree, for its wood
enum HdOnCrown { ON_CROWN_NOTHING, ON_CROWN_APPLES, ON_CROWN_LEMONS, ON_CROWN_FLOWERS, ON_CROWN_CAP }; // cap: the paler top of the park's trees, in petals
bool hd_src_park_now();       // the story map is on, not a battle
bool hd_src_plant(int obj);  // a plant that keeps the game's picture (palm, fir, cactus...), by its model's number
int hd_src_fruit(int obj);   // HdOnCrown, of a standing tree by its model's number
bool hd_src_ink_due(int obj);  // true once per model and list
bool hd_src_held(u32 addr);    // this packet is drawn later: with those of hd_src_after() of another one
const std::vector<u32>& hd_src_after(u32 addr);
const std::vector<u32>& hd_src_before(u32 addr); // a see-through model's last packet: all its others, which it waits for...
const u32* hd_src_veil(u32 addr);                 // ...its first and last one, for each of them; null: not of such a model
bool hd_src_veiled(int which);                    // hd_model_of() of one
const std::vector<u32>& hd_src_model(int obj); // that model's packets, in the order they are drawn
extern const u8 k_hd_corners[8][4];            // per order: the corner of the square of each vertex (bit 0 x + 1, bit 1 z + 1)

// hd_model.cpp: the models drawn as round shapes of the port's own; all of one at its last (nearest) packet
void hd_model_open(u32 model, u32 clut, u32 page, u32 col, u32 pos, u32 object); // its faces are written from here on...
void hd_model_close(u32 pos);                                        // ...to here
u32 hd_mesh_hash(u32 mesh);   // by which a model's part is known
void hd_model_spot(u32 lo, u32 hi); // of the story map: a part that another routine draws; where it is
void hd_model_forget(u32 lo, u32 hi);
void hd_model_list();          // a list goes out
int hd_model_of(u32 addr);     // the model this packet is a face of, -1
enum class HdArm { NO, FIRST, AMID, BELT, LAST, STUCK, GROUND }; // when it is drawn: before all else that stands on it, in the middle of the game's faces, in two halves around a body, after them all (a turret's body), as one with the body before it (its barrel)
HdArm hd_model_arm(int which); // ... is one of hd_arms.cpp's
struct HdLimb { u32 lo, hi; double up; bool seated; }; // a part of any model: its packets; its height in a turret; the trunk of a buddy sitting there
std::vector<HdLimb> hd_model_limbs(int turret);
bool hd_model_joined(int which); // a barrel: it is drawn with its body, which is `which` - 1
void hd_model_sent();
// The game sorts faces by their distance, the port's drawings of a buddy's body and hands and of what they hold are few and whole: which is before which is
// worked out from their shapes, and a weapon that is both before a body or a hand and behind it is drawn in pieces.
struct HdTurn { int which; size_t at; HdPacket::Turn turn; int cut = -1; }; // at: the place in the list, by its packets; cut: which piece, -1: all of it
void hd_model_order(std::vector<HdTurn>& turns); // moves and cuts those; of two at one place the first is drawn first
bool hd_model_near(int which); // of the islands: the one looked at
bool hd_model_hill(u32 addr, bool& sunk); // a face of the hill in the middle of an island; sunk: of its foot, in the island's hole
enum HdHillFace { HILL_GROUND, HILL_KEPT, HILL_UNDER, HILL_WATER, HILL_RAISED }; // drawn here; the game's own, over the ground, or before it; its water; RAISED + n: a mound's
int hd_model_hill_face(int which, u32 addr); // which: the hill
bool hd_model_water(u32 addr);
bool hd_model_bowl(u32 addr); // a landing pad's, which reaches down into the hill
bool hd_model_hill_far(int which, int mound); // that mound is behind the hill's middle
bool hd_model_hill_part(u32 addr); // of the hill, or stands on it
bool hd_model_flies(int which);           // the hill is above that island's hole, or below it
int hd_model_stands(int which, u32 addr); // what that packet is of: 1 over or under that island's hole, 2 on its near half, 0
const HdShown& hd_model_draw(int which, float line_w, int view, HdPacket::Turn turn = HdPacket::WHOLE, int cut = -1); // its faces, and a line around it

// hd_arms.cpp: weapons and other things as the port's own drawings (TB_HD_ARMS names their file)
struct HdArmView { const double (&m)[3][3], (&at)[3]; float ox, oy, h, wide; double eye[3]; float light[3]; float ink; bool flash; HdPacket::Turn turn; float team[2][3]; };
HdArm hd_arm_when(int which);
// GROUND: the hill in the middle of an island (hd_hill.h). WHOLE: with its side, FAR_SIDE: without; BED: what is under its water; MOUND + n: one of those on it
bool hd_hill_own(int which, int u0, int v0, int u1, int v1); // faces with that piece of the picture are the ground's, drawn here
bool hd_hill_low(int which);                                 // the others lie lower than the ground
int hd_hill_mounds(int which, const std::function<bool(int n, const std::array<std::array<float, 3>, 4>& at)>& is, int only = -1); // the mound with such a face; only: of that one
bool hd_arm_world(int which);                // a base of one world
void hd_team_of_palette(u16 palette, float (&cloth)[3], float (&band)[3]); // its team's colours, for a thing that has a palette for each (hd_model.cpp)
int hd_arm_of(u32 hash, u32 mesh);           // the drawing for this mesh of the game's, -1
int hd_arm_painted(int which, u32 mesh, u32 object, u32 hash, int fired_by);   // that drawing in the colours of the battle's weapon set, or the set's own, or itself.
                                             // `which` -1, a mesh without a drawing (a shot in flight, fired by that weapon or -1): the set's own for it, or -1
int hd_arm_of_vehicle(u32 hash, u32 object); // the weapon set's own model for that mesh of a new vehicle's, -1
bool hd_arm_textured(int which);             // it has a picture on it: it cannot be cut, and needs not be
// stuck: another one's triangles as this gave them; they are cut where they go through this one, and each piece drawn at its place
bool hd_arm_draw(int which, const HdArmView& view, HdShown& out, const std::vector<HdVertex>* stuck = nullptr);
void hd_arm_under(int which, const HdArmView& view, std::vector<HdVertex>& tris, std::vector<HdVertex>& under); // those under a turret's body go there
bool hd_arm_hood(int which, const HdArmView& view, std::vector<HdVertex>& tris); // only what is in front of who sits in it stays; false: from there it hides nothing of them
double hd_arm_up(int which, const double (&at)[3]);
struct HdArmDot { float at[3], n[3], area; };
const std::vector<HdArmDot>& hd_arm_dots(int which); // spread over all its faces, each for as much of them

// hd_back.cpp: what lies beyond the map's rim, in place of the game's own
struct HdStanding { int model; scene::Place place; }; // one of the level's own HD models (hd_scene.h), and where
struct HdView : SceneCamera {
    int number = 0;                            // of the views drawn so far (hd_src_views)
    std::optional<SceneCamera> before;         // a battle's: this view's camera a frame before; none: the view is new, or its camera is at another place
    std::shared_ptr<const HdSquares> ground;   // drawn by the port, null: not in this view
    std::shared_ptr<const scene::Drawing> things; // the port's own from the scene (scene_things.h), null: not a battle's view
    bool backdrop = false;                     // what lies beyond the rim is drawn by the port
    bool own = false;                          // no backdrop of ours: the game's own sky, `sky` in 8 x 8 cells of that size, 0: it draws none
    int cell[2] = {};
    u32 sky[81] = {};
    bool islands = false;                      // the story map's: its sky (hd_sky.cpp)
    std::vector<HdStanding> standing;          // the level's own HD models, in place of objects the game draws in this view
    bool strip = false;                        // only the bushes below the rim: over the ground's far side
};
const int HD_BACK_COLUMNS = 10;                // the picture is read in 10 x 2 cells (the shader's, made for the button prompts)
int hd_back_world();                           // whose backdrop is shown (hd_paint.h)
void hd_back_map();                            // a view begins: another map takes the backdrop of its own world
bool hd_back_strip();                          // ...with the strip under the rim drawn anew (fascia-vr.png in the TB_HD folder)
bool hd_back_own();                            // this map keeps the game's own sky, strip under the rim and wave there
bool hd_back_on();                             // the picture is there and the renderer draws it
const HdView* hd_src_view_at(u32 addr);        // a view begins with this packet: what the port draws of it comes first
const std::vector<u32>& hd_src_behind(u32 addr); // ... these packets, the game's own backdrop where it is kept, come before the ground of that view
bool hd_src_hidden(u32 addr);                  // the game's own backdrop and ground: not drawn
bool hd_src_world_ends(u32 addr);              // ... and this packet is the last of a battle's view that is in the world
void gpu_hd_backdrop(const HdView& seen);      // gpu.cpp: what the port draws of it, first what lies beyond the map's rim
void gpu_hd_ground(const HdView& seen);        // ... then the ground, and what lies on it
void gpu_hd_things(const HdView& seen);        // ... what stands there, after all that the game draws of the world
void gpu_hd_list();                            // ... a drawing list begins: no view of the HD look yet
void gpu_hd_veil(bool begin);                 // ... around a see-through model (hd_src_veil)
void hd_sky_draw(const HdView& cam, float ox, float oy, const GpuDrawState& st);
void hd_back_draw(const HdView& cam, float ox, float oy, const GpuDrawState& st); // ox, oy: the view's place in video memory

// interp.cpp, for the in-between frames
void interp_rec_back(const HdView& cam, float ox, float oy, const GpuDrawState& st);
void interp_rec_squares(const HdStretch& stretch, float ox, float oy, const GpuDrawState& st); // of the ground of the last view that began
void interp_rec_model(const std::vector<HdVertex>& v, float ox, float oy, const GpuDrawState& st, bool semi, float over = 0, const HdVertex* was = nullptr); // was: where the same places were in the frame before
void interp_rec_shown(const HdShown& s, float ox, float oy, const GpuDrawState& st);
struct HdBuddy;                // hd_buddy.h
const HdBuddy* hd_model_shown(int which, float line_w, int view); // how it is seen now, null: nothing to draw

// hd_ground.cpp: the shapes of one triangle of a square, by its corners as above; positions within the square, 0..1
struct HdPoint { float x, z; u8 r, g, b, net = 0; }; // net: what of a liquid moves there: 1 .. 127 how much of the net of light, from HD_GLINT on where along a stroke
struct HdShape { u16 first, n; };              // a convex polygon: points first .. first + n - 1
// Drawn as a fan of triangles around its first point, as many as it takes: how many corners they have together
inline u32 hd_fan_corners(const HdShape& shape) { return shape.n < 3 ? 0 : (shape.n - 2u) * 3; }
struct HdPlace { u32 made = 0, page = 0, points = 0, first = 0, n = 0; }; // where the graphics card has a piece (hd_card.h): its first point, its corners; painted anew: not there
struct HdPiece { std::vector<HdPoint> pts; std::vector<HdShape> shapes; bool made = false, stale = false; mutable std::vector<u32> nets; mutable u32 fan = 0; mutable bool known = false; mutable std::vector<HdPoint> lit; mutable float lit_at = -1; mutable bool lighting = false; mutable HdPlace card; u32 which = 0; }; // which: of a face with a picture, its place among all of the map's pieces for hd_card.h; nets, fan: what hd_net_points() works out of it as painted (known); lit: its points on a liquid as they are at lit_at (lighting: being worked out)
bool hd_ground_ready(u32 tiles, u32 vertices); // the painted plan is this map's (the game's tables in RAM)
// Told when a new map's ground is worked out, with how many points and corners of triangles it has. Null: nobody (the level editor has
// that file without the rest of the game).
extern void (*g_hd_land_made)(size_t points, size_t corners);
bool hd_ground_virtual();                     // a virtual map: pads in the game's own colours
bool hd_pad_cell(u64 hash);                   // a picture with this hash (hd_land.cpp's look_at) is a part of a pad of 3 x 3 crates
int hd_pad_part(u32 page, int u0, int v0, bool& lit); // of a pad of 3 x 3 crates: 0 its corner, 1 a side's middle, 2 its middle; -1: another picture
bool hd_ground_has(int tile);                  // false: the game's own picture stays (pads)
void hd_src_find_trees(const std::function<void(float, float, float)>& found); // all of a new map's, with the size below
void hd_ground_tree(float x, float z, float size); // a tree seen there and how large its shadow is: 1, a stump's, 0 none
const HdPiece& hd_ground_piece(int tile, int a, int b, int c);
void hd_ground_burns(u32 vertices, bool fresh);     // looks at what explosions have burnt; fresh: a new map
const float* hd_ground_burnt(int tile, int corner); // how much of its red, green and blue that has left a corner; null: nothing burnt on this map

// hd_tone.cpp: how strong the surroundings' colours are
bool hd_env_toned();                    // false: as painted
void hd_env_tone(u8& r, u8& g, u8& b, float share = 1); // share: how much of it, 1 the ground, 0.5 the scenery
void hd_env_tone_by(float share, float& colour, float& light); // the two strengths for that share
void hd_env_tone_of(const float (&rgb)[3], float share, float& keep, float& grey); // the same in two steps: rgb * keep + grey
void hd_env_tone(HdPiece& piece);       // ground just painted; its moving liquids get theirs in hd_net_on()

// hd_net.cpp: the moving light on liquids; the points of the net lie HD_NET to a square
const int HD_NET = 16;
constexpr int HD_GLINT = 128;
void hd_net_step(bool changed); // once a ground list; changed: the game has given its liquids their next picture
float hd_net_at();                      // how far it is now: kept with what is drawn, as in-between frames come later
HdPoint hd_net_on(HdPoint q, float at); // that point in the colour it has then
void hd_net_points(const HdPiece& piece);  // once for a piece as painted: which of its points move (nets) and how many corners its shapes make as triangles (fan)
const float* hd_net_table(float at);       // the net of light as it is then, for hd_net_light(); good until another one is asked for
void hd_net_light(const HdPiece& piece, float at, const float* table, HdPoint* out); // all of a piece's points as they are then; reads only, so several threads may

// hd_model.cpp: flat faces with the port's own pictures: crates, pads, bases. GpuDrawState::hd_tile = HD_PICTURE + number,
// the vertices' u, v = the game's within the picture
const int HD_PICTURE = 16384; // above the squares of the largest map (120 x 120)
const int HD_STRIP = 32000;                    // the strip under a virtual map's rim (hd_back.cpp)
struct HdPaint { int hull = -1, panel = -1; }; // a vehicle's own colours, 0xRRGGBB; -1: those of the game's picture
HdPaint hd_src_paint(int obj);               // of the vehicle with that model's number
int hd_picture_of(u32 page, u32 clut, int u0, int v0, int u1, int v1, bool pad, float lx = 0, float ly = 0, HdPaint own = {}); // lx, ly: towards the light in a pad's picture
bool hd_picture_plain(int n);                  // one colour all over: any corners of it will do
bool hd_picture_widens(int n);                 // plain because the face covers one line of its sheet, which may be drawn wider
bool hd_picture_scenery(int n);               // of the things on the maps: not a vehicle's, a crate's or a pad's
bool hd_picture_half(int n);
void hd_picture_across(int n, int count, int* u, const int* v); // where in the picture a polygon's corners lie, across // it holds 128 x 128 texels, at half the size
bool hd_picture_open(int n, int v);            // in this row it has nothing between its shapes, and lines of its own around them;
// All it is made of, for who paints it whole (picture_sheet.h): shapes without dents, each over those before it, in texels of its
// 64 x 64: a face's corner at texel t is at t * HD_PICTURE_TEXEL. One that hd_picture_half() names has twice as many a side
constexpr float HD_PICTURE_TEXEL = 64 / 63.f;
std::vector<std::vector<HdPoint>> hd_picture_shapes(int n);
const HdPiece& hd_picture_piece(int n, const int (&uv)[3][2]); // its points lie as in a square whose corners 0, 1 and 2 are the face's
void hd_model_light(const double (&world)[3][4], float (&light)[3]); // where the light comes from, for a camera that turns the world so
void hd_model_camera(const HdView& c);                     // the view drawn from here on
float hd_picture_light(const HdVertex (&q)[3], int game);  // on a face by three of its corners; the game's light when they do not tell
bool hd_model_glow(float x, float y, float size);
int hd_model_group(int which); // the buddy whose it is, 0 none
bool hd_model_shade_far(HdVertex (&q)[4]); // how far away each corner is
const std::vector<HdVertex>& hd_model_shade(const HdVertex (&q)[4]);
std::vector<HdTurn> hd_model_over(const HdVertex (&q)[4], int view);
void hd_ground_glow(float& x, float& z); // hd_ground.cpp: towards the light on borders

// hd_effect.cpp: power-ups, shield, sight, explosions, smoke, dust, in place of the game's packets for them (HdPacket::fx)
struct HdEffectPart { int from, n, how; float a; bool ground; int solid = -1; }; // vertices; 0 plain, 1 added, 2 taken away, 3 see-through, `a` of it covers, 4 what is there times it; solid: not vertices but hd_fx_solid()'s
const HdShown& hd_fx_solid(int which);       // one of those hd_fx_draw() just gave
void hd_fx_view(bool on);
void hd_fx_object(u32 object, int number);     // an object is drawn, as model `number`
int hd_shot_fired_by(u32 the_shot);            // hd_buddy.cpp: the number of the weapon that fired this shot
int hd_fx_shot_weapon();                       // that object is a shot in flight: the number of the weapon that fired it. -1: it is none
void hd_fx_shot_own();                         // that shot is drawn by another (a weapon set's own drawing): not as the effects' rocket or grenade
void hd_fx_forget(u32 lo, u32 hi);
void hd_fx_edge(u32 wave);                     // something has hit the map's rim: the game's record of it
void hd_fx_edge_end();
void hd_fx_item_part();                       // a model begins: a weapon's ring, drawn before it, is over
void hd_fx_list();                             // a list goes out...
int hd_fx_packet(u32 addr);                    // ...with these packets (the view's number, 0: none of them)...
// square: the packet that a square of a view is drawn by, 0: the port draws it, and hd_fx_on_square() gives what is laid on it
void hd_fx_sent(const std::function<std::pair<u32, u32>(int)>& first_last, const std::function<u32(int, int)>& square, const std::function<u32(u32, const int (&)[4])>& after, const std::function<u32(const std::vector<int>&)>& first_of); // ...and no more
void hd_fx_inside(const std::function<void(u32, int)>& wait); // before that: units to be drawn after an effect's packet
bool hd_fx_due(u32 addr, bool before);         // something is drawn before or after that packet
const std::vector<HdEffectPart>& hd_fx_draw(u32 addr, bool before, const HdVertex*& v, const HdVertex*& was); // was: for the parts on the `ground`, which move with it
const std::vector<HdEffectPart>& hd_fx_on_square(int view, int square, const HdVertex*& v, const HdVertex*& was); // the same for what lies on a square
bool hd_fx_lies_on(int view, int square);
void gpu_hd_fx(u32 addr, bool before);         // gpu.cpp
