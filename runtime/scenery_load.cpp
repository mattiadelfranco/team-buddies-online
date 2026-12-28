// scenery_load.cpp - the rewrite, family OURS_SCENERY: what is made ready as a battle's level loads. The types from the level's
// file, what each thing is by the name of its model, its body, and whose a base is.
#include "scenery.h"

namespace scenery_ours {
namespace {

const u32 ROUTINE_MEMORY = ra(0x8003D44Cu);      // (bytes, 0, 0): memory for this battle
const u32 ROUTINE_BODY_BOX = ra(0x8007EBD0u);    // (a body, -> its three sides)
const u32 ROUTINE_BODY_OF_MESH = ra(0x800815E8u); // (a thing, WHOLE or RUIN): the body that says it has -> 0: it says none
constexpr u32 WHOLE = 0, RUIN = 1;               // the two shapes a model has, each with the bodies it says
const u32 ROUTINE_JOIN_SECTOR = ra(0x80075AC8u); // (a thing): its step by its own speed; at rest, it comes into its sector
const u32 ROUTINE_NEAREST_ZONE = ra(0x800EBF5Cu);   // (-> a place, sensor::Mode, -1: any team's, -1): the nearest of those
const u32 ROUTINE_PLACE_OF_TOY = ra(0x800EA4DCu); // (toy::kind, toy::number): which pile of the battle gives it, -1 none does
const u32 ROUTINE_ANY_TOY = ra(0x800EA584u);     // (toy::kind): one of those the battle's piles give

// The names of models that say what a thing is, on the disc
struct Name { u32 at, letters; };
const Name BASE = {ra(0x80053DC4u), 4}, GOAL = {ra(0x80053DCCu), 9}, SIGN = {ra(0x80053DD8u), 9}, HANGAR = {ra(0x80053DE4u), 6};
const Name STATUE = {ra(0x80053DECu), 16}, BEACON = {ra(0x80053E00u), 6}, CHARGER = {ra(0x80053E08u), 12};
const Name GENERATOR = {ra(0x80053E18u), 9};

const u32 SIDES_OF_BODY_OF_PARTS = ra(0x80053E24u);  // a position: they hardly matter, its parts have their own

// Whether the name of its model begins so
bool is_called(u32 one, const Name& name) {
    const u32 its_name = figure::model(thing::skeleton(one)) + model::NAME;
    for (u32 i = 0; i < name.letters; i++) {
        const u8 letter = mem_read8(its_name + i);
        if (letter != mem_read8(name.at + i)) return false;
        if (!letter) return true;                    // both end here
    }
    return true;
}

bool is_called_just(u32 one, const Name& name) {
    return is_called(one, name) && !mem_read8(figure::model(thing::skeleton(one)) + model::NAME + name.letters);
}

void attach_body(CPU* c, u32 one, u32 shape) {
    const u32 its_body = one + thing::BODY;
    body::shape.set(its_body, shape);
    shots::call_game(c, ROUTINE_BODY_OFFSET, its_body, mesh_of(one) + mesh::MIDDLE);
    body::thing.set(its_body, one);
}

void make_untouchable(CPU* c, u32 one) {
    attach_body(c, one, body::NONE);
    body::next.set(one + thing::BODY, 0);
    scenery::type.set(one, 0);
}

// Its parts are each a body of its own; they are taken a little higher than they are drawn
void make_body_of_parts(CPU* c, u32 one) {
    constexpr s16 HIGHER = 128;
    const u32 its_body = one + thing::BODY, its_mesh = mesh_of(one);
    attach_body(c, one, body::BOX);
    shots::call_game(c, ROUTINE_BODY_BOX, its_body, SIDES_OF_BODY_OF_PARTS);
    shots::call_game(c, ROUTINE_TURN_BODY, its_body, one + thing::ANGLES);
    for (u32 i = 0; i < (u16)mesh::part_count(its_mesh); i++) {
        const u32 part = mesh::parts(its_mesh) + i * mesh_part::SIZE;
        mesh_part::middle.set(part, 1, (s16)(mesh_part::middle(part, 1) - HIGHER));
    }
}

// As high as its model, and as wide as that is where it is narrower
void make_pillar(CPU* c, u32 one) {
    const u32 its_body = one + thing::BODY, its_mesh = mesh_of(one);
    const u32 radius = (u32)std::min(abs(mesh::low_corner(its_mesh, 0)), abs(mesh::low_corner(its_mesh, 2))) & 0xFFFF;
    body::radius.set(its_body, (u16)radius);
    body::radius_squared.set(its_body, radius * radius);
    body::pillar_height.set(its_body, (u16)abs(mesh::high_corner(its_mesh, 1) - mesh::low_corner(its_mesh, 1)));
    attach_body(c, one, body::PILLAR);
}

void read_gifts(CPU* c, u32 type, u32 row, u32 gifts) {
    for (u32 i = 0; i < scenery_file::gift_count(row); i++) {
        const u32 in_file = gifts + (scenery_file::first_gift(row) + i) * scenery_file::GIFT_BYTES;
        const u32 gift = scenery_type::gift(type, i);
        scenery_gift::toy.set(gift, shots::call_game(c, ROUTINE_TOY_OF_ROW, scenery_file::toy_row(in_file)));
        scenery_gift::how_many.set(gift, scenery_file::how_many(in_file));
    }
}

void show_colour(u32 one, u16 colour) {
    scenery::shown_colour.set(one, (s16)colour);
    scenery::own_colour.set(one, (s16)colour);
}

u16 colour_of_team(u32 number) { return mem_read16(TEAM_COLOURS + 2 * number); }

// A goal has the colour of the team whose zone is nearest
void give_goal_its_team(CPU* c, u32 goal) {
    constexpr u32 ANY = ~0u;
    const u32 zone = shots::call_game(c, ROUTINE_NEAREST_ZONE, {goal + thing::POSITION, sensor::GOAL, ANY, ANY});
    const u32 number = (u32)sensor::owner(zone);
    const bool one_view = setup::views(MATCH_SETUP) == 1;
    show_colour(goal, one_view ? mem_read16(setup::colours.at(MATCH_SETUP, number)) : colour_of_team(number));
    set_flag(scenery::flags, goal, scenery::SHOWS_COLOUR);
    scenery::base.set(goal, pad_at(number));
}

void make_unharmed(u32 one) {
    if (const u32 type = scenery::type(one)) set_flag(scenery_type::flags, type, scenery_type::UNHARMED);
}

// With two teams, what stands around a goal is of its team. Bases are not what this battle is about: nothing hurts them
void give_to_nearest_goal(u32 one) {
    const u32 place = one + thing::POSITION;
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
    show_colour(the_base, colour_of_team(number));
    make_unharmed(the_base);
    if (const u32 sign = find(the_base + thing::POSITION, scenery::BASE_SIGN, 0, Which::NEAREST))
        show_colour(sign, (u16)scenery::own_colour(the_base));
}

// What the battle gives instead of a gift its piles do not have
u32 gift_for_this_battle(CPU* c, u32 toy) {
    if (const u32 kind = toy::kind(toy)) {
        const bool given = shots::call_game(c, ROUTINE_PLACE_OF_TOY, kind, toy::number(toy)) != ~0u;
        return given ? toy : shots::call_game(c, ROUTINE_ANY_TOY, kind);
    }
    // A power-up. Where players do not see which they get, any but the first two are one that is chosen by chance
    constexpr u32 FIRST_BY_CHANCE = 2, BY_CHANCE = 83;
    if (!setup::has(MATCH_SETUP, battle_trait::HIDDEN_POWERUPS) || toy::number(toy) < FIRST_BY_CHANCE) return toy;
    return shots::call_game(c, ROUTINE_TOY_OF_ROW, BY_CHANCE);
}

} // namespace

// ENG 800907FC (): a level is about to be loaded
void begin_level(CPU*) {
    mem_write32(HANGAR_AT, 0);
    mem_write32(FIRST_MOVING, 0);
    mem_write32(SPECIAL_COUNT, 0);
    mem_write32(LOOKED_AT, 0);
}

// ENG 80093A44 (-> the level's STATICS.BIN)
void read_types(CPU* c) {
    const u32 file = c->r[4], types = scenery_file::count(file);
    mem_write32(TYPE_COUNT, types);
    const u32 first = shots::call_game(c, ROUTINE_MEMORY, types * scenery_type::SIZE);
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
        read_gifts(c, type, row, gifts);
    }
}

// ENG 8008FA7C (it, which type): it has its model by now
void set_type(CPU* c) {
    const u32 one = c->r[4], type = mem_read32(TYPES) + c->r[5] * scenery_type::SIZE;
    scenery::type.set(one, type);
    if (is_called(one, BASE) || is_called(one, GOAL)) set_flag(scenery::flags, one, scenery::BASE);
    if (is_called_just(one, SIGN)) set_flag(scenery::flags, one, scenery::BASE_SIGN);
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
    const bool in_the_way_no_more = has(one, scenery::WRECKED) && setup::tutorial(MATCH_SETUP);
    if (has(one, scenery::GRAVESTONE) || in_the_way_no_more) make_untouchable(c, one);
    else if (has(one, scenery::BODY_OF_PARTS)) make_body_of_parts(c, one);
    else if (!shots::call_game(c, ROUTINE_BODY_OF_MESH, one, has(one, scenery::WRECKED) ? RUIN : WHOLE)) make_pillar(c, one);

    thing::warmth.set(one, (s16)(mem_read32(TEMPERATURE) * A_DEGREE));
    shots::call_game(c, ROUTINE_JOIN_SECTOR, one);
    const u32 its_body = one + thing::BODY;
    if (body::shape(its_body) == body::PILLAR) {
        const StackRoom upright(c, position::SIZE);
        shots::call_game(c, ROUTINE_TURN_BODY, its_body, upright.address());
    }
}

// ENG 8008FC98 (it)
void measure(CPU* c) { measure_body(c, c->r[4]); }

// ENG 80092CB4 (): on some maps the bases are in ruins from the start. A base without a team gets the second pad
void ruin_bases(CPU*) {
    for_each([](u32 one) {
        if (has(one, scenery::NO_TEAM_COLOUR)) {
            if (!scenery::base(one)) scenery::base.set(one, pad_at(1));
        } else if (has(one, scenery::BASE)) {
            thing::hurt.set(one, thing::life(one));
            start_moving(one);                       // its next step breaks it
        }
    });
}

// ENG 80092D58 (): in a battle with goals each gets a team, and so does what stands around it
void set_up_goals(CPU* c) {
    for_each([c](u32 one) {
        if (has(one, scenery::ON_SHARED_MAP)) give_goal_its_team(c, one);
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

// ENG 800935D0 (): what broken scenery leaves behind is something the piles of this battle give too
void choose_gifts(CPU* c) {
    for_each([c](u32 one) {
        const u32 type = scenery::type(one);
        if (!type) return;
        for (u32 i = 0; i < scenery_type::gift_count(type); i++) {
            const u32 gift = scenery_type::gift(type, i);
            scenery_gift::toy.set(gift, gift_for_this_battle(c, scenery_gift::toy(gift)));
        }
    });
}

} // namespace scenery_ours
