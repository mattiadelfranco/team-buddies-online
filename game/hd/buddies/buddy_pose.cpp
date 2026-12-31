// buddy_pose.cpp - a pack's animations on the Buddies drawn (buddy_pose.h).
//
// The game works out where each part of a unit is from its own poses (ENG 800ADD90), a matrix for each bone, and draws the
// part through it. Its rules read those poses too (where the palms are says where a carried crate is), so they are left
// alone: what the part is drawn through is taken apart into the camera's half and the pose's, and put together again with
// the pack's pose. What the unit is doing is read from its record; what needs a memory is kept here.
//
// A unit's own axes: x to its right, y down, z where it looks.
#include "buddy_pose.h"
#include "buddy_pack.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <unordered_map>

extern u64 g_dbg_frames; // next_frame.cpp: vblanks

namespace {

typedef double Matrix[3][3];
typedef BuddyPlace Place;

const u64 CHANGE = 8;             // vblanks from one pose to the next
const u64 FORGET = 60;            // vblanks: who was not drawn for so long starts afresh
const float VBLANKS_A_TICK = 2;   // of the game's animations
const double DEGREE = 3.14159265358979 / 180;

// Standing: where each part is, in the unit's axes. A foot is its toes; its heel, which the port draws whole from afar, is behind.
const Place REST[BUDDY_PARTS] = {
    {{{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}}, {0, -85, 0}},
    {{{.707, .707, 0}, {.707, -.707, 0}, {0, 0, -1}}, {190, -300, 35}},
    {{{-.707, -.707, 0}, {.707, -.707, 0}, {0, 0, 1}}, {-190, -300, 35}},
    {{{.2, 0, -.98}, {0, 1, 0}, {.98, 0, .2}}, {88, -27, 29}},
    {{{-.17, 0, -.985}, {0, 1, 0}, {.985, 0, -.17}}, {-88, -27, 29}},
};
// the right heel and the left one
const Matrix HEEL[2] = {
    {{.18, -.05, -.98}, {.26, .97, 0}, {.95, -.25, .19}},
    {{-.17, .02, -.98}, {.23, .97, -.02}, {.96, -.23, -.17}},
};
// the fingers of the right hand and of the left one
const Place FINGERS[2] = {
    {{{-.91, .41, 0}, {.41, .91, 0}, {0, 0, -1}}, {250, -231, 37}},
    {{{.91, -.41, 0}, {.41, .91, 0}, {0, 0, 1}}, {-250, -231, 37}},
};
const double TOES_FROM_HEEL[2][3] = {{11, 15, 62}, {-11, 15, 62}};

// ---------------------------------------------------------------- places

double dot_row(const Matrix& a, int row, const double (&v)[3]) {
    return a[row][0] * v[0] + a[row][1] * v[1] + a[row][2] * v[2];
}

void multiply(const Matrix& a, const Matrix& b, Matrix& out) {
    for (int row = 0; row < 3; row++)
        for (int col = 0; col < 3; col++)
            out[row][col] = a[row][0] * b[0][col] + a[row][1] * b[1][col] + a[row][2] * b[2][col];
}

void transpose(const Matrix& a, Matrix& out) {
    for (int row = 0; row < 3; row++)
        for (int col = 0; col < 3; col++)
            out[row][col] = a[col][row];
}

// first `inner`, then `outer`
Place combined(const Place& outer, const Place& inner) {
    Place out;
    multiply(outer.m, inner.m, out.m);
    for (int row = 0; row < 3; row++) out.at[row] = dot_row(outer.m, row, inner.at) + outer.at[row];
    return out;
}

// the way back from a place that turns and moves, and squeezes nothing
Place inverse(const Place& place) {
    Place out;
    transpose(place.m, out.m);
    for (int row = 0; row < 3; row++) out.at[row] = -dot_row(out.m, row, place.at);
    return out;
}

// the way back from the camera, whose rows are as long as the picture is squeezed that way: its transpose over their
// lengths squared. false: it has none
bool camera_inverse(const Place& camera, Place& out) {
    const double NOTHING = 1e-9;
    double squared[3];
    for (int row = 0; row < 3; row++) {
        squared[row] = dot_row(camera.m, row, camera.m[row]);
        if (squared[row] < NOTHING) return false;
    }
    for (int row = 0; row < 3; row++)
        for (int col = 0; col < 3; col++)
            out.m[row][col] = camera.m[col][row] / squared[col];
    for (int row = 0; row < 3; row++) out.at[row] = -dot_row(out.m, row, camera.at);
    return true;
}

double column_length(const Matrix& a, int col) {
    return std::sqrt(a[0][col] * a[0][col] + a[1][col] * a[1][col] + a[2][col] * a[2][col]);
}

// `share` (0 to 1) of the way between two places. What is between two turns is no turn any more, so its axes are made
// square to each other again
Place between(const Place& from, const Place& to, double share) {
    const double TOO_SHORT = .05; // the two are half a turn apart: there is no way between them
    Place out;
    for (int row = 0; row < 3; row++) {
        out.at[row] = from.at[row] + (to.at[row] - from.at[row]) * share;
        for (int col = 0; col < 3; col++) out.m[row][col] = from.m[row][col] + (to.m[row][col] - from.m[row][col]) * share;
    }
    const double x_length = column_length(out.m, 0);
    if (x_length < TOO_SHORT) return to;
    for (int row = 0; row < 3; row++) out.m[row][0] /= x_length;
    const double along_x = out.m[0][0] * out.m[0][1] + out.m[1][0] * out.m[1][1] + out.m[2][0] * out.m[2][1];
    for (int row = 0; row < 3; row++) out.m[row][1] -= along_x * out.m[row][0];
    const double y_length = column_length(out.m, 1);
    if (y_length < TOO_SHORT) return to;
    for (int row = 0; row < 3; row++) out.m[row][1] /= y_length;
    for (int row = 0; row < 3; row++) { // z is what is square to both
        const int next = (row + 1) % 3, last = (row + 2) % 3;
        out.m[row][2] = out.m[next][0] * out.m[last][1] - out.m[last][0] * out.m[next][1];
    }
    return out;
}

// ---------------------------------------------------------------- a pack's animation

// the two keys a tick is between; one that comes round again goes on from its last key to its first
void keys_around(const BuddyAnimation& animation, const std::vector<BuddyKey>& keys, float tick, BuddyKey& from, BuddyKey& to) {
    size_t next = 0;
    while (next < keys.size() && keys[next].at <= tick) next++;
    const bool before_first = next == 0, after_last = next == keys.size();
    if (!before_first) from = keys[next - 1];
    else from = animation.loop ? keys.back() : keys.front();
    if (!after_last) to = keys[next];
    else to = animation.loop ? keys.front() : keys.back();
    if (animation.loop && before_first) from.at -= animation.length;
    if (animation.loop && after_last) to.at += animation.length;
}

// degrees: forward, to its right, over to its right
void turn_of(const double (&degrees)[3], Matrix& out) {
    const double forward = degrees[0] * DEGREE, right = degrees[1] * DEGREE, over = degrees[2] * DEGREE;
    const Matrix pitch = {{1, 0, 0}, {0, std::cos(forward), std::sin(forward)}, {0, -std::sin(forward), std::cos(forward)}};
    const Matrix yaw = {{std::cos(right), 0, std::sin(right)}, {0, 1, 0}, {-std::sin(right), 0, std::cos(right)}};
    const Matrix roll = {{std::cos(over), -std::sin(over), 0}, {std::sin(over), std::cos(over), 0}, {0, 0, 1}};
    Matrix leaning;
    multiply(pitch, roll, leaning);
    multiply(yaw, leaning, out);
}

// a part's place at a tick of an animation
Place place_of(const BuddyAnimation& animation, int part, float tick) {
    BuddyKey from, to;
    keys_around(animation, animation.parts[part], tick, from, to);
    float share = to.at > from.at ? std::clamp((tick - from.at) / (to.at - from.at), 0.f, 1.f) : 1;
    share = share * share * (3 - 2 * share); // slow at each key
    double degrees[3], move[3];
    for (int axis = 0; axis < 3; axis++) {
        degrees[axis] = from.turn[axis] + (to.turn[axis] - from.turn[axis]) * share;
        move[axis] = from.move[axis] + (to.move[axis] - from.move[axis]) * share;
    }
    Matrix turn;
    turn_of(degrees, turn);
    Place place;
    multiply(turn, REST[part].m, place.m);
    place.at[0] = REST[part].at[0] + move[0];
    place.at[1] = REST[part].at[1] - move[1]; // a pack says how far up, the axis goes down
    place.at[2] = REST[part].at[2] + move[2];
    return place;
}

// a foot's place, from its toes' to its heel's
void to_the_heel(int part, bool left, Place& foot) {
    Matrix from_rest, turn;
    transpose(REST[part].m, from_rest);
    multiply(foot.m, from_rest, turn);
    multiply(turn, HEEL[left], foot.m);
    for (int row = 0; row < 3; row++) foot.at[row] -= dot_row(turn, row, TOES_FROM_HEEL[left]);
}

// ---------------------------------------------------------------- what a unit is doing

const float NO_SAY = -1; // the game does not say how far through its move a unit is
struct Doing {
    int move = -1;        // a BuddyMove, -1: none a pack can have an animation for
    u32 clip = 0;         // the game's record of the move
    float along = NO_SAY; // how far through it the game is, 0 to 1
};

// what is remembered of a unit from one vblank to the next
struct Dancer {
    u64 seen = 0;                            // vblank: drawn last
    u64 since = 0;                           // vblank: its animation began, or ended
    u64 moved = 0;                           // vblank: it was last in another place
    u32 where[2] = {};
    Doing doing;
    const BuddyAnimation* animation = nullptr;
    Place shown[HdBuddy::HIDDEN] = {};       // each part's pose drawn last,
    u64 shown_at[HdBuddy::HIDDEN] = {};      // and when
    Place left[HdBuddy::HIDDEN] = {};        // each part's pose the last change began with,
    u64 left_at[HdBuddy::HIDDEN] = {};       // and when, 0: it had none
    Place camera = {};                       // the body's, for the feet that are drawn after it
    u64 camera_at = 0;
    int camera_group = 0;
};
std::unordered_map<u32, Dancer> s_dancers;

bool in_ram(u32 address) {
    const u32 PHYSICAL = 0x1FFFFFFF, RAM_FROM = 0x10000, RAM_TO = 0x1000000;
    const u32 at = address & PHYSICAL;
    return at >= RAM_FROM && at < RAM_TO && !(at & 3);
}

// sets the move, and how far through it the game is when that is one it takes the time from
void doing_a_clip(u32 clip_at, float frame, Doing& doing) {
    const u16 KINDS = 0x75FE; // the flags that say what kind of move it is
    const float first = clip::first(clip_at), last = clip::last(clip_at);
    const float along = last > first ? std::clamp((frame - first) / (last - first), 0.f, 1.f) : 0;
    doing.clip = clip_at;
    switch (clip::flags(clip_at) & KINDS) {
    case clip::JUMP: doing.move = BUDDY_JUMP; doing.along = along; break;
    case clip::KICK: doing.move = BUDDY_KICK; doing.along = along; break;
    case clip::ORDER: doing.move = BUDDY_ORDER; doing.along = along; break;
    case clip::BRAKE: doing.move = BUDDY_BRAKE; doing.along = along; break;
    case clip::IDLE: doing.move = BUDDY_IDLE; break;
    case clip::LOOKOUT: doing.move = BUDDY_LOOKOUT; break;
    case clip::VICTORY: doing.move = BUDDY_VICTORY; break;
    case clip::CELEBRATE: doing.move = BUDDY_CELEBRATE; break;
    case clip::DEFEAT: doing.move = BUDDY_DEFEAT; break;
    }
}

Doing doing_of(u32 buddy, bool moved) {
    Doing doing;
    const bool dying = unit::state_flags(buddy) & unit::DYING, in_ice = unit::body_flags(buddy) & unit::IN_ICE;
    if (unit::vehicle(buddy) || dying || in_ice) return doing;
    const float frame = unit::frame(buddy, unit::UPPER);
    if (const u32 clip_at = unit::clip(buddy, unit::UPPER); in_ram(clip_at)) {
        doing_a_clip(clip_at, frame, doing);
        return doing;
    }
    if (const u32 walk_at = unit::walk(buddy, unit::UPPER); in_ram(walk_at)) {
        const float first = gait::first(walk_at), frames = (float)gait::last(walk_at) - first + 1;
        const float rounds = (frame - first) / frames;
        doing.move = BUDDY_WALK;
        doing.along = frames > 1 ? rounds - std::floor(rounds) : 0;
        return doing;
    }
    const u32 busy = unit::busy(buddy, unit::UPPER) | unit::busy(buddy, unit::LEGS);
    if (!moved && !(busy & ~activity::IDLE)) doing.move = BUDDY_STILL;
    return doing;
}

// one of the pack's animations for what the Buddy is doing, null: it has none. Which one is not from the game's random
// numbers: taking one of those would change the battle
const BuddyAnimation* pick_animation(const HdBuddy& buddy, int move, u64 now) {
    std::vector<const BuddyAnimation*> fit;
    for (const BuddyAnimation& animation : buddy_pack(buddy.pack).animations)
        if (animation.move == move && animation.looks >> buddy.look & 1) fit.push_back(&animation);
    if (fit.empty()) return nullptr;
    const u64 SCATTER = 2654435761u; // Knuth's multiplier
    return fit[(size_t)((now * SCATTER + buddy.unit) >> 9) % fit.size()];
}

void tell_animation(const HdBuddy& buddy, const Dancer& dancer, u64 now) { // TB_HD_DUMP
    static const bool tell = getenv("TB_HD_DUMP") != nullptr;
    if (!tell) return;
    const int number = dancer.animation ? (int)(dancer.animation - buddy_pack(buddy.pack).animations.data()) + 1 : 0;
    plog("pose: %08X move %d animation %d at %llu\n", buddy.unit, dancer.doing.move, number, (unsigned long long)now);
}

// once a vblank: what the unit is doing now, and which animation that is
void look_at(Dancer& dancer, const HdBuddy& buddy) {
    const u64 now = g_dbg_frames;
    if (dancer.seen == now) return;
    const bool fresh = !dancer.seen || now < dancer.seen || now - dancer.seen > FORGET;
    if (fresh) dancer = Dancer();
    dancer.seen = now;
    const u32 where[2] = {mem_read32(unit::x.at(buddy.unit)), mem_read32(unit::z.at(buddy.unit))}; // with their fractions
    if (where[0] != dancer.where[0] || where[1] != dancer.where[1]) dancer.moved = now;
    dancer.where[0] = where[0];
    dancer.where[1] = where[1];

    const Doing doing = doing_of(buddy.unit, !fresh && now - dancer.moved < CHANGE);
    const bool same = !fresh && doing.move == dancer.doing.move && doing.clip == dancer.doing.clip;
    dancer.doing = doing;
    if (same) return;
    const bool had_one = dancer.animation != nullptr;
    dancer.animation = pick_animation(buddy, doing.move, now);
    tell_animation(buddy, dancer, now);
    if (!had_one && !dancer.animation) return;
    dancer.since = now;
    for (int part = 0; part < HdBuddy::HIDDEN; part++) {
        const bool just_shown = !fresh && dancer.shown_at[part] && now - dancer.shown_at[part] < CHANGE;
        dancer.left[part] = dancer.shown[part];
        dancer.left_at[part] = just_shown ? now : 0;
    }
}

// ---------------------------------------------------------------- the game's pose

// a bone's matrix, false: the unit has none
bool game_pose(u32 buddy, int bone_number, Place& out) {
    const u32 skeleton = unit::skeleton(buddy), bones = in_ram(skeleton) ? figure::bones(skeleton) : 0;
    if (!in_ram(bones)) return false;
    const u32 bone_at = bones + (u32)bone_number * bone::SIZE;
    for (u32 k = 0; k < 9; k++) out.m[k / 3][k % 3] = bone::turn(bone_at, k) / 4096.0;
    for (u32 k = 0; k < 3; k++) out.at[k] = bone::place(bone_at, k);
    return true;
}

// by HdBuddy::Part: which of a pack's parts it is, and its bone in the game's skeleton
const int PART_OF[] = {-1, BUDDY_BODY, BUDDY_RIGHT_HAND, BUDDY_LEFT_HAND, BUDDY_RIGHT_FOOT, BUDDY_LEFT_FOOT, BUDDY_RIGHT_FOOT, BUDDY_LEFT_FOOT};
const int BONE_OF[] = {-1, 0, 5, 7, 4, 2, 3, 1};

// Takes what the game draws a part through apart, into the camera's half and the pose's. false: it cannot be done
bool take_apart(const HdBuddy& buddy, Dancer& dancer, const Place& drawn, Place& camera, Place& pose) {
    const u64 now = g_dbg_frames;
    const int part = PART_OF[buddy.part];
    if (!game_pose(buddy.unit, BONE_OF[buddy.part], pose)) return false;
    if (part < BUDDY_RIGHT_FOOT) {
        const bool no_pose_yet = pose.at[0] == 0 && pose.at[1] == 0 && pose.at[2] == 0;
        if (part == BUDDY_BODY && no_pose_yet) return false;
        camera = combined(drawn, inverse(pose));
        if (part == BUDDY_BODY) {
            dancer.camera = camera;
            dancer.camera_at = now;
            dancer.camera_group = buddy.group;
        }
        return true;
    }
    // While it draws the feet of a unit that stands, the game turns them once more, so their bone does not give the camera:
    // they take the body's, which was drawn just before
    if (dancer.camera_at != now || dancer.camera_group != buddy.group) return false;
    camera = dancer.camera;
    Place from_camera;
    if (!camera_inverse(camera, from_camera)) return false;
    pose = combined(from_camera, drawn);
    return true;
}

// the pack's pose of a part now
Place pack_pose(const HdBuddy& buddy, const Dancer& dancer) {
    const BuddyAnimation& animation = *dancer.animation;
    const int part = PART_OF[buddy.part];
    const bool game_has_say = dancer.doing.along >= 0;
    float tick = game_has_say ? dancer.doing.along * animation.length : (float)(g_dbg_frames - dancer.since) / VBLANKS_A_TICK;
    if (animation.loop) tick = std::fmod(tick, animation.length);
    Place place = place_of(animation, part, tick);
    const bool left_heel = buddy.part == HdBuddy::BOOT_FAR_LEFT;
    if (buddy.part == HdBuddy::BOOT_FAR || left_heel) to_the_heel(part, left_heel, place);
    return place;
}

} // namespace

void buddy_pose_bones(const BuddyAnimation& animation, int part, float tick, BuddyPlace (&bones)[BUDDY_PART_BONES]) {
    const bool left = part == BUDDY_LEFT_HAND || part == BUDDY_LEFT_FOOT;
    bones[0] = bones[1] = place_of(animation, part, tick);
    if (part == BUDDY_RIGHT_FOOT || part == BUDDY_LEFT_FOOT) to_the_heel(part, left, bones[1]);
    else if (part != BUDDY_BODY) bones[1] = combined(bones[0], combined(inverse(REST[part]), FINGERS[left])); // they keep their place on the palm
}

void buddy_pose(const HdBuddy& buddy, double (&m)[3][3], double (&at)[3]) {
    if (buddy_pack(buddy.pack).animations.empty() || !buddy.unit || !hd_buddy_in_battle(buddy.unit)) return;
    if (buddy.part == HdBuddy::NONE || buddy.part >= HdBuddy::HIDDEN) return;
    const u64 now = g_dbg_frames;
    const int part = PART_OF[buddy.part];
    Dancer& dancer = s_dancers[buddy.unit];
    look_at(dancer, buddy);

    Place drawn, camera, pose;
    std::copy(&m[0][0], &m[0][0] + 9, &drawn.m[0][0]);
    std::copy(at, at + 3, drawn.at);
    if (!take_apart(buddy, dancer, drawn, camera, pose)) return;

    const bool hand = part == BUDDY_RIGHT_HAND || part == BUDDY_LEFT_HAND;
    const bool holding = hand && buddy.holds; // what it holds is where the game's hands are
    const bool from_pack = dancer.animation && !dancer.animation->parts[part].empty() && !holding;
    if (from_pack) pose = pack_pose(buddy, dancer);
    const bool changing = dancer.since && now - dancer.since < CHANGE && dancer.left_at[buddy.part] == dancer.since;
    if (changing) pose = between(dancer.left[buddy.part], pose, (double)(now - dancer.since + 1) / (double)(CHANGE + 1));
    dancer.shown[buddy.part] = pose;
    dancer.shown_at[buddy.part] = now;
    if (!from_pack && !changing) return; // as the game has it

    const Place out = combined(camera, pose);
    std::copy(&out.m[0][0], &out.m[0][0] + 9, &m[0][0]);
    std::copy(out.at, out.at + 3, at);
}
