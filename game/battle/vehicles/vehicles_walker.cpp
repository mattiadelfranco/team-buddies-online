// vehicles_walker.cpp - the rewrite, family OURS_VEHICLES: the walker, a vehicle on two legs: how it begins and ends, what
// its legs do, and its kick.
//
// To its driver it is a hovercraft (vehicles_hover.cpp). Its legs are only drawn: a move at a time from a file of poses, one
// for the legs and one over it for the leg that kicks (vehicles_legs.cpp). What the kick hits is a ball that goes where that foot is.
//
// Each routine here stands for one of the game's (recomp/vehicles_ours.inc) and leaves the same memory.
#include "game/battle/memory/lists.h"
#include "game/battle/models/figures.h"
#include "game/battle/physics/physics.h"
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/effects/effects.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/map/ground.h"
#include "game/data/vehicle_numbers.h"
#include "vehicles.h"

namespace vehicles_ours {
using shots::Vector;
using shots::vector_at;

namespace {

const u32 WALKER_ROUTINES = ra(0x800C7184u);
const u32 POSES_AT = ra(0x8011A518u);             // -> the file of its poses
const u32 WHICH_KICK = ra(0x8011989Cu);           // each kick turns all its bits over; it begins as 1, so it is never 0

u32 poses_of(u32 the_vehicle) { return the_vehicle + vehicle::LEG_FRAMES; }

// ---------------------------------------------------------------- the parts of make_walker()
void make_foot(u32 the_vehicle) {
    constexpr u16 RADIUS = 512;
    const u32 foot = the_vehicle + walker::FOOT;
    physics::make_new(foot);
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
void sound_of_legs(u32 the_vehicle) {
    constexpr u32 SWISH = 14;
    constexpr u16 KICKS_OUT = 61;                // the frame
    LEGS_OF_WALKER.sound_of_steps(the_vehicle);
    if (walker::frame(the_vehicle, walker::KICKING_LEG) == KICKS_OUT)
        sounds::play_of_vehicle(SWISH, the_vehicle + vehicle::POSITION);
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
    physics::put_middle_at(foot, place);
    const std::vector<u32> touched = physics::things_touching(KINDS, foot);
    vehicle::ramming.set(the_vehicle, vehicle::RAMS_HARD);
    for (const u32 one : touched) {
        if (one == the_vehicle) continue;
        call_own(c, one, IS_HIT, the_vehicle);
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
void stamp(u32 the_vehicle, u32 place) {
    constexpr s32 NEAR = 1200;
    constexpr u32 RING = 600;
    constexpr s32 CRATER = 1000, DARK = 2800, DEEP = 200;
    const Vector foot = vector_at(place);
    const s32 height = foot.y - terrain::height_at(foot.x, foot.z);
    if (height >= NEAR || height <= -NEAR) return;
    walker::has_hit.set(the_vehicle, 1);
    terrain::make_crater(foot, CRATER, DARK, DEEP);
    effects::make_glow_at(effects::take_small_effect(), place, RING, effects::FLAT);
    shake_picture(vehicle::driver(the_vehicle));
}

void sound_of_hit(CPU* c, u32 the_vehicle) {
    constexpr u32 THUD = 12;
    const u32 place = the_vehicle + vehicle::POSITION;
    bodies::fire(c, the_vehicle);
    sounds::play_of_vehicle(THUD, place);
    const u32 number = weapon::number(weapon::type(vehicle::weapon(the_vehicle)));
    sounds::play_of_weapon(sounds::HIT, place, number);
}

}  // namespace

// ------------------------------------------------------------------ how it begins and ends
u32 make_walker(CPU* c, u32 the_vehicle, u32 number, u32 place) {
    constexpr u32 A_WALKER = 26, ANOTHER = 83;   // the numbers of those whose weapon is on their body
    constexpr u16 RADIUS = 356, HEIGHT = 1024;
    constexpr s16 HOLDS = shots::ONE;
    const u32 its_body = the_vehicle + vehicle::BODY;
    make_hover(c, the_vehicle, number, place);
    vehicle::routines.set(the_vehicle, WALKER_ROUTINES);
    make_foot(the_vehicle);
    make_round(its_body, body::PILLAR, RADIUS);
    body::pillar_height.set(its_body, HEIGHT);
    physics::set_offset(its_body, vector_of(vehicle_numbers().middle_of_walker));
    walker::moves.set(the_vehicle, walker::KICKING_LEG, walker::STANDS);
    walker::getting_up.set(the_vehicle, -1);
    walker::driven_steps.set(the_vehicle, 0);
    walker::has_hit.set(the_vehicle, 0);
    walker::kicks.set(the_vehicle, 0);
    walker::foot_is_out.set(the_vehicle, 0);
    walker::faced_at_brake.set(the_vehicle, 0);
    LEGS_OF_WALKER.begin(the_vehicle, walker::LEGS, walker::CROUCHES, GOES_ON, FORWARDS);
    set_grip(the_vehicle, {HOLDS, HOLDS, NEVER_SLIDES, NEVER_SLIDES});
    if (number == A_WALKER || number == ANOTHER) set_muzzle(the_vehicle);
    return the_vehicle;
}

// END
void end_walker(CPU* c, u32 the_vehicle, bool free_its_place) {
    vehicle::routines.set(the_vehicle, WALKER_ROUTINES);
    lists::take_out_of_battle(c, the_vehicle);
    physics::end_body(the_vehicle + walker::FOOT, false);
    end_as(c, the_vehicle, WALKER_ROUTINES, end_hover, free_its_place);
}

// ------------------------------------------------------------------ its legs
// A frame on, and its legs as they are in it.
void step_moves(CPU* c, u32 the_vehicle) {
    for (const walker::Part part : {walker::LEGS, walker::KICKING_LEG}) {
        const u32 move = walker::moves(the_vehicle, part);
        LEGS_OF_WALKER.step(the_vehicle, part);
        if (part == walker::KICKING_LEG && move == walker::STANDS) continue;     // that leg does as the other move has it
        figures::pose_bones(c, mem_read32(POSES_AT), walker::frame(the_vehicle, part), poses_of(the_vehicle), vehicle_numbers().walker_parts[move]);
    }
}

// PLACE_PARTS: what its legs do, by themselves or as its driver wants.
void move_legs(CPU* c, u32 the_vehicle) {
    sound_of_legs(the_vehicle);
    remember_pose(the_vehicle);
    if (vehicle::driver(the_vehicle)) {
        LEGS_OF_WALKER.move_as_driven(the_vehicle);
        kick_if_asked(the_vehicle);
    } else {
        LEGS_OF_WALKER.crouch(the_vehicle);
    }
    step_moves(c, the_vehicle);
    step_kick(c, the_vehicle);
}

// While the foot of a kick is out it hits what it touches, once in each kick.
void step_kick(CPU* c, u32 the_vehicle) {
    constexpr u16 STAMPS = 63;                   // the frame of KICK in which it does
    count_steps_up(the_vehicle);
    const Kick* const kick = kick_of(the_vehicle);
    const u16 frame = walker::frame(the_vehicle, walker::KICKING_LEG);
    if (!kick) walker::kicks.set(the_vehicle, 0);
    walker::foot_is_out.set(the_vehicle, kick && frame >= kick->from && frame <= kick->to);
    if (!walker::foot_is_out(the_vehicle) || walker::has_hit(the_vehicle)) return;
    hit_with_foot(c, the_vehicle, place_of_foot(the_vehicle, *kick));
    if (kick->move == walker::KICK && frame == STAMPS) stamp(the_vehicle, place_of_foot(the_vehicle, *kick));
    if (walker::has_hit(the_vehicle)) sound_of_hit(c, the_vehicle);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/vehicles_ours.inc)
u32 make_walker(CPU* c) { return make_walker(c, c->r[4], c->r[5], c->r[6]); }                               // GAME 800FDFEC
void end_walker(CPU* c) { end_walker(c, c->r[4], shots::frees_place(c->r[5])); }                            // GAME 800FE1AC
void move_legs(CPU* c) { move_legs(c, c->r[4]); }                                                           // GAME 800FE49C
void begin_move(CPU* c) {   // GAME 800FE7C8
    LEGS_OF_WALKER.begin(c->r[4], (walker::Part)(c->r[6] & 0xFFFF), c->r[5], (AtTheEnd)c->r[7], (Direction)mem_read32(c->r[29] + 16));
}
void step_moves(CPU* c) { step_moves(c, c->r[4]); }                                                         // GAME 800FE85C
void step_kick(CPU* c) { step_kick(c, c->r[4]); }                                                           // GAME 800FEA10

}  // namespace vehicles_ours
