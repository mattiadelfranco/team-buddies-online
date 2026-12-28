// vehicles_walker.cpp - the rewrite, family OURS_VEHICLES: the walker, a vehicle on two legs: how it begins and ends, what
// its legs do, and its kick.
//
// To its driver it is a hovercraft (vehicles_hover.cpp). Its legs are only drawn: a move at a time from a file of poses, one
// for the legs and one over it for the leg that kicks (vehicles_legs.cpp). What the kick hits is a ball that goes where that foot is.
//
// Each routine here stands for one of the game's (recomp/vehicles_ours.inc) and leaves the same memory.
#include "vehicles.h"

namespace vehicles_ours {
using shots::StackRoom;
using shots::Vector;
using shots::vector_at;

namespace {

const u32 WALKER_ROUTINES = ra(0x800C7184u);
const u32 MIDDLE_OF_BODY = ra(0x800C717Cu);       // the way from its place to there, a position
const u32 PARTS_THAT_MOVE = ra(0x80119884u);      // which parts of the legs each move is of, a bit each, u16
const u32 POSES_AT = ra(0x8011A518u);             // -> the file of its poses
const u32 WHICH_KICK = ra(0x8011989Cu);           // each kick turns all its bits over; it begins as 1, so it is never 0

// ---- the game's routines used here, with what they take
const u32 ROUTINE_MAKE_HOVER = ra(0x800FDAB8u);   // (a record, a number, a place): `make_hover`
const u32 ROUTINE_END_HOVER = ra(0x800FDB08u);    // (a vehicle, 0): `end_hover`
const u32 ROUTINE_LEAVE_BATTLE = ra(0x800F31A8u); // (a vehicle): `leave_battle`
const u32 ROUTINE_STEP_MOVES = ra(0x800FE85Cu), ROUTINE_STEP_KICK = ra(0x800FEA10u); // (a vehicle): `step_moves`, `step_kick`
const u32 ROUTINE_BODY_BEGIN = ra(0x8007CBACu);   // (a body)
const u32 ROUTINE_BODY_END = ra(0x8007CBDCu);     // (a body, what to do besides)
const u32 ROUTINE_BODY_MIDDLE = ra(0x8007E978u);  // (a body, the way from its thing's place to its middle)
const u32 ROUTINE_BODY_MOVE = ra(0x80080EF4u);    // (a body, a place): its middle is there now
const u32 ROUTINE_FIND_TOUCHED = ra(0x8006CA58u); // (kinds of thing, a body, where to list them): how many it touches
const u32 ROUTINE_POSE = ra(0x800ADD90u);         // (a file of poses, a frame, where the parts are, which of them)
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800A91BCu); // (a place): the ground's height there
const u32 ROUTINE_CRATER = ra(0x800AC1F0u);       // (a place, its radius, its depth, how much it hurts)
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);    // (): the record of a small effect, 0 when there are too many
const u32 ROUTINE_RING_OF_LIGHT = ra(0x80087474u); // (a small effect, a place, its size, which)
const u32 ROUTINE_SHOOT = ra(0x80077E74u);        // (a thing): with the weapon it has manned, if that can
const u32 ROUTINE_WEAPON_SOUND = ra(0x8004033Cu); // (which of its sounds, a place, how loud, a weapon's number)

constexpr u32 LOUDNESS = 4095;

u32 poses_of(u32 the_vehicle) { return the_vehicle + vehicle::LEG_FRAMES; }

// ---------------------------------------------------------------- the parts of make_walker()
void make_foot(CPU* c, u32 the_vehicle) {
    constexpr u16 RADIUS = 512;
    const u32 foot = the_vehicle + walker::FOOT;
    call_game(c, ROUTINE_BODY_BEGIN, foot);
    make_round(foot, body::BALL, RADIUS);
    body::thing.set(foot, the_vehicle);
}

// Where the shots of its weapon come out of its barrel
void set_muzzle(u32 the_vehicle) {
    constexpr s16 AHEAD = 700;
    const u32 its_weapon = vehicle::weapon(the_vehicle), its_mesh = model::mesh(drawn_thing::mesh(vehicle::model(the_vehicle)));
    const u32 barrel = weapon::barrels(its_weapon, weapon::barrel(its_weapon));
    shots::set(mesh_part::middle, mesh::parts(its_mesh) + barrel * mesh_part::SIZE, {0, 0, AHEAD});
}

// ---------------------------------------------------------------- the parts of move_legs()
void sound_of_legs(CPU* c, u32 the_vehicle) {
    constexpr u32 SWISH = 14;
    constexpr u16 KICKS_OUT = 61;                // the frame
    LEGS_OF_WALKER.sound_of_steps(c, the_vehicle);
    if (walker::frame(the_vehicle, walker::KICKING_LEG) == KICKS_OUT)
        call_game(c, ROUTINE_START_SOUND, SWISH, the_vehicle + vehicle::POSITION, LOUDNESS);
}

// Where its first part was in the last steps, for what is drawn behind a kick; they stay as they are between kicks
void remember_pose(u32 the_vehicle) {
    const auto copy = [](u32 to, u32 from) {
        for (u32 i = 0; i < bone::SIZE; i += 4) mem_write32(to + i, mem_read32(from + i));
    };
    if (walker::foot_is_out(the_vehicle))
        for (u32 step = walker::MOST_LAST_POSES - 1; step > 0; step--)
            copy(walker::last_pose(the_vehicle, step), walker::last_pose(the_vehicle, step - 1));
    copy(walker::last_pose(the_vehicle, 0), poses_of(the_vehicle));
}

void kick_if_asked(u32 the_vehicle) {
    if (!(unit::buttons_held(vehicle::driver(the_vehicle)) & unit::FIRE_BUTTON) || walker::kicks(the_vehicle)) return;
    walker::kicks.set(the_vehicle, 1);
    walker::has_hit.set(the_vehicle, 0);
    mem_write32(WHICH_KICK, ~mem_read32(WHICH_KICK));
    LEGS_OF_WALKER.begin(the_vehicle, walker::KICKING_LEG, mem_read32(WHICH_KICK) ? walker::KICK : walker::OTHER_KICK, STANDS_AGAIN, FORWARDS);
}

// ---------------------------------------------------------------- the parts of step_kick()
// The frames of each kick in which the foot hits, and which of the places on its legs that foot is
struct Kick { walker::Move move; u16 from, to; u32 foot; };
constexpr Kick KICKS[] = {{walker::KICK, 61, 64, 0}, {walker::OTHER_KICK, 76, 80, 0}, {walker::KICK_3, 118, 120, 1}, {walker::KICK_4, 145, 148, 2}};

u32 place_of_foot(u32 the_vehicle, const Kick& kick) { return the_vehicle + vehicle::LEG_PLACES + position::SIZE * kick.foot; }

const Kick* kick_of(u32 the_vehicle) {
    for (const Kick& kick : KICKS)
        if (walker::moves(the_vehicle, walker::KICKING_LEG) == kick.move) return &kick;
    return nullptr;
}

void count_steps_up(u32 the_vehicle) {
    const u32 move = walker::moves(the_vehicle, walker::LEGS);
    const s32 steps = move == walker::GETS_UP ? walker::getting_up(the_vehicle) + 1 : move == walker::CROUCHES ? -1 : 0;
    walker::getting_up.set(the_vehicle, (s16)steps);
}

void hit_with_foot(CPU* c, u32 the_vehicle, u32 place) {
    constexpr u32 KINDS = 1u << KIND_UNIT | 1u << KIND_CRATE | 1u << KIND_VEHICLE | 1u << KIND_SCENERY;
    const u32 foot = the_vehicle + walker::FOOT;
    const StackRoom list(c, TOUCHES_MOST * 4);
    call_game(c, ROUTINE_BODY_MOVE, foot, place);
    const u32 count = call_game(c, ROUTINE_FIND_TOUCHED, KINDS, foot, list.address());
    vehicle::ramming.set(the_vehicle, vehicle::RAMS_HARD);
    for (u32 i = 0; i < count; i++) {
        const u32 one = mem_read32(list.address() + 4 * i);
        if (one == the_vehicle) continue;
        call_method(c, one, IS_HIT, the_vehicle);
        walker::has_hit.set(the_vehicle, 1);
    }
    vehicle::ramming.set(the_vehicle, 0);
}

void shake_picture(u32 the_unit) {
    constexpr u16 STEPS = 10, HOW_MUCH = 40;
    const u32 its_view = the_unit ? unit::view(the_unit) : 0, its_camera = its_view ? view::camera(its_view) : 0;
    if (!its_camera) return;
    camera::shaking_steps.set(its_camera, STEPS);
    camera::shaking.set(its_camera, HOW_MUCH);
}

// The first kick stamps on the ground when that is near
void stamp(CPU* c, u32 the_vehicle, u32 place) {
    constexpr s32 NEAR = 1200;
    constexpr u32 CRATER = 1000, DEPTH = 2800, HURTS = 200, RING = 600, KIND_OF_RING = 2;
    const s32 height = vector_at(place).y - (s32)call_game(c, ROUTINE_GROUND_HEIGHT, place);
    if (height >= NEAR || height <= -NEAR) return;
    walker::has_hit.set(the_vehicle, 1);
    call_game(c, ROUTINE_CRATER, place, CRATER, DEPTH, HURTS);
    call_game(c, ROUTINE_RING_OF_LIGHT, call_game(c, ROUTINE_NEW_SPARK), place, RING, KIND_OF_RING);
    shake_picture(vehicle::driver(the_vehicle));
}

void sound_of_hit(CPU* c, u32 the_vehicle) {
    constexpr u32 THUD = 12, WHICH_OF_WEAPON = 2;
    const u32 place = the_vehicle + vehicle::POSITION;
    call_game(c, ROUTINE_SHOOT, the_vehicle);
    call_game(c, ROUTINE_START_SOUND, THUD, place, LOUDNESS);
    const u32 number = weapon::number(weapon::type(vehicle::weapon(the_vehicle)));
    call_game(c, ROUTINE_WEAPON_SOUND, WHICH_OF_WEAPON, place, LOUDNESS, number);
}

}  // namespace

// ------------------------------------------------------------------ how it begins and ends
// GAME 800FDFEC. in: the record, its number, a place. out: the record
u32 make_walker(CPU* c) {
    constexpr u32 A_WALKER = 26, ANOTHER = 83;   // the numbers of those whose weapon is on their body
    constexpr u16 RADIUS = 356, HEIGHT = 1024;
    constexpr s16 HOLDS = shots::ONE;
    const u32 the_vehicle = c->r[4], its_body = the_vehicle + vehicle::BODY;
    call_game(c, ROUTINE_MAKE_HOVER, the_vehicle, c->r[5], c->r[6]);
    vehicle::routines.set(the_vehicle, WALKER_ROUTINES);
    make_foot(c, the_vehicle);
    make_round(its_body, body::PILLAR, RADIUS);
    body::pillar_height.set(its_body, HEIGHT);
    call_game(c, ROUTINE_BODY_MIDDLE, its_body, MIDDLE_OF_BODY);
    walker::moves.set(the_vehicle, walker::KICKING_LEG, walker::STANDS);
    walker::getting_up.set(the_vehicle, -1);
    walker::driven_steps.set(the_vehicle, 0);
    walker::has_hit.set(the_vehicle, 0);
    walker::kicks.set(the_vehicle, 0);
    walker::foot_is_out.set(the_vehicle, 0);
    walker::faced_at_brake.set(the_vehicle, 0);
    LEGS_OF_WALKER.begin(the_vehicle, walker::LEGS, walker::CROUCHES, GOES_ON, FORWARDS);
    set_grip(the_vehicle, {HOLDS, HOLDS, NEVER_SLIDES, NEVER_SLIDES});
    const u16 number = (u16)vehicle::number(the_vehicle);
    if (number == A_WALKER || number == ANOTHER) set_muzzle(the_vehicle);
    return the_vehicle;
}

// GAME 800FE1AC (END). in: the vehicle, shots::FREE_ITS_PLACE or 0
void end_walker(CPU* c) {
    constexpr u32 KEEPS_ITS_PLACE = 2;           // the foot is a part of the vehicle's own record
    const u32 the_vehicle = c->r[4];
    vehicle::routines.set(the_vehicle, WALKER_ROUTINES);
    call_game(c, ROUTINE_LEAVE_BATTLE, the_vehicle);
    call_game(c, ROUTINE_BODY_END, the_vehicle + walker::FOOT, KEEPS_ITS_PLACE);
    end_as(c, WALKER_ROUTINES, ROUTINE_END_HOVER);
}

// ------------------------------------------------------------------ its legs
// GAME 800FE7C8. in: the vehicle, the move (walker::Move), which part does it (walker::Part), whether it goes on at its end;
// on the stack, whether it goes forwards
void begin_move(CPU* c) {
    LEGS_OF_WALKER.begin(c->r[4], (walker::Part)(c->r[6] & 0xFFFF), c->r[5], (AtTheEnd)c->r[7], (Direction)mem_read32(c->r[29] + 16));
}

// GAME 800FE85C: a frame on, and its legs as they are in it. in: the vehicle
void step_moves(CPU* c) {
    const u32 the_vehicle = c->r[4];
    for (const walker::Part part : {walker::LEGS, walker::KICKING_LEG}) {
        const u32 move = walker::moves(the_vehicle, part);
        LEGS_OF_WALKER.step(the_vehicle, part);
        if (part == walker::KICKING_LEG && move == walker::STANDS) continue;     // that leg does as the other move has it
        call_game(c, ROUTINE_POSE, mem_read32(POSES_AT), walker::frame(the_vehicle, part), poses_of(the_vehicle), mem_read16(PARTS_THAT_MOVE + 2 * move));
    }
}

// GAME 800FE49C (PLACE_PARTS): what its legs do, by themselves or as its driver wants. in: the vehicle
void move_legs(CPU* c) {
    const u32 the_vehicle = c->r[4];
    sound_of_legs(c, the_vehicle);
    remember_pose(the_vehicle);
    if (vehicle::driver(the_vehicle)) {
        LEGS_OF_WALKER.move_as_driven(the_vehicle);
        kick_if_asked(the_vehicle);
    } else {
        LEGS_OF_WALKER.crouch(the_vehicle);
    }
    call_game(c, ROUTINE_STEP_MOVES, the_vehicle);
    call_game(c, ROUTINE_STEP_KICK, the_vehicle);
}

// GAME 800FEA10: while the foot of a kick is out it hits what it touches, once in each kick. in: the vehicle
void step_kick(CPU* c) {
    constexpr u16 STAMPS = 63;                   // the frame of KICK in which it does
    const u32 the_vehicle = c->r[4];
    count_steps_up(the_vehicle);
    const Kick* const kick = kick_of(the_vehicle);
    const u16 frame = walker::frame(the_vehicle, walker::KICKING_LEG);
    if (!kick) walker::kicks.set(the_vehicle, 0);
    walker::foot_is_out.set(the_vehicle, kick && frame >= kick->from && frame <= kick->to);
    if (!walker::foot_is_out(the_vehicle) || walker::has_hit(the_vehicle)) return;
    hit_with_foot(c, the_vehicle, place_of_foot(the_vehicle, *kick));
    if (kick->move == walker::KICK && frame == STAMPS) stamp(c, the_vehicle, place_of_foot(the_vehicle, *kick));
    if (walker::has_hit(the_vehicle)) sound_of_hit(c, the_vehicle);
}

}  // namespace vehicles_ours
