// battle_mouse.cpp - what the mouse does in a battle besides the pad buttons it is bound to.
//
// 1. A double click of the lock-on button (R1's, the right one) breaks the crate the player's buddy faces: the second
// press is Circle too, as the crate's own key is. Not the fire button's: its first click lifts the crate at once, and a
// crate in the hands does not break. The first click only holds the buddy's facing while it is down, so it does no harm
// and the double click adds no wait to anything. Circle does other things too (a taunt; out of a vehicle), so it is
// pressed only when the buddy is on foot with empty hands and the game has a crate in his reach. It is this machine's own
// pad input, before netplay_sync: online the game gets it as any other press.
//
// 2. The mouse aims (mouse_aim, aim_assist, move_to_aim; the battle's menu and the launcher have them). The game has all it
// takes: with R1 held and no target a buddy keeps his facing and walks any way (side steps and backwards, unit +608 bit
// 0x10). So while the mouse aims, his update (ENG 800530E4) finds R1 held that way and his facing on the pointer, and
// everything else (steps, shots, crates, throws) is the game's own. The bits are taken back when the update ends, so the
// lock-on ring is drawn as ever. R1 itself still locks on the target the game found, and then the target has the facing.
// - aim_assist off: the game's search for a target (ENG 80057E74) finds none unless R1 is held, and shots go straight.
// - move_to_aim: the pad's direction is turned by the facing instead of by the camera.
// - in a vehicle or at a gun of the map's the controls are the game's (R1 + left / right turns a turret): the view turns
//   with the gun, so what is under a resting pointer would run away from it for ever. So are the binoculars (R2).
// The angle is worked out on this machine: where the pointer's ray meets the height of the buddy's chest, through the
// camera the game drew the player's view with. It goes out in the pad's right stick, which the game does not read, as
// this frame's input; after netplay_sync every machine takes it from every player's pad, so all compute the same. The word
// (rx high, ry low; the stick at rest, 8080, is 0): 8000 set, 4000 no target search, 2000 move_to_aim, 1000 the mouse aims,
// 0FFF the angle (0 along +z, 1024 along +x).
// The mouse aims once it was moved or clicked in the battle, until a controller is used: a player with the keyboard alone
// has the game's own controls.
#include "game/battle/camera/view_camera.h"
#include "game/battle/camera/view_frame.h"
#include "game/battle/camera/wide_picture.h"
#include "game/battle/match/battle_program.h"
#include "game/battle/maths/calculations.h"
#include "game/platform/platform_common.h"
#include "shared/keys.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/pad_table.h"
#include "game/recompiled/region.h"
#include "shared/settings.h"
#include "input_routines.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {

const u32 BATTLE_STATE = ra(0x800BDF8Cu); // 1: running
// a unit: +18 facing, +22 the same (kept with it by the game's aiming), +62 the way it walks, +80 flags, +108 / +112 its
// place, +256 / +258 the facing's sine and cosine, +264 flags, +572 what it carries, +586 / +588 the buttons held / newly
// pressed (before 800536C4: the ones not held last time), +590 / +592 the direction to walk (world), +594 / +596 the same as
// the pad has it, +608 state, +616 its target, +668 knocked down, +792 team, +808 the vehicle it is in
const u32 UNIT_FACING = 18, UNIT_FACING2 = 22, UNIT_WALK = 62, UNIT_FLAGS = 80, UNIT_SINCOS = 256, UNIT_FLAGS2 = 264,
          UNIT_CARRIES = 572, UNIT_HELD = 586, UNIT_PRESSED = 588, UNIT_DIR = 590, UNIT_PAD_DIR = 594, UNIT_STATE = 608,
          UNIT_TARGET = 616, UNIT_DOWN = 668, UNIT_VEHICLE = 808;
const u16 HELD_R1 = 0x0008, HELD_R2 = 0x0100, STATE_STRAFE = 0x0010; // the game's button bits in +586
// the crates, CRATE_COUNT of them (GAME 800E2E1C): +80 flags, +108 / +112 place, +184 state, +192 kind (21 a crate, 0 a free
// place), +196 the stacking pad it is on (FACEFACE: none), +232 what holds it.
const u32 NO_PAD = 0xFACEFACEu;
const int DOUBLE_CLICK_FRAMES = 20, PRESS_FRAMES = 4; // from press to press (a third of a second); how long Circle is held
const int CHEST = 128, NEAR = 48; // the chest's height; the pointer closer to the buddy than this keeps the last angle
enum : u16 { AIM_SET = 0x8000, AIM_NO_ASSIST = 0x4000, AIM_MOVE = 0x2000, AIM_ON = 0x1000, AIM_ANGLE = 0x0FFF };

int s_since = DOUBLE_CLICK_FRAMES + 1, s_press; // frames since the button's last press; Circle's frames left
bool s_prev;

// this machine's side
struct ViewCam { // the player's view as last drawn
    bool ok;
    double r[3][3], t[3], ofx, ofy, h;
    int left, top, wide, high; // what of its picture is on the screen, in dots
} s_cam;
bool s_mouse;            // the mouse aims
int s_mouse_x = -1, s_mouse_y = -1, s_angle = -1;
// every machine's, from the players' inputs
u16 s_word[8];
u32 s_aimed, s_faked;    // the unit whose update runs with the facing on the pointer; the same if R1 is held for the mouse only

bool in_battle() {
    return mem_read32(BATTLE_STATE) == 1 && battle_is_loaded();
}
int local_player() { return netplay_active() ? netplay_local_slot() : 0; }
int s16_at(u32 a) { return (s16)mem_read16(a); }

// would Circle break a crate now? The game's own test (ENG 8005ED54, 80057F64), read only: a call of the game's from one
// machine alone could put it out of step with the others
bool crate_in_reach() {
    const u32 u = unit_of_player(local_player());
    if (!u || mem_read32(u + UNIT_VEHICLE) || mem_read32(u + UNIT_CARRIES) || (mem_read32(u + UNIT_FLAGS) & 5)) return false;
    const double a = s16_at(u + UNIT_FACING) * (3.14159265358979 / 2048), sx = std::sin(a), sz = std::cos(a);
    const double x = s16_at(u + 108) - 128 * sx, z = s16_at(u + 112) - 128 * sz; // from a step behind
    const u32 team = unit::team(u), own_pad = team ? team::pad(team) : 0;
    const u32 crates = CRATE_UNITS, crates_end = crates + CRATE_COUNT * crate::SIZE;
    for (u32 c = crates; c < crates_end; c += crate::SIZE) {
        if (!mem_read16(c + 192) || mem_read32(c + 232) || (mem_read32(c + 80) & 0x1004) || (mem_read32(c + 184) & 0x108)) continue;
        const u32 pad = mem_read32(c + 196);
        if (pad != NO_PAD && pad_at(pad) != own_pad) continue; // on another team's pad
        const double dx = s16_at(c + 108) - x, dz = s16_at(c + 112) - z;
        const double ahead = dx * sx + dz * sz, aside = std::fabs(dx * sz - dz * sx);
        if (dx * dx + dz * dz <= 640 * 640 && ahead > 0 && aside <= ahead * 5.2) return true; // 79 degrees either side
    }
    return false;
}

// The picture of the player's view in the window: where a dot of it is, and how many dots it has
struct PictureInWindow { double left, top, dot_w, dot_h; };
bool picture_in_window(PictureInWindow& in) {
    int ww = 0, wh = 0;
    const DisplayInfo d = gpu_display();
    if (!s_cam.ok || !hud_window(ww, wh) || d.w <= 0 || d.h <= 0 || s_cam.h <= 0) return false;
    double vw, vh;
    picture_size(ww, wh, 240, vw, vh);
    in = {(ww - vw) / 2, (wh - vh) / 2, vw / d.w, vh / d.h};
    return true;
}

// the line of sight through the window's pixel mx, my: where the eye is and which way it goes; false if there is no view
bool sight_through(int mx, int my, double eye[3], double ray[3]) {
    PictureInWindow in;
    if (!picture_in_window(in)) return false;
    double px = (mx - in.left) / in.dot_w - s_cam.ofx, py = (my - in.top) / in.dot_h - s_cam.ofy;
    px /= wide_picture::narrowed(1.0);
    // the camera's rows are at right angles, each with its own scale: world = sum of row * coordinate / length squared
    const double v[3] = {px / s_cam.h, py / s_cam.h, 1};
    for (int k = 0; k < 3; k++) ray[k] = eye[k] = 0;
    for (int i = 0; i < 3; i++) {
        const double* r = s_cam.r[i];
        const double n = r[0] * r[0] + r[1] * r[1] + r[2] * r[2];
        if (n < 1e-6) return false;
        for (int k = 0; k < 3; k++) { ray[k] += r[k] * v[i] / n; eye[k] -= r[k] * s_cam.t[i] / n; }
    }
    return true;
}

// the angle from unit u to the window's pixel mx, my on the ground around it, -1 if there is none
int angle_to(u32 u, int mx, int my) {
    double ray[3], eye[3];
    if (!sight_through(mx, my, eye, ray)) return -1;
    const double x = s16_at(u + 8), y = s16_at(u + 10) - CHEST, z = s16_at(u + 12); // y goes down
    double dx = ray[0], dz = ray[2]; // above the horizon: the ray's own way
    if (ray[1] * (y - eye[1]) > 0) {
        const double t = (y - eye[1]) / ray[1];
        dx = eye[0] + ray[0] * t - x;
        dz = eye[2] + ray[2] * t - z;
        if (dx * dx + dz * dz < NEAR * NEAR) return -1;
    }
    return (int)std::lround(std::atan2(dx, dz) * (2048 / 3.14159265358979)) & 4095;
}

// what this machine's player's pad says of the aim this frame
u16 aim_word(bool open) {
    int mx = -1, my = -1;
    bool left = false;
    const bool have = hud_mouse(mx, my, left);
    if (platform_pad_used()) s_mouse = false;
    if (have && !open) {
        if (!platform_pad_used() && s_mouse_x >= 0 && (std::abs(mx - s_mouse_x) + std::abs(my - s_mouse_y) > 1 || left)) s_mouse = true;
        s_mouse_x = mx;
        s_mouse_y = my;
    }
    u16 w = g_settings.aim_assist ? 0 : AIM_SET | AIM_NO_ASSIST;
    if (!g_settings.mouse_aim || !s_mouse) { s_angle = -1; return w; }
    const u32 u = unit_of_player(local_player());
    // else the last angle: the pointer is on a menu, the pause's or that of an order's, or away
    const int a = have && !open && !order_pointer_on_menu() && u ? angle_to(u, mx, my) : -1;
    if (a >= 0) s_angle = a;
    if (s_angle < 0) return w;
    return (u16)(w | AIM_SET | AIM_ON | (g_settings.move_to_aim ? AIM_MOVE : 0) | s_angle);
}

u16 word_of_unit(u32 u) {
    for (int p = 0; p < 8; p++) if (s_word[p] && unit_of_player(p) == u) return s_word[p];
    return 0;
}

} // namespace

u16 mouse_aim_at(int angle) { return (u16)(AIM_SET | AIM_ON | angle); }

void battle_mouse_input() {
    const bool here = in_battle() && !netplay_warping(), open = online_pause_open(), battle = here && !open;
    const bool held = battle && plat_focused() && bind_mouse_held(BA_R1), pressed = held && !s_prev;
    s_prev = held;
    if (s_since <= DOUBLE_CLICK_FRAMES) s_since++;
    if (!battle) s_press = 0;
    if (pressed) {
        const bool twice = s_since <= DOUBLE_CLICK_FRAMES;
        s_since = twice ? DOUBLE_CLICK_FRAMES + 1 : 0; // a third click begins a new pair
        if (twice && crate_in_reach()) s_press = PRESS_FRAMES;
    }
    if (s_press > 0) {
        s_press--;
        g_pads[0].buttons |= PAD_CIRCLE;
    }
    // the right stick is the aim's (0 at rest)
    for (PadState& p : g_pads) p.rx = p.ry = 0x80;
    if (!here) { s_mouse = false; s_mouse_x = s_mouse_y = s_angle = -1; s_cam.ok = false; return; }
    const u16 w = aim_word(open) ^ 0x8080;
    g_pads[0].rx = (u8)(w >> 8);
    g_pads[0].ry = (u8)w;
}

// on every machine alike
void battle_mouse_apply(AllPads& pads) {
    const bool here = in_battle();
    for (int p = 0; p < 8; p++) {
        const u16 w = (u16)((pads[p].rx << 8 | pads[p].ry) ^ 0x8080);
        s_word[p] = here && (w & AIM_SET) ? w : 0;
        if (!here && next_battle_pad(pads[p])) continue; // session_battle.cpp reads it
        pads[p].rx = pads[p].ry = 0x80;
    }
    s_aimed = s_faked = 0;
}

// ---------------------------------------------------------------- the pointer and the world, for this machine's player
bool mouse_in_view(int mx, int my) {
    PictureInWindow in;
    if (!picture_in_window(in)) return false;
    const double x = (mx - in.left) / in.dot_w, y = (my - in.top) / in.dot_h;
    return x >= s_cam.left && y >= s_cam.top && x < s_cam.left + s_cam.wide && y < s_cam.top + s_cam.high;
}

bool mouse_ground_at(int mx, int my, maths::Vector& place) {
    double ray[3], eye[3];
    const u32 u = unit_of_player(local_player());
    if (!u || !sight_through(mx, my, eye, ray)) return false;
    // the ground is not level: from the height of the Buddy's feet to that of the ground found, a few times
    double height = s16_at(u + 10);
    for (int i = 0; i < 4; i++) {
        if (ray[1] * (height - eye[1]) <= 0) return false; // the pointer is over the horizon
        const double t = (height - eye[1]) / ray[1];
        const double x = eye[0] + ray[0] * t, z = eye[2] + ray[2] * t;
        if (std::fabs(x) > 32000 || std::fabs(z) > 32000) return false;
        place = {(s32)std::lround(x), 0, (s32)std::lround(z)};
        if (!view_ours::is_on_map(place)) return false;
        place.y = view_ours::height_under(place);
        height = place.y;
    }
    return true;
}

bool mouse_window_at(const maths::Vector& place, int& wx, int& wy) {
    PictureInWindow in;
    if (!picture_in_window(in)) return false;
    const double w[3] = {(double)place.x, (double)place.y, (double)place.z};
    double v[3];
    for (int i = 0; i < 3; i++) v[i] = s_cam.r[i][0] * w[0] + s_cam.r[i][1] * w[1] + s_cam.r[i][2] * w[2] + s_cam.t[i];
    if (v[2] < 64) return false; // behind the eye
    const double dot_x = wide_picture::narrowed(v[0] * s_cam.h / v[2]) + s_cam.ofx, dot_y = v[1] * s_cam.h / v[2] + s_cam.ofy;
    wx = (int)std::lround(in.left + dot_x * in.dot_w);
    wy = (int)std::lround(in.top + dot_y * in.dot_h);
    return true;
}

bool mouse_view_middle(int& wx, int& wy, double& dot_wide) {
    PictureInWindow in;
    if (!picture_in_window(in)) return false;
    wx = (int)std::lround(in.left + s_cam.ofx * in.dot_w);
    wy = (int)std::lround(in.top + s_cam.ofy * in.dot_h);
    dot_wide = wide_picture::narrowed(1.0) * in.dot_w;
    return true;
}

// ---------------------------------------------------------------- the rules call these
// the camera of a player's view is set
void mouse_aim_view(u32 the_view) {
    if (!in_battle() || the_view != mem_read32(view_link_of_player(local_player()) + 8)) return;
    ViewCam c{};
    for (int i = 0; i < 3; i++) {
        for (int k = 0; k < 3; k++) c.r[i][k] = matrix::turn(view_ours::WORLD_TO_PICTURE, (u32)(3 * i + k)) / (double)view_ours::ONE;
        c.t[i] = matrix::move(view_ours::WORLD_TO_PICTURE, (u32)i);
    }
    const u32 part = view::picture(the_view);
    c.ofx = view_picture::wide(part) / 2;
    c.ofy = view_picture::high(part) / 2;
    c.h = view_picture::distance(part);
    c.left = view_picture::shown_left(part);
    c.top = view_picture::shown_top(part);
    c.wide = view_picture::shown_wide(part);
    c.high = view_picture::shown_high(part);
    c.ok = true;
    s_cam = c;
}

// a player's unit has read its pad (ENG 800530E4, after 8009D834)
void mouse_aim_unit(u32 u) {
    s_aimed = s_faked = 0;
    const u16 w = word_of_unit(u);
    if (!(w & AIM_ON) || mem_read32(u + UNIT_VEHICLE)) return;
    const u16 held = mem_read16(u + UNIT_HELD);
    if (held & HELD_R2) return;
    const bool locked = (held & HELD_R1) && mem_read32(u + UNIT_TARGET);
    int angle = w & AIM_ANGLE;
    if (locked) {
        mem_write16(u + UNIT_STATE, mem_read16(u + UNIT_STATE) & (u16)~STATE_STRAFE);
        angle = mem_read16(u + UNIT_FACING) & 4095;
    }
    if ((w & AIM_MOVE) && (mem_read16(u + UNIT_DIR) || mem_read16(u + UNIT_DIR + 2))) {
        const int s = maths::sine(angle), c = maths::cosine(angle);
        const int x = s16_at(u + UNIT_PAD_DIR), z = s16_at(u + UNIT_PAD_DIR + 2);
        mem_write16(u + UNIT_DIR, (u16)((c * x + s * z) >> 12));
        mem_write16(u + UNIT_DIR + 2, (u16)((c * z - s * x) >> 12));
    }
    // knocked down, thrown about: as the game's own facing (80053C5C)
    if (locked || (mem_read32(u + UNIT_FLAGS) & 0x20A00) || (mem_read32(u + UNIT_FLAGS2) & 0x2000) || mem_read16(u + UNIT_DOWN)) return;
    mem_write16(u + UNIT_FACING, (u16)angle);
    mem_write16(u + UNIT_FACING2, (u16)angle);
    if (!mem_read16(u + UNIT_DIR) && !mem_read16(u + UNIT_DIR + 2)) mem_write16(u + UNIT_WALK, (u16)angle);
    mem_write16(u + UNIT_SINCOS, (u16)maths::sine(angle));
    mem_write16(u + UNIT_SINCOS + 2, (u16)maths::cosine(angle));
    mem_write16(u + UNIT_STATE, mem_read16(u + UNIT_STATE) | STATE_STRAFE);
    s_aimed = u;
    if (held & HELD_R1) return; // held by the player: nothing to take back
    mem_write16(u + UNIT_HELD, held | HELD_R1);
    mem_write16(u + UNIT_PRESSED, mem_read16(u + UNIT_PRESSED) & (u16)~HELD_R1);
    s_faked = u;
}

// it has moved, its pose is next (ENG 80055D38: body and weapon turned to the facing or to the target): the game leaves it
// as it is while the strafe state is on, as the facing does not change then. The answer masks the buttons it goes by: with
// R1 held it keeps a target that has gone out of range
u32 mouse_aim_pose(u32 u) {
    if (u != s_aimed) return ~0u;
    mem_write16(u + UNIT_STATE, mem_read16(u + UNIT_STATE) & (u16)~STATE_STRAFE);
    return s_faked == u ? ~(u32)HELD_R1 : ~0u;
}

// its update ends
void mouse_aim_unit_end(CPU*) {
    if (s_aimed) mem_write16(s_aimed + UNIT_STATE, mem_read16(s_aimed + UNIT_STATE) & (u16)~STATE_STRAFE);
    if (s_faked) mem_write16(s_faked + UNIT_HELD, mem_read16(s_faked + UNIT_HELD) & (u16)~HELD_R1);
    s_aimed = s_faked = 0;
}

// unit u walks `turn` (0-4095) from where it looks, neither to the left nor to the right: the game shows it walking
// backwards from 1637 on, so also at a hair to the left of straight ahead, where a pointer often is
u32 mouse_aim_step(u32 u, u32 turn) { return turn > 3072 && (word_of_unit(u) & AIM_ON) ? 0 : turn; }

// the search for unit u's target found `target` (0: none)
u32 mouse_aim_target(u32 u, u32 target) {
    const u16 w = word_of_unit(u);
    if (!target || !w) return target;
    const bool lock = (mem_read16(u + UNIT_HELD) & HELD_R1) && s_faked != u;
    // R1 turns him to it now: with empty hands the game drops the target again before the update ends
    if (lock && (w & AIM_ON)) mem_write16(u + UNIT_STATE, mem_read16(u + UNIT_STATE) & (u16)~STATE_STRAFE);
    return lock || !(w & AIM_NO_ASSIST) ? target : 0;
}
