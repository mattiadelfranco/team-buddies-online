// scenery_step.cpp - the rewrite, family OURS_SCENERY: a step of the scenery, ENG 80091B0C once for each step of the battle.
#include "marks.h"
#include "scenery.h"

namespace scenery_ours {
namespace {

const u32 ROUTINE_WARM_STEP = ra(0x80076214u);   // (a thing): its warmth goes on towards that of the place it is in
const u32 ROUTINE_FLASH_STEP = ra(0x800768A0u);  // (a thing): one step of its flash after a hit -> 0: it does not flash
const u32 ROUTINE_LIFE_LEFT = ra(0x800768E4u);   // (a thing): the share of its life, of 4096
const u32 ROUTINE_EDGE_AT = ra(0x80080F24u);     // (a body, an angle): how far its edge is from its middle that way
const u32 NO_CHATTER = ra(0x8004D934u);          // not 0: the units say nothing by themselves, and sirens are quieter

// ---------------------------------------------------------------- falling
void fall(CPU* c, u32 one) {
    constexpr s32 GRAVITY = 10, COMES_TO_REST_BELOW = 10;
    scenery::speed_y.set(one, (s16)(scenery::speed_y(one) + GRAVITY));
    thing::y.set(one, (s16)(thing::y(one) + scenery::speed_y(one)));
    const s32 ground = ground_height(c, one + thing::POSITION);
    if (ground < thing::y(one)) {
        thing::y.set(one, (s16)ground);
        const s32 speed = scenery::speed_y(one);
        if (speed < COMES_TO_REST_BELOW) clear_flag(scenery::flags, one, scenery::FALLS);
        else scenery::speed_y.set(one, (s16)(-speed / 4));   // it bounces
    }
    shots::call_game(c, ROUTINE_BODY_FOLLOWS, one);
}

// ---------------------------------------------------------------- swinging
s16 halved(s32 speed) { return (s16)(speed / 2); }

// How something bent springs back, along one axis: the further it is bent the harder it is pulled, and each time it comes
// through the middle it loses half its speed
void swing(u32 one, u32 axis) {
    constexpr s32 AT_REST_BELOW = 32;
    const auto place = [&] { return (s32)scenery::bend(one, axis); };
    const auto speed = [&] { return (s32)scenery::lean(one, axis); };
    const auto go_on = [&] { scenery::bend.set(one, axis, (s16)(place() + speed())); };

    const s32 before = place();
    if (before == 0) {
        go_on();
    } else {
        const s32 pull = std::max(abs(before) >> 3, 1);
        scenery::lean.set(one, axis, (s16)(before < 0 ? speed() + pull : speed() - pull));
        go_on();
        const bool on_the_same_side = before < 0 ? place() < 0 : place() > 0;
        if (!on_the_same_side) scenery::lean.set(one, axis, halved(speed()));
    }
    if (abs(place()) >= AT_REST_BELOW || abs(speed()) >= AT_REST_BELOW) return;

    scenery::lean.set(one, axis, 0);
    scenery::bend.set(one, axis, 0);
    if (axis == scenery::STRETCHED) clear_flag(thing::body_flags, one, scenery::SQUASHED);
    else clear_flag(scenery::flags, one, axis ? scenery::LEANS_ALONG_Z : scenery::LEANS_ALONG_X);
}

// Pressed flat it is as much wider as it is lower. -> whether it still springs
bool spring_up(CPU* c, u32 one) {
    shots::call_game(c, ROUTINE_MATRIX_OF_ANGLES, one + thing::ANGLES, thing::turned.at(one, 0));
    swing(one, scenery::STRETCHED);
    if (!(thing::body_flags(one) & scenery::SQUASHED)) return false;
    const s32 higher = scenery::bend(one, scenery::STRETCHED);
    thing::turned.set(one, 0, (s16)(shots::ONE - higher));
    thing::turned.set(one, 4, (s16)(shots::ONE + higher));
    thing::turned.set(one, 8, (s16)(shots::ONE - higher));
    return true;
}

// ---------------------------------------------------------------- a beacon
void blink(u32 one) {
    constexpr u32 STEPS_IN_A_COLOUR = 8;
    const u32 left = scenery::blink_steps(one) - 1u;
    scenery::blink_steps.set(one, (u16)left);
    scenery::own_colour.set(one, (s16)(left / STEPS_IN_A_COLOUR & 1));
    if (left) set_flag(scenery::flags, one, scenery::SHOWS_COLOUR);
    else clear_flag(scenery::flags, one, scenery::SHOWS_COLOUR);
}

// ---------------------------------------------------------------- smoke
void show_smoke(CPU* c, u32 place) { shots::call_game(c, ROUTINE_SHOW, SMOKE, place, 0); }

// A wreck smokes, first much and with a glow, then less, then no more. -> whether it still does
bool smoke_on(CPU* c, u32 one) {
    constexpr s32 MUCH_UNTIL = 120;                  // of the steps that are left
    if (scenery::smoke_steps(one) <= 0) return false;
    const s32 left = scenery::smoke_steps(one) - 1;
    scenery::smoke_steps.set(one, (s16)left);
    const bool much = left > MUCH_UNTIL;
    if (left % 16 && !(much && left % 4 == 0)) return true;

    const u32 its_body = one + thing::BODY;
    const StackRoom room(c, position::SIZE);
    const u32 at = room.address();
    random_number(c);                                // the game draws one it does not look at
    const auto aside = [&] {                         // up to half as far as it reaches, to one side
        const s32 share = (s32)(random_number(c) & 0x7FF);
        return share * physics::radius_of(its_body) >> 12;
    };
    const s32 x = thing::x(one) + aside(), z = thing::z(one) + aside();
    write_vector(at, {x, physics::top_of(its_body), z});
    show_smoke(c, at);
    if (!much || left % 8) return true;

    constexpr s32 ABOVE_IT = 80;
    marks::Glow glow{};
    glow.first_look = 33;
    glow.last_look = 40;
    glow.steps_a_look = 1;
    glow.colour = 0x808080;
    glow.size = (u32)left;
    glow.mixing = 1;
    glow.lasts = 30;
    glow.begins_anywhere = true;
    const Vector smoke = shots::vector_at(at);
    write_vector(at, {smoke.x - thing::x(one), smoke.y - thing::y(one) - ABOVE_IT, smoke.z - thing::z(one)});
    marks::begin_glow(c, shots::call_game(c, ROUTINE_NEW_EFFECT), one, glow, at);
    return true;
}

// ---------------------------------------------------------------- a team's base
constexpr s32 HURT = 2500, BADLY = 1500, VERY_BADLY = 1000, NEAR_ITS_END = 500;   // of the 4096 of its whole life

// It is on a square of 256 again and then shakes about that place
void shake(CPU* c, u32 one, s32 life) {
    const auto on_a_square = [](s32 place) { return (s16)((place + 128) & ~255); };
    thing::x.set(one, on_a_square(thing::x(one)));
    thing::z.set(one, on_a_square(thing::z(one)));
    thing::y.set(one, ground_height(c, one + thing::POSITION));
    const auto move = [&](const Field<s16>& side, u32 most) {
        side.set(one, (s16)(side(one) - (s32)(most / 2) + (s32)(random_number(c) & most)));
    };
    if (life < NEAR_ITS_END) {
        move(thing::x, 31);
        move(thing::z, 31);
        thing::y.set(one, (s16)(thing::y(one) - (s32)(random_number(c) & 15)));
    } else if (life < BADLY) {
        move(thing::x, 15);
        move(thing::z, 15);
    }
}

s32 random_below(CPU* c, s32 number) {
    const s32 drawn = (s32)random_number(c);
    return number ? drawn % number : 0;
}

s32 reach_ahead(CPU* c, u32 its_body) { return (s16)shots::call_game(c, ROUTINE_EDGE_AT, its_body, 0); }

// From somewhere along one of its four walls
void smoke_from_a_wall(CPU* c, u32 one) {
    constexpr s32 UP = 512;
    const StackRoom room(c, position::SIZE);
    const s32 reach = reach_ahead(c, one + thing::BODY);
    const bool wall_along_z = random_number(c) & 1;
    const s32 out = random_number(c) & 1 ? reach : -reach;
    const s32 along = random_below(c, 2 * reach) - reach;
    write_vector(room.address(), {thing::x(one) + (wall_along_z ? out : along), thing::y(one) - UP,
                                  thing::z(one) + (wall_along_z ? along : out)});
    show_smoke(c, room.address());
}

void smoke_from_the_top(CPU* c, u32 one) {
    const u32 its_body = one + thing::BODY;
    const StackRoom room(c, position::SIZE);
    const s32 reach = reach_ahead(c, its_body), half = reach >> 1;
    const s32 x = thing::x(one) + random_below(c, reach) - half;
    const s32 z = thing::z(one) + random_below(c, reach) - half;
    write_vector(room.address(), {x, physics::top_of(its_body), z});
    show_smoke(c, room.address());
}

// By chance, when all the bits of these are set in a random number: the more hurt it is, the fewer they are
void smoke_from_base(CPU* c, u32 one, s32 life) {
    const u32 wall_bits = life < VERY_BADLY ? 2 : 3;
    const u32 top_bits = life < NEAR_ITS_END ? 2 : life < VERY_BADLY ? 7 : 0;
    if ((random_number(c) & wall_bits) == wall_bits) smoke_from_a_wall(c, one);
    if (top_bits && (random_number(c) & top_bits) == top_bits) smoke_from_the_top(c, one);
}

// How loud a siren is that has sounded for so many steps: it swells, holds and dies away
s32 loudness_of_siren(u32 steps) {
    constexpr u32 SWELLS_UNTIL = 40, HOLDS_UNTIL = 130, FADES_UNTIL = 170;
    constexpr s32 A_STEP = 60, LEAST = 20;
    if (steps < SWELLS_UNTIL) return (s32)steps * A_STEP + LEAST;
    if (steps < HOLDS_UNTIL) return (s32)SWELLS_UNTIL * A_STEP + LEAST;
    if (steps < FADES_UNTIL) return (s32)(FADES_UNTIL - steps) * A_STEP + LEAST;
    return 0;
}

// The siren of a base under attack. It is silent for long after it has died away, so that it does not begin again with each
// blow. -> whether there is one
bool sound_siren(CPU* c, u32 one) {
    constexpr u32 IS_OVER = 670;
    const u32 its_team = team_of_base(one);
    if (!its_team) return false;
    const u32 number = team::number(its_team), sound_at = siren_sound_at(number), steps_at = siren_steps_at(number);
    const u32 sound = mem_read32(sound_at), steps = mem_read16(steps_at);
    if (!sound) return false;
    if (!steps) return true;                         // it was started another way, and has the loudness it began with
    if (steps >= IS_OVER) {
        shots::call_game(c, ROUTINE_STOP_SOUND, sound);
        mem_write32(sound_at, 0);
        mem_write16(steps_at, 0);
        return false;
    }
    mem_write16(steps_at, (u16)(steps + 1));
    played_sound::loudness.set(sound, (s16)(loudness_of_siren(steps) / (mem_read32(NO_CHATTER) ? 4 : 2)));
    return true;
}

// ---------------------------------------------------------------- one thing of the scenery
// -> whether it is at rest, and needs no more steps
bool step(CPU* c, u32 one) {
    bool at_rest = !has(one, scenery::HANGAR);
    if (!at_rest) step_hangar(c, one);
    if (has(one, scenery::FALLS)) {
        fall(c, one);
        if (has(one, scenery::FALLS)) at_rest = false;
    }
    if (has(one, scenery::NOT_THERE)) return at_rest;

    shots::call_game(c, ROUTINE_WARM_STEP, one);
    if (shots::call_game(c, ROUTINE_FLASH_STEP, one)) at_rest = false;
    if (has(one, scenery::BLINKS) && scenery::blink_steps(one)) {
        blink(one);
        at_rest = false;
    }
    if (life_left(one) <= 0) break_down(c, one);

    if (has(one, scenery::WRECKED)) return !smoke_on(c, one);
    if (has(one, scenery::BASE)) {
        const s32 life = (s32)shots::call_game(c, ROUTINE_LIFE_LEFT, one);
        if (life < HURT) {
            at_rest = false;
            shake(c, one, life);
            smoke_from_base(c, one, life);
        }
        if (sound_siren(c, one)) at_rest = false;
    }
    if (has(one, scenery::SLOPING)) {
        if (has(one, scenery::LEANS_ALONG_X)) swing(one, 0);
        if (has(one, scenery::LEANS_ALONG_Z)) swing(one, 1);
        return false;
    }
    if (thing::body_flags(one) & scenery::SQUASHED && spring_up(c, one)) return false;
    return at_rest && thing::warmth(one) == (s32)mem_read32(TEMPERATURE) * A_DEGREE;
}

// What hangs in the air, as the ground under it was dug away, begins to fall. A few things are looked at in each step
void look_for_hanging(CPU* c) {
    constexpr u32 A_STEP = 3;
    constexpr u32 SPARE_PLACES = 10;                 // after the last there are places never used, that the round goes over too
    for (u32 i = 0; i < A_STEP; i++) {
        const u32 all = count(), next = mem_read32(LOOKED_AT) + 1, which = next < all + SPARE_PLACES ? next : 0;
        mem_write32(LOOKED_AT, which);
        if (which >= all) continue;
        const u32 one = at_place(which);
        if (thing::y(one) >= ground_height(c, one + thing::POSITION)) continue;
        if (!thing::sector(one) || has(one, scenery::FALLS)) continue;
        set_flag(scenery::flags, one, scenery::FALLS);
        scenery::speed_y.set(one, 0);
        start_moving(one);
    }
}

} // namespace

// ENG 80091A50 (it): it comes first in the chain, unless it is there
void start_moving(u32 one) {
    const u32 first = mem_read32(FIRST_MOVING);
    if (first == one || scenery::previous_moving(one) || scenery::next_moving(one)) return;
    if (first) {
        scenery::next_moving.set(one, first);
        scenery::previous_moving.set(first, one);
    }
    mem_write32(FIRST_MOVING, one);
}

// ENG 80091AA8 (it)
void stop_moving(u32 one) {
    const u32 previous = scenery::previous_moving(one), next = scenery::next_moving(one);
    if (previous) scenery::next_moving.set(previous, next);
    else if (mem_read32(FIRST_MOVING) == one) mem_write32(FIRST_MOVING, next);
    if (next) scenery::previous_moving.set(next, previous);
    scenery::previous_moving.set(one, 0);
    scenery::next_moving.set(one, 0);
}

void moves(CPU* c) { start_moving(c->r[4]); }
void moves_no_more(CPU* c) { stop_moving(c->r[4]); }

// ENG 80091B0C (): a step of all the scenery
void step_all(CPU* c) {
    for (u32 one = mem_read32(FIRST_MOVING); one;) {
        const u32 next = scenery::next_moving(one);
        if (step(c, one)) stop_moving(one);
        one = next;
    }
    look_for_hanging(c);
}

// ENG 8008FF44 (it) -> 1: it is at rest
u32 step_one(CPU* c) { return step(c, c->r[4]); }

// ENG 800938B4 (it, along which axis)
void swing_one(CPU* c) { swing(c->r[4], c->r[5]); }

// ENG 80093840 (it) -> 1: it still springs
u32 spring_one(CPU* c) { return spring_up(c, c->r[4]); }

} // namespace scenery_ours
