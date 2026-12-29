// scenery_load.cpp - the rewrite, family OURS_SCENERY: what is made ready as a battle's level loads. The types from the level's
// file, what each thing is by the name of its model, its body, and whose a base is.
#include "game/battle/memory/battle_storage.h"
#include "game/battle/memory/names.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/crates/crates.h"
#include "game/battle/items/toys.h"
#include "game/battle/rules/rules.h"
#include "scenery.h"

namespace scenery_ours {
namespace {

constexpr u32 WHOLE = 0, RUIN = 1;               // the two shapes a model has, each with the bodies it says

// The names of models that say what a thing is
constexpr std::string_view BASE = "BSE_", GOAL = "FOOTBALL_", SIGN = "BASE_FLAG", HANGAR = "HANGAR";
constexpr std::string_view STATUE = "FROZEN_SCIENTIST", BEACON = "BEACON", CHARGER = "MECH_CHARGER", GENERATOR = "GENERATOR";

const u32 SIDES_OF_BODY_OF_PARTS = ra(0x80053E24u);  // a position: they hardly matter, its parts have their own

u32 name_of_model(u32 one) { return figure::model(thing::skeleton(one)) + model::NAME; }
bool is_called(u32 one, std::string_view beginning) { return name_begins(name_of_model(one), beginning); }

void attach_body(u32 one, u32 shape) {
    const u32 its_body = one + thing::BODY;
    body::shape.set(its_body, shape);
    physics::set_offset(its_body, mesh_of(one) + mesh::MIDDLE);
    body::thing.set(its_body, one);
}

void make_untouchable(u32 one) {
    attach_body(one, body::NONE);
    body::next.set(one + thing::BODY, 0);
    scenery::type.set(one, 0);
}

// Its parts are each a body of its own; they are taken a little higher than they are drawn
void make_body_of_parts(u32 one) {
    constexpr s16 HIGHER = 128;
    const u32 its_body = one + thing::BODY, its_mesh = mesh_of(one);
    attach_body(one, body::BOX);
    const Vector sides = shots::vector_at(SIDES_OF_BODY_OF_PARTS);
    physics::set_box(its_body, (u32)sides.x, (u32)sides.y, (u32)sides.z);
    physics::turn_to(its_body, shots::vector_at(one + thing::ANGLES));
    for (u32 i = 0; i < (u16)mesh::part_count(its_mesh); i++) {
        const u32 part = mesh::parts(its_mesh) + i * mesh_part::SIZE;
        mesh_part::middle.set(part, 1, (s16)(mesh_part::middle(part, 1) - HIGHER));
    }
}

// As high as its model, and as wide as that is where it is narrower
void make_pillar(u32 one) {
    const u32 its_body = one + thing::BODY, its_mesh = mesh_of(one);
    const u32 radius = (u32)std::min(abs(mesh::low_corner(its_mesh, 0)), abs(mesh::low_corner(its_mesh, 2))) & 0xFFFF;
    body::radius.set(its_body, (u16)radius);
    body::radius_squared.set(its_body, radius * radius);
    body::pillar_height.set(its_body, (u16)abs(mesh::high_corner(its_mesh, 1) - mesh::low_corner(its_mesh, 1)));
    attach_body(one, body::PILLAR);
}

void read_gifts(u32 type, u32 row, u32 gifts) {
    for (u32 i = 0; i < scenery_file::gift_count(row); i++) {
        const u32 in_file = gifts + (scenery_file::first_gift(row) + i) * scenery_file::GIFT_BYTES;
        const u32 gift = scenery_type::gift(type, i);
        scenery_gift::toy.set(gift, toys::numbered((u16)scenery_file::toy_row(in_file)));
        scenery_gift::how_many.set(gift, scenery_file::how_many(in_file));
    }
}

void show_colour(u32 one, u16 colour) {
    scenery::shown_colour.set(one, (s16)colour);
    scenery::own_colour.set(one, (s16)colour);
}

// A goal has the colour of the team whose zone is nearest
void give_goal_its_team(u32 goal) {
    constexpr s32 ANY = -1;                          // team
    const u32 zone = rules::nearest_zone_of(goal + thing::POSITION, sensor::GOAL, ANY, ANY);
    const u32 number = (u32)sensor::owner(zone);
    show_colour(goal, (u16)colour_of_team(number));
    set_flag(scenery::flags, goal, scenery::SHOWS_COLOUR);
    scenery::base.set(goal, pad_at(number));
}

void make_unharmed(u32 one) {
    if (const u32 type = scenery::type(one)) set_flag(scenery_type::flags, type, scenery_type::UNHARMED);
}

// With two teams, what stands around a goal is of its team. Bases are not what this battle is about: nothing hurts them
void give_to_nearest_goal(u32 one) {
    const Vector place = place_of(one);
    u32 goal = find(place, scenery::ON_SHARED_MAP, 0, Which::NEAREST);
    if (goal && !team_of_base(goal)) goal = find(place, scenery::ON_SHARED_MAP, goal, Which::NEAREST);
    if (!goal) return;
    show_colour(one, (u16)scenery::shown_colour(goal));
    set_flag(scenery::flags, one, scenery::SHOWS_COLOUR);
    scenery::base.set(one, scenery::base(goal));
    make_unharmed(one);
}

// With more, each base has the colour of the team of its number, and so has the sign by it
void give_base_a_colour(u32 the_base, u32 number) {
    show_colour(the_base, (u16)colour_of_team(number));
    make_unharmed(the_base);
    if (const u32 sign = find(place_of(the_base), scenery::BASE_SIGN, 0, Which::NEAREST))
        show_colour(sign, (u16)scenery::own_colour(the_base));
}

// What the battle gives instead of a gift its piles do not have
u32 gift_for_this_battle(u32 toy) {
    if (const u32 kind = toy::kind(toy)) {
        const bool given = crates::toy_place(kind, toy::number(toy)) != ~0u;
        return given ? toy : crates::any_toy(kind);
    }
    // A power-up. Where players do not see which they get, any but the first two are one that is chosen by chance
    constexpr u32 FIRST_BY_CHANCE = 2, BY_CHANCE = 83;
    if (!setup::has(MATCH_SETUP, battle_trait::HIDDEN_POWERUPS) || toy::number(toy) < FIRST_BY_CHANCE) return toy;
    return toys::numbered(BY_CHANCE);
}

} // namespace

void begin_level() {
    mem_write32(HANGAR_AT, 0);
    mem_write32(FIRST_MOVING, 0);
    mem_write32(SPECIAL_COUNT, 0);
    mem_write32(LOOKED_AT, 0);
}

void read_types(u32 file) {
    const u32 types = scenery_file::count(file);
    mem_write32(TYPE_COUNT, types);
    const u32 first = battle_storage::take(types * scenery_type::SIZE);
    mem_write32(TYPES, first);
    const u32 gifts = file + scenery_file::ROWS + types * scenery_file::ROW_BYTES;
    for (u32 i = 0; i < types; i++) {
        const u32 type = first + i * scenery_type::SIZE, row = file + scenery_file::ROWS + i * scenery_file::ROW_BYTES;
        scenery_type::row.set(type, i);
        scenery_type::flags.set(type, scenery_file::flags(row));
        scenery_type::number.set(type, scenery_file::life(row));
        scenery_type::points.set(type, scenery_file::points(row));
        scenery_type::gift_count.set(type, scenery_file::gift_count(row));
        scenery_type::gives_chance.set(type, scenery_file::gives_chance(row));
        scenery_type::word_68.set(type, scenery_file::word_68(row));
        scenery_type::blast.set(type, scenery_file::blast(row));
        read_gifts(type, row, gifts);
    }
}

void set_type(u32 one, s32 number) {
    const u32 type = mem_read32(TYPES) + (u32)number * scenery_type::SIZE;
    scenery::type.set(one, type);
    if (is_called(one, BASE) || is_called(one, GOAL)) set_flag(scenery::flags, one, scenery::BASE);
    if (name_is(name_of_model(one), SIGN)) set_flag(scenery::flags, one, scenery::BASE_SIGN);
    if (is_called(one, HANGAR)) begin_hangar(one);
    if (is_called(one, STATUE)) set_flag(scenery::flags, one, scenery::STIFF | scenery::BODY_OF_PARTS);
    if (is_called(one, BEACON)) set_flag(scenery::flags, one, scenery::BLINKS);
    if (is_called(one, CHARGER)) set_flag(scenery::flags, one, scenery::CHARGER | scenery::BASE);
    if (is_called(one, GENERATOR)) set_flag(scenery::flags, one, scenery::GENERATOR);
    if (is_called(one, GOAL)) set_flag(scenery::flags, one, scenery::ON_SHARED_MAP);
    thing::life.set(one, (s16)scenery_type::number(type));
    if (scenery_type::flags(type) & scenery_type::FLAG_200) set_flag(scenery::flags, one, scenery::FROM_TYPE_200);
    if (scenery_type::flags(type) & scenery_type::SORT_13) set_flag(scenery::flags, one, scenery::SORT_13);
}

void measure_body(CPU* c, u32 one) {
    if (has(one, scenery::GRAVESTONE)) make_untouchable(one);
    else if (has(one, scenery::BODY_OF_PARTS)) make_body_of_parts(one);
    else if (!physics::make_body_of_mesh(one, has(one, scenery::WRECKED) ? RUIN : WHOLE)) make_pillar(one);

    thing::warmth.set(one, (s16)(mem_read32(TEMPERATURE) * A_DEGREE));
    bodies::step_body(c, one);
    const u32 its_body = one + thing::BODY;
    if (body::shape(its_body) == body::PILLAR) physics::turn_to(its_body, {0, 0, 0});   // upright
}

// A base without a team gets the second pad
void ruin_bases() {
    for_each([](u32 one) {
        if (has(one, scenery::NO_TEAM_COLOUR)) {
            if (!scenery::base(one)) scenery::base.set(one, pad_at(1));
        } else if (has(one, scenery::BASE)) {
            thing::hurt.set(one, thing::life(one));
            start_moving(one);                       // its next step breaks it
        }
    });
}

void set_up_goals() {
    for_each([](u32 one) {
        if (has(one, scenery::ON_SHARED_MAP)) give_goal_its_team(one);
    });
    const bool two_teams = setup::teams(MATCH_SETUP) == 2;
    u32 bases = 0;
    for_each([&](u32 one) {
        if (has(one, scenery::ON_SHARED_MAP)) return;
        if (two_teams) {
            if (has(one, scenery::BASE | scenery::BASE_SIGN)) give_to_nearest_goal(one);
        } else if (has(one, scenery::BASE)) {
            give_base_a_colour(one, bases++);
        }
    });
}

void choose_gifts() {
    for_each([](u32 one) {
        const u32 type = scenery::type(one);
        if (!type) return;
        for (u32 i = 0; i < scenery_type::gift_count(type); i++) {
            const u32 gift = scenery_type::gift(type, i);
            scenery_gift::toy.set(gift, gift_for_this_battle(scenery_gift::toy(gift)));
        }
    });
}

// ---------------------------------------------------------------- still called by their addresses (recomp/scenery.inc)
void begin_level(CPU*) { begin_level(); }                                                                   // ENG 800907FC
void read_types(CPU* c) { read_types(c->r[4]); }                                                            // ENG 80093A44
void set_type(CPU* c) { set_type(c->r[4], (s32)c->r[5]); }                                                  // ENG 8008FA7C
void measure(CPU* c) { measure_body(c, c->r[4]); }                                                          // ENG 8008FC98
void set_up_goals(CPU*) { set_up_goals(); }                                                                 // ENG 80092D58
void choose_gifts(CPU*) { choose_gifts(); }                                                                 // ENG 800935D0
void ruin_bases(CPU*) { ruin_bases(); }                                                                     // ENG 80092CB4

} // namespace scenery_ours
