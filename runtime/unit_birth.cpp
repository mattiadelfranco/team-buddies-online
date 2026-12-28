// unit_birth.cpp - the rewrite's units family: a new unit, before it is given its type, its team and its place.
#include "game_records.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_MAKE_THING = ra(0x800757DCu);      // (a record, is it in the battle): what all things have, at rest
const u32 ROUTINE_MAKE_MIND = ra(0x800CCA4Cu);       // (a mind): without orders
const u32 ROUTINE_START_MIND = ra(0x800CCA78u);      // (a mind, its unit): it begins to think
const u32 ROUTINE_SET_CONTROL = ra(0x80057FB4u);     // (a unit, unit::BY_PLAYER or BY_COMPUTER, 0)
const u32 ROUTINE_NEW_DRAWN = ra(0x800ADA68u);       // () -> the record of what is drawn for a thing (figure)
const u32 ROUTINE_MAKE_DRAWN = ra(0x800ADAD8u);      // (that record, for which ThingKind, which of that kind)
const u32 ROUTINE_BODY_OFFSET = ra(0x8007E978u);     // (a body, -> the way from the thing's position to its middle)
const u32 ROUTINE_NEW_BONES = ra(0x800ADF94u);       // () -> the bones of an animated figure, all at rest
const u32 ROUTINE_MEASURE_BODY = ra(0x800E32D8u);    // (a unit_type, a unit of it): notes how big its body is, if no other has told
const u32 ROUTINE_SQUARE_PLACE = ra(0x800E939Cu);    // (a stacking pad, -> the middle of one of its squares, which)
const u32 ROUTINE_NEW_PLACED_UNIT = ra(0x80071440u); // (a type) -> a new unit of the level's own
const u32 ROUTINE_JOIN_AS_PLACED = ra(0x800E31FCu);  // (a unit, the number of a team): it gets all that a placed unit of that team has
const u32 ROUTINE_NEAREST_ROUTE = ra(0x80082088u);   // (-> a place) -> the round that begins nearest to it
const u32 ROUTINE_FREE_RETURN = ra(0x800E38C0u);     // (a unit_return): its place in the list can be taken again
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);      // () -> the record of a new effect, 0 when there are too many
const u32 ROUTINE_RANDOM = ra(0x80020984u);
const u32 ROUTINE_FLASH = ra(0x80076790u);           // (a thing, 0 it does not, 0)
const u32 UNIT_TYPES = ra(0x80119B00u);              // -> the numbers of each type (unit_type)
const u32 ROUTINES_OF_A_BUDDY = ra(0x80051E34u);     // the table of routines (own_routine) of a unit of the teams
const u32 WAY_TO_MIDDLE = ra(0x80051DB4u);           // a position: half the height of a new unit's body, upwards

constexpr s16 WHOLE = 4096;                          // 1, in a matrix and for a sine
constexpr u16 NONE_YET = 0xFFFF;
constexpr u32 FIRST_TYPE = 1;                        // the type it has until it is given one; so has its picture

void make_upright(const Fields<s16>& turn, u32 buddy) {
    for (u32 i = 0; i < turn.count; i++) turn.set(buddy, i, i % 4 == 0 ? WHOLE : 0);
}

// ---------------------------------------------------------------- one part after the other
void begin_in_battle(u32 buddy) {
    unit::team.set(buddy, 0);
    unit::type.set(buddy, 0);
    unit::view.set(buddy, 0);
    unit::effect_flags.set(buddy, 0);
    unit::state_flags.set(buddy, unit::ALL_SHOWN);
    unit::route.set(buddy, 0);
    unit::route_place.set(buddy, NONE_YET);
    unit::route_way.set(buddy, 1);
}

void begin_with_empty_hands(u32 buddy) {
    constexpr u16 AMMO = 100;
    unit::ammo.set(buddy, AMMO);
    unit::in_hand.set(buddy, 0);
    unit::carries.set(buddy, 0);
    unit::holds_up.set(buddy, 0);
    unit::grabbed.set(buddy, 0);
    unit::held_by.set(buddy, 0);
    unit::struggle.set(buddy, 0);
    unit::vehicle.set(buddy, 0);
    unit::seat_wanted.set(buddy, unit::NO_SEAT);
}

void begin_looking_ahead(u32 buddy) {
    make_upright(unit::body_turn, buddy);
    make_upright(unit::aim_tilt, buddy);
    const Flat facing = direction_at((u32)unit::facing(buddy));
    unit::facing_sine.set(buddy, (s16)facing.x);
    unit::facing_cosine.set(buddy, (s16)facing.z);
    unit::tilt_sine.set(buddy, 0);
    unit::tilt_cosine.set(buddy, WHOLE);
    unit::target.set(buddy, 0);
    unit::aim_returns.set(buddy, 0);
}

void begin_at_rest(u32 buddy) {
    unit::push.set(buddy, 0);
    clear_vector(unit::thrown_x.at(buddy));
    unit::thrown_how.set(buddy, 0);
    unit::stands_on.set(buddy, 0);
    unit::buttons_held.set(buddy, 0);
    unit::buttons_pressed.set(buddy, 0);
    unit::walk_x.set(buddy, 0);
    unit::walk_z.set(buddy, 0);
    for (u32 axis = 0; axis < unit::lean.count; axis++) {
        unit::lean.set(buddy, axis, 0);
        unit::lean_speed.set(buddy, axis, 0);
    }
}

void begin_without_a_move(u32 buddy) {
    for (u32 part = 0; part < unit::PARTS; part++) {
        unit::busy.set(buddy, part, 0);
        unit::busy_next.set(buddy, part, 0);
        unit::clip.set(buddy, part, 0);
        unit::walk.set(buddy, part, 0);
        unit::frame.set(buddy, part, 0);
        unit::frame_first.set(buddy, part, 0);
        unit::frame_last.set(buddy, part, 0);
        unit::forwards.set(buddy, part, 1);
    }
    unit::gait_number.set(buddy, 0);
}

void begin_unhurt(u32 buddy) {
    unit::unseen_steps.set(buddy, 0);
    unit::stunned_steps.set(buddy, 0);
    unit::dizzy.set(buddy, 0);
    unit::blink_steps.set(buddy, 0);
    unit::hurt_shown.set(buddy, 0);
    unit::pain_steps.set(buddy, 0);
    unit::swollen.set(buddy, 0);
    unit::struck_by.set(buddy, 0);
    unit::not_hit_steps.set(buddy, 0);
}

void begin_silent(u32 buddy) {
    unit::said.set(buddy, 0);
    unit::said_which.set(buddy, 0);
    unit::long_sound.set(buddy, 0);
    unit::tell_toy_steps.set(buddy, 0);
}

// Nothing is known of what these are for
void clear_the_rest(u32 buddy) {
    unit::half_192.set(buddy, NONE_YET);
    unit::takes_nothing.set(buddy, 0);
    unit::word_248.set(buddy, 0);
    ground_end::shape.set(buddy + unit::FOLLOWS, 0);
    ground_end::direction.set(buddy + unit::FOLLOWS, 0);
    unit::word_884.set(buddy, 0);
}

// What only a Buddy has: an animal's record goes on in its own way
void begin_what_buddies_have(u32 buddy) {
    constexpr u8 LONG_AGO = 255;
    constexpr u16 NO_TAUNT_YET = 32000;
    unit::facing_wanted.set(buddy, unit::facing(buddy));
    for (u32 hand = 0; hand < unit::hands.count; hand++) unit::hands.set(buddy, hand, 0);
    clear_vector(buddy + unit::CARRIED_AT);
    unit::has_shouted.set(buddy, 0);
    unit::alive_steps.set(buddy, 0);
    unit::scared_steps.set(buddy, 0);
    unit::last_attacker.set(buddy, 0);
    unit::attack_voice.set(buddy, 0);
    unit::attack_age.set(buddy, LONG_AGO);
    unit::last_taunt.set(buddy, NO_TAUNT_YET);
    unit::shield_sound.set(buddy, 0);
}

// The ground under a unit that is nowhere yet: how it takes its feet stays from here, the kind of ground does not. The game
// asks for that before the unit has lost the power-up of who had its place in the list before
void begin_on_no_ground(CPU* c, u32 buddy) {
    find_footing_on_ground(c, buddy);
    unit::ground.set(buddy, 0);
    unit::powerup.set(buddy, -1);
}

void give_picture(CPU* c, u32 buddy) {
    const u32 picture = call_game(c, ROUTINE_NEW_DRAWN);
    figure::model.set(picture, 0);
    c->r[6] = FIRST_TYPE;
    call_game(c, ROUTINE_MAKE_DRAWN, picture, KIND_UNIT);
    figure::bones.set(picture, 0);
    unit::skeleton.set(buddy, picture);
}

// ---------------------------------------------------------------- its bones
enum BoneUse { FIRST_HAND, SECOND_HAND, BACK, FINGERS, FIRST_FOOT, SECOND_FOOT };
struct NamedBone { const char* name; BoneUse use; };
constexpr NamedBone NAMED_BONES[] = {
    {"bone_palm_l", FIRST_HAND}, {"l_palm_bone", FIRST_HAND}, {"l_wing", FIRST_HAND},
    {"bone_palm_r", SECOND_HAND}, {"r_palm_bone", SECOND_HAND}, {"r_wing", SECOND_HAND},
    {"bone_back", BACK}, {"backbone", BACK}, {"back_bone", BACK},
    {"bone_fing_r", FINGERS}, {"r_fingers_bone", FINGERS}, {"bone_fing_l", FINGERS}, {"l_fingers_bone", FINGERS},
    {"bone_toes_l", FIRST_FOOT}, {"bone_toes_r", SECOND_FOOT},
};

bool begins_with(u32 text, const char* start) {
    for (; *start; start++, text++)
        if (mem_read8(text) != (u8)*start) return false;
    return true;
}

const NamedBone* known_bone(u32 name) {
    for (const NamedBone& known : NAMED_BONES)
        if (begins_with(name, known.name)) return &known;
    return nullptr;
}

// -> whether the bone moves with the upper part of the body
bool note_bone(u32 buddy, u32 part, u32 number, BoneUse use) {
    switch (use) {
    case FIRST_HAND: case SECOND_HAND:
        unit::hands.set(buddy, use == SECOND_HAND, part);
        unit::striking_bones.set(buddy, use == SECOND_HAND, (u16)number);
        return true;
    case BACK: unit::back_bone.set(buddy, (u16)number); return true;
    case FINGERS: return true;
    case FIRST_FOOT: unit::striking_bones.set(buddy, 2, (u16)number); return false;
    case SECOND_FOOT: unit::striking_bones.set(buddy, 3, (u16)number); return false;
    }
    return false;
}

// ---------------------------------------------------------------- coming back
u32 random_below(CPU* c, u32 power_of_two) { return call_game(c, ROUTINE_RANDOM) & (power_of_two - 1); }

// A puff, blue or yellow, somewhere over the place it stands at
void show_puff_of_return(CPU* c, u32 buddy) {
    constexpr u32 PUFF = 6, BLUE = 0xB0B080, YELLOW = 0x80B0B0, DARK = 0x3F3F3F;
    call_game(c, ROUTINE_RANDOM);                    // the game draws a number here and does not use it
    const u32 colour = random_below(c, 2) ? BLUE | random_below(c, 128) : YELLOW | random_below(c, 128) << 16;
    const u32 effect = call_game(c, ROUTINE_NEW_EFFECT), size = 120 + random_below(c, 64);
    const u32 shown = show_cloud(c, effect, unit::x.at(buddy), 0, {PUFF, size, colour, colour >> 2 & DARK});
    if (shown) position::y.set(shown, (s16)(position::y(shown) - random_below(c, 512)));
}

void copy_place(u32 to, u32 from) {
    position::first_half.set(to, position::first_half(from));
    position::second_half.set(to, position::second_half(from));
}

void come_back_at_place(u32 buddy, u32 place) {
    constexpr s16 FLAT_ON_GROUND = -3840;            // it swings up from there
    copy_place(buddy + unit::POSITION, place);
    copy_place(buddy + unit::PLACED_AT, place);
    unit::lean.set(buddy, unit::LEAN_UP, FLAT_ON_GROUND);
    unit::lean_speed.set(buddy, unit::LEAN_UP, 0);
}

}  // namespace

void begin_any_unit(CPU* c, u32 one, u32 in_battle) {
    const u32 mind = one + unit::MIND;
    call_game(c, ROUTINE_MAKE_THING, one, in_battle);
    call_game(c, ROUTINE_MAKE_MIND, mind);
    begin_in_battle(one);
    begin_with_empty_hands(one);
    begin_looking_ahead(one);
    begin_at_rest(one);
    begin_without_a_move(one);
    begin_unhurt(one);
    begin_silent(one);
    clear_the_rest(one);
    begin_on_no_ground(c, one);
    if (!in_battle) return;
    call_game(c, ROUTINE_START_MIND, mind, one);
    unit::type.set(one, mem_read32(UNIT_TYPES + 4 * FIRST_TYPE));
}

void give_body_size(u32 one) {
    constexpr u16 RADIUS = 113, HEIGHT = 512;
    const u32 body = one + unit::BODY;
    body::shape.set(body, body::PILLAR);
    body::radius.set(body, RADIUS);
    body::radius_squared.set(body, RADIUS * RADIUS);
    body::pillar_height.set(body, HEIGHT);
}

void give_body(CPU* c, u32 one) {
    give_body_size(one);
    call_game(c, ROUTINE_BODY_OFFSET, one + unit::BODY, WAY_TO_MIDDLE);
}

// ---------------------------------------------------------------- the routines
// ENG 8005EFA8 (a record of a unit, 1: it is in the battle) -> the same: makes a unit of it, a Buddy without type or team
bool unit_begin(CPU* c) {
    const u32 buddy = c->r[4], in_battle = c->r[5];
    begin_any_unit(c, buddy, in_battle);
    begin_what_buddies_have(buddy);
    powerup_drop(buddy);                             // the port's own power-ups
    unit::routines.set(buddy, ROUTINES_OF_A_BUDDY);
    unit::body_flags.set(buddy, unit::body_flags(buddy) | unit::ON_FOOT);
    c->r[6] = 0;
    call_game(c, ROUTINE_SET_CONTROL, buddy, unit::BY_PLAYER);
    give_picture(c, buddy);
    give_body(c, buddy);
    c->r[6] = 0;
    call_game(c, ROUTINE_FLASH, buddy, 0);
    unit::state_flags.set(buddy, unit::state_flags(buddy) | unit::JUST_BORN);
    c->r[2] = buddy;
    return true;
}

// ENG 8005D5F4 (unit with a picture): finds the bones it takes, strikes and is turned by, by their names in its model, and
// which of all of them move with the upper part of its body; the others are its legs'
bool unit_find_bones(CPU* c) {
    const u32 buddy = c->r[4], its_mesh = model::mesh(figure::model(unit::skeleton(buddy)));
    const u32 count = (u32)(s32)mesh::part_count(its_mesh);
    u32 upper = 0;
    for (u32 number = 0; number < count; number++) {
        const u32 part = mesh::parts(its_mesh) + number * mesh_part::SIZE;
        const NamedBone* known = known_bone(part + mesh_part::NAME);
        if (known && note_bone(buddy, part, number, known->use)) upper |= 1u << number;
    }
    unit::bones.set(buddy, unit::UPPER, upper);
    unit::bones.set(buddy, unit::LEGS, ((1u << count) - 1) & ~upper);
    return true;
}

// ENG 8005AC4C (unit): its picture is made anew, as its type now has it, with nothing it is in the middle of
bool unit_new_picture(CPU* c) {
    const u32 buddy = c->r[4], type = unit::type(buddy);
    if (unit::skeleton(buddy)) free_picture(c, unit::skeleton(buddy));
    const u32 picture = call_game(c, ROUTINE_NEW_DRAWN), kind = kind_of(c, buddy);
    figure::model.set(picture, 0);
    figure::bones.set(picture, 0);
    const bool has_own_number = unit_type::model(type) == unit_type::NOTHING;
    c->r[6] = has_own_number ? (u16)unit_type::number(type) : (u16)unit_type::model(type);
    call_game(c, ROUTINE_MAKE_DRAWN, picture, kind);
    unit::skeleton.set(buddy, picture);
    figure::bones.set(picture, call_game(c, ROUTINE_NEW_BONES));
    for (u32 part = 0; part < unit::PARTS; part++) {
        unit::busy.set(buddy, part, 0);
        unit::busy_next.set(buddy, part, 0);
        unit::frame.set(buddy, part, -1);
    }
    call_own(c, buddy, own_routine::FIND_BONES);
    call_game(c, ROUTINE_MEASURE_BODY, type, buddy);
    return true;
}

// ENG 8005469C (unit, team): it is of that team, and stands on its pad; without a pad in the middle of the map
bool unit_set_team(CPU* c) {
    constexpr u32 MIDDLE_SQUARE = 4;                 // of the pad's three by three
    const u32 buddy = c->r[4], its_team = c->r[5], its_pad = team::pad(its_team);
    unit::team.set(buddy, its_team);
    clear_vector(buddy + unit::POSITION);
    c->r[6] = MIDDLE_SQUARE;
    if (its_pad) call_game(c, ROUTINE_SQUARE_PLACE, its_pad, buddy + unit::POSITION);
    return true;
}

// ENG 8005EDA0 (unit_return): a unit the level placed is back where it was, on the round that begins nearest to there. If
// there are too many units it does not come any more
bool unit_come_back(CPU* c) {
    constexpr u32 PUFFS = 8;
    const u32 waiting = c->r[4], number = unit_return::type(waiting);
    if (const u32 buddy = call_game(c, ROUTINE_NEW_PLACED_UNIT, number)) {
        const u32 type = mem_read32(UNIT_TYPES + 4 * number);
        unit::type.set(buddy, type);
        unit::life.set(buddy, (s16)unit_type::life(type));
        call_game(c, ROUTINE_JOIN_AS_PLACED, buddy, unit_return::team(waiting));
        come_back_at_place(buddy, waiting + unit_return::POSITION);
        unit::route.set(buddy, call_game(c, ROUTINE_NEAREST_ROUTE, waiting + unit_return::POSITION));
        unit::route_place.set(buddy, 0);
        for (u32 i = 0; i < PUFFS; i++) show_puff_of_return(c, buddy);
    }
    call_game(c, ROUTINE_FREE_RETURN, waiting);
    return true;
}
