// species_four_legs.cpp - the rewrite, family OURS_SPECIES: animals on four legs: their body, their steps, their blows and
// what they carry on their back. What they do as those on two legs do is in species_animals.cpp.
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/models/figures.h"
#include "species.h"
#include <cstdlib>
#include <cstring>

namespace species {
namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_BODY_SIZE = ra(0x8007EBD0u);        // (a body, -> its three sides): of a box
const u32 ROUTINE_BODY_OFFSET = ra(0x8007E978u);      // (a body, -> the way from the thing's position to its middle)
const u32 ROUTINE_MOVE_BODY = ra(0x80080EF4u);        // (a body, -> where its middle comes)
const u32 ROUTINE_SHOW_STEAM = ra(0x8008D1DCu);       // (an effect, who gives it off, 0, 16) -> it, 0 none
const u32 ROUTINE_MAKE_BLAST = ra(0x8010DF64u);       // (a place of the list of shots, 1) -> an explosion
const u32 ROUTINE_MAKE_CRATER = ra(0x800AC1F0u);      // (-> a place, how wide, how deep, how much it hurts)
const u32 ROUTINE_BURST_OF_LIGHT = ra(0x800871F0u);   // (a small effect, how it looks, -> its place, its size, 0)
const u32 SHOT_TYPES = ra(0x8011A698u);               // for each row of PROJECTILES.BIN, -> the type made of it

// ---------------------------------------------------------------- its body
bool begins_with(u32 text, const char* start) {
    for (; *start; start++, text++)
        if (mem_read8(text) != (u8)*start) return false;
    return true;
}
bool is_text(u32 text, const char* whole) { return begins_with(text, whole) && !mem_read8(text + (u32)std::strlen(whole)); }

constexpr u32 LEFT_FRONT = 0, RIGHT_FRONT = 1, BACK = 2;       // its places in unit::striking_bones; what it carries is on the last

void note_bone(u32 one, u32 part, u16 number) {
    const u32 name = part + mesh_part::NAME;
    if (is_text(name, "r_front_hoof_bone")) {
        quadruped::front_hooves.set(one, RIGHT_FRONT, part);
        unit::striking_bones.set(one, RIGHT_FRONT, number);
    } else if (is_text(name, "l_front_hoof_bone")) {
        quadruped::front_hooves.set(one, LEFT_FRONT, part);
        unit::striking_bones.set(one, LEFT_FRONT, number);
    } else if (begins_with(name, "bone_back") || begins_with(name, "backbone") || is_text(name, "back_bone")) {
        unit::back_bone.set(one, number);
    } else if (is_text(name, "r_rear_hoof_bone")) {
        quadruped::rear_hooves.set(one, 0, part);
    } else if (is_text(name, "l_rear_hoof_bone")) {
        quadruped::rear_hooves.set(one, 1, part);
    } else if (begins_with(name, "exit")) {
        unit::striking_bones.set(one, BACK, number);
    }
}

s32 extent(u32 its_mesh, u32 axis) { return mesh::high_corner(its_mesh, axis) - mesh::low_corner(its_mesh, axis); }

// A box as large as its picture, with its middle where the middle of that is
void measure_body(CPU* c, u32 one, u32 its_mesh) {
    enum { WIDTH, HEIGHT, DEPTH };
    const u32 its_body = one + unit::BODY;
    const StackRoom room(c, position::SIZE);
    shots::write_vector(room.address(), {extent(its_mesh, WIDTH), std::abs(extent(its_mesh, HEIGHT)), extent(its_mesh, DEPTH)});
    body::shape.set(its_body, body::BOX);
    call_game(c, ROUTINE_BODY_SIZE, its_body, room.address());
    call_game(c, ROUTINE_MOVE_BODY, its_body, unit::x.at(one));
    shots::write_vector(room.address(), {0, position::y(its_mesh + mesh::MIDDLE), 0});
    call_game(c, ROUTINE_BODY_OFFSET, its_body, room.address());
}

// ---------------------------------------------------------------- its step
bool eats(u32 one) { return quadruped::deeds(one) & quadruped::EATS_CRATES; }

void eat_crate(CPU* c, u32 one) {
    constexpr u32 CRUMBS = 9;                         // an effect
    const u32 load = unit::carries(one);
    call_game(c, ROUTINE_EFFECT_AT, CRUMBS, crate::x.at(load));
    put_load_away(one);
    end_for_good(c, load);
    for (u32 part = 0; part < unit::PARTS; part++) unit::busy_next.set(one, part, 0);
    clear_flag(unit::state_flags, one, unit::HELPLESS);
}

void go_on_eating(CPU* c, u32 one) {
    if (!unit::carries(one) || !eats(one)) return;
    if (unit::frame(one, unit::UPPER) == quadruped::bite_frame(one)) return eat_crate(c, one);
    for (u32 part = 0; part < unit::PARTS; part++) unit::busy_next.set(one, part, activity::LIFT);
}

void show_blast(CPU* c, u32 place, u32 blast_type) {
    constexpr u32 CRATER_DEPTH = 0xE10, HURTS_A_DAMAGE = 10, LOOK = 4, NUMBER_OF_WEAPON = 85;
    const u32 reach = shot_type::reach(blast_type);
    call_game(c, ROUTINE_MAKE_CRATER, place, reach, CRATER_DEPTH, shot_type::damage(blast_type) * HURTS_A_DAMAGE);
    call_game(c, ROUTINE_BURST_OF_LIGHT, {call_game(c, ROUTINE_NEW_SPARK), LOOK, place, reach, 0});
    sounds::play_of_weapon(sounds::HIT, place, NUMBER_OF_WEAPON);
}

// Steam comes out of the nose of one species while it stands in its idle move
void puff(CPU* c, u32 one) {
    constexpr u32 STEAMS = 26, ITS_IDLE_MOVE = 12;
    constexpr u32 STEPS_BETWEEN = 8, LAST_PUFF = 24, UNKNOWN_16 = 16;
    constexpr Field<s16> height{36};                  // of the effect
    constexpr s16 OVER_ITS_FEET = -128;
    const u32 its_clip = unit::clip(one, unit::UPPER);
    if (type_number(one) != STEAMS || !its_clip) return;
    if (its_clip != find_clip(unit_type::moves(unit::type(one)), ITS_IDLE_MOVE, moveset::IDLE)) return;
    const u32 step = (u32)(unit::frame(one, unit::UPPER) - clip::first(its_clip));
    if (step % STEPS_BETWEEN || step > LAST_PUFF) return;
    if (const u32 steam = call_game(c, ROUTINE_SHOW_STEAM, call_game(c, ROUTINE_NEW_EFFECT), one, 0, UNKNOWN_16))
        height.set(steam, OVER_ITS_FEET);
}

// It explodes when its fuse has burnt as long as that of the explosion's own shots would
void burn_fuse(CPU* c, u32 one) {
    constexpr u32 ITS_BLAST = 80;                     // a row of PROJECTILES.BIN
    quadruped::fuse.set(one, quadruped::fuse(one) + 1);
    const u32 blast_type = mem_read32(SHOT_TYPES + 4 * ITS_BLAST), place = one + unit::POSITION;
    if (quadruped::fuse(one) <= shot_type::fuse(blast_type) || unit::state_flags(one) & unit::REMOVED) return;
    set_flag(unit::state_flags, one, unit::REMOVED);
    const u32 blast = call_game(c, ROUTINE_MAKE_BLAST, call_game(c, ROUTINE_TAKE_PLACE), 1);
    if (!blast) return;
    call_own(c, blast, shots::LAUNCH, blast_type, one);
    shots::copy_place(shot::place.at(blast, 0), place);
    shots::set_reach(blast, shot_type::reach(blast_type));
    call_game(c, ROUTINE_MOVE_BODY, blast + thing::BODY, place);
    show_blast(c, place, blast_type);
}

// Its step, whatever it walks into
void quadruped_round(CPU* c, u32 one) {
    constexpr u32 CRIES_BELOW = 10;                   // of 4096
    if ((random_number() & 0xFFF) < CRIES_BELOW) say(c, one, ANIMAL_CRY);
    go_on_eating(c, one);
    if (quadruped::deeds(one) & quadruped::BLOWS_UP) burn_fuse(c, one);
    call_game(c, ROUTINE_ROUND, one);
}

}  // namespace

// Its hooves, its back and the place for what it carries are found by their names in its model, and it gets a body as large
// as that is. All its bones move together
void four_find_bones(CPU* c, u32 one) {
    const u32 its_mesh = model::mesh(figure::model(unit::skeleton(one))), first_part = mesh::parts(its_mesh);
    const u32 count = (u32)(s32)mesh::part_count(its_mesh);
    for (u32 number = 0; number < count; number++) note_bone(one, first_part + number * mesh_part::SIZE, (u16)number);
    measure_body(c, one, its_mesh);
    unit::bones.set(one, unit::LEGS, 0);
    unit::bones.set(one, unit::UPPER, (1u << (count & 31)) - 1);
    for (u32 i = 0; i < unit::turned.count; i++) unit::turned.set(one, i, i % 4 == 0 ? shots::ONE : 0);
}

void four_step(CPU* c, u32 one) {
    const Vector ahead = {unit::turned(one, 2), unit::turned(one, 5), unit::turned(one, 8)};
    const Vector speed = {unit::speed_x(one), unit::speed_y(one), unit::speed_z(one)};
    quadruped::forward_speed.set(one, (s16)((product(speed.x, ahead.x) + product(speed.y, ahead.y) + product(speed.z, ahead.z)) >> 12));
    puff(c, one);
    quadruped_round(c, one);
    meet_things_on_four_legs(c, one);
}

// One without a species is gone at once
void quadruped_die(CPU* c, u32 one) {
    set_flag(unit::state_flags, one, unit::GONE);
    say(c, one, ANIMAL_DIES);
}

// The game asks the wrong way round whether it has a move for the next blow: one that has more than one always begins again
// with the first
u32 four_strike(CPU* c, u32 one) {
    const bool has_it = unit::next_blow(one) <= moveset::clips(unit_type::moves(unit::type(one)), moveset::KICK);
    if (is_late_for_next_blow(one) || has_it) unit::next_blow.set(one, 0);
    const u32 which = unit::next_blow(one);
    throw_blow(c, one, unit::striking_bones(one, LEFT_FRONT), unit::UPPER);
    say(c, one, STRIKES);
    unit::next_blow.set(one, which ^ 1);
    note_time_of_blow(one);
    return which == 0 ? activity::BLOW_1 : which == 1 ? activity::BLOW_2 : 0;
}

// Once with its back, then with both front hooves, as many times as it has moves for
u32 pack_animal_strike(CPU* c, u32 one) {
    constexpr u32 BLOWS = 3;
    constexpr u32 MOVES[BLOWS] = {activity::BLOW_1, activity::BLOW_2, activity::KICK};
    const u32 moves_it_has = moveset::clips(unit_type::moves(unit::type(one)), moveset::KICK);
    if (is_late_for_next_blow(one) || unit::next_blow(one) >= moves_it_has) unit::next_blow.set(one, 0);
    const u32 which = unit::next_blow(one);
    if (which == 0) throw_blow(c, one, unit::striking_bones(one, BACK), unit::UPPER);
    else if (which < BLOWS) throw_both(c, one, {unit::striking_bones(one, LEFT_FRONT), unit::striking_bones(one, RIGHT_FRONT)}, unit::UPPER);
    say(c, one, STRIKES);
    go_on_to_next_blow(one);
    return which < BLOWS ? MOVES[which] : 0;
}

// On its back, turned as that is in its move
void pack_animal_hold_load(CPU* c, u32 one) {
    constexpr u32 PLACE = 8, ANSWER = 16;             // of what write_pose_of_bone writes: angles, then a place
    const u32 load = unit::carries(one), back = unit::striking_bones(one, BACK);
    const StackRoom answer(c, ANSWER);
    u32 place = answer.at(PLACE);
    if (unit::busy(one, unit::UPPER)) {
        figures::write_pose_of_bone(c, pose_file_of(one), (u16)unit::frame(one, unit::UPPER), back, answer.address());
        shots::copy_place(load + unit::ANGLES, answer.address());
    } else {
        place = mesh_part::middle.at(mesh::parts(model::mesh(figure::model(unit::skeleton(one)))) + back * mesh_part::SIZE, 0);
    }
    shots::write_vector(load + unit::POSITION, shots::turned(unit::turned, one, shots::vector_at(place), shots::vector_at(one + unit::POSITION)));
}

// ---------------------------------------------------------------- still called by their addresses
void quadruped_step(CPU* c) { quadruped_round(c, c->r[4]); }                 // ENG 80067794
void four_find_bones(CPU* c) { four_find_bones(c, c->r[4]); }                // ENG 8006834C
void quadruped_die(CPU* c) { quadruped_die(c, c->r[4]); }                    // ENG 800686D8
void four_puff(CPU* c) { puff(c, c->r[4]); }                                 // ENG 80068724
void four_burn_fuse(CPU* c) { burn_fuse(c, c->r[4]); }                       // ENG 800687DC
void four_step(CPU* c) { four_step(c, c->r[4]); }                            // ENG 80068A24
u32 four_strike(CPU* c) { return four_strike(c, c->r[4]); }                  // ENG 80069128
u32 pack_animal_strike(CPU* c) { return pack_animal_strike(c, c->r[4]); }    // ENG 80069500
void pack_animal_hold_load(CPU* c) { pack_animal_hold_load(c, c->r[4]); }    // ENG 800697E4

}  // namespace species
