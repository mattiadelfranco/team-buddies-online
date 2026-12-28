// battle_lists.cpp - more room in the lists of a battle's things that the game fills without looking whether they are full.
// Past the last place the game writes over what comes after the list: a custom level with ten animals stayed black, and
// with more than 44 units (buddies, animals, humans and mechs together) the game closed. On a custom level, and in a battle
// with the extended limits (g_battle_more), these lists are longer, those at a fixed address in the port's own RAM; so are
// the figures' when the buddies are more than the game's 16. In any other battle they stay as the game has them. The rest of
// the port's lists: model_places.cpp, NPC_UNITS (rec.h).
#include "game_records.h"
#include "region.h"

namespace {
struct Moved {
    u32 list;     // the game's list (game_records.h, namespace game_list)
    u32 game;     // where the game keeps the things that are in it
    u32 here;     // where they are when the list is longer: in PORT_RAM
    u32 places;   // how many there
    u32 size;     // bytes of each
};
const Moved FIGURES = {ra(0x800BE72Cu), ra(0x800C0A84u), FIGURE_PLACES, FIGURE_COUNT, 324};   // a unit's pose, one each
const Moved ANIMALS = {ra(0x8010E6F4u), ra(0x8010E724u), ANIMAL_UNITS, ANIMAL_PLACES, 960};
const Moved RETURNS = {ra(0x8010E70Cu), ra(0x80115F2Cu), UNIT_RETURNS, UNIT_RETURN_COUNT, 16};   // placed units to come back
// who watches what (ENG 80075084): two heads at most for each thing that is watched, and a link each way
const Moved HEADS = {ra(0x800B7CBCu), ra(0x800BA254u), LINK_HEADS, LINK_HEAD_COUNT, 8};
const Moved LINKS = {ra(0x800B7CA4u), ra(0x800B7CD4u), LINK_PLACES, LINK_COUNT, 20};
// The crates on the map, for the extended limits alone: a full list drops no crate, so a custom level is safe with the 45.
const Moved CRATES = {ra(0x8011603Cu), ra(0x80113BC0u), CRATE_UNITS, CRATE_COUNT, crate::SIZE};
// The crate zones, and a bigger crate that breaks into small ones, stop five short of a full list. Those places are for what
// a team makes on its pad: with none left it could make nothing.
const u32 PLACES_KEPT_FOR_PADS = 5;
// what lies on the ground to be picked up, and the small effects, for the extended limits alone
const u32 GAME_ITEMS = 48, GAME_SMALL_EFFECTS = 50;
const Moved ITEMS = {ra(0x800B5874u), ra(0x800B588Cu), ITEM_UNITS, ITEM_COUNT, 192};
const Moved SMALL = {ra(0x800BC258u), ra(0x800BC288u), SMALL_EFFECTS, SMALL_EFFECT_COUNT, 32};

// a list whose things the game keeps in memory it takes when a battle starts: a longer one needs no place in PORT_RAM
struct Taken {
    u32 list;
    u32 game_places;
    u32 more_places;   // with the extended limits
};
const Taken LIVE_VEHICLES = {ra(0x8011736Cu), 18, 64};
const Taken GUNS = {ra(0x801198D8u), 28, 2 * 64};
const Taken SHOTS = {ra(0x801198F8u), 70, 256};
const Taken EFFECTS = {ra(0x800BC240u), 120, 512};

const u32 MORE_PICTURE_BYTES = 1024 * 1024;   // the game's 145,600 were short of 3,108 in the fullest battle that was tried

const u32 NPC_LIST = ra(0x8010E6DCu), NPC_SIZE = 904;   // the other placed units, at NPC_UNITS
const u32 MINDS = ra(0x8010E67Cu);   // what the units' minds have in hand: 960 places the battle takes from the heap
const u32 MIND_PLACES = 960, MORE_MIND_PLACES = 3840;
const u32 PLACED_MAKERS = ra(0x80053378u), MAKE_ANIMAL = ra(0x800714C0u), MAKE_OTHER = ra(0x80071500u);   // ENG 80071440
const u32 UNIT_TYPES = ra(0x80119B00u);
const u32 LEAVING = ra(0x80051C94u);   // the table of a unit that is being unmade

bool moved(const Moved& m) { return game_list::places(m.list) == m.places; }
u32 at(const Moved& m) { return moved(m) ? m.here : m.game; }

void clear(u32 from, u32 bytes) {
    for (u32 address = from; address < from + bytes; address += 4) mem_write32(address, 0);
}

u32 places_for_battle(const Taken& t) { return g_battle_more ? t.more_places : t.game_places; }

// an empty list with its three rows after its data (the game's rows are out of a store that has no room for so many)
void lay_out(const Moved& m) {
    const u32 rows = m.here + m.places * m.size;
    const u32 row_bytes = m.places * 2;
    const u32 free_row = rows + 2 * row_bytes;
    clear(m.here, m.places * m.size + 3 * row_bytes);
    game_list::places.set(m.list, m.places);
    game_list::next_row.set(m.list, rows);
    game_list::previous_row.set(m.list, rows + row_bytes);
    game_list::free_row.set(m.list, free_row);
    for (u32 place = 0; place < m.places; place++) mem_write16(free_row + 2 * place, (u16)place);
}

// The game's places of animals, crates and items are made when its code is loaded, with their tables of routines; the new ones are
// copies of the first, which no battle with the longer list uses. A pointer into itself is made to point into the copy.
void copy_first(const Moved& m) {
    for (u32 i = 0; i < m.places; i++) {
        const u32 copy = m.here + i * m.size;
        for (u32 offset = 0; offset < m.size; offset += 4) {
            const u32 value = mem_read32(m.game + offset);
            const bool points_into_itself = value - m.game < m.size;
            mem_write32(copy + offset, points_into_itself ? value - m.game + copy : value);
        }
    }
}

// A level's group of placed units is a team to the game: the same record, with six places for its units.
bool in_group(u32 group, u32 unit) {
    const u32 members = team::members.at(group);
    for (u32 place = game_list::first(members); place != game_list::END; place = game_list::next(members, place))
        if (team::units(group, place) == unit) return true;
    return false;
}

// the first unit of a list that belongs to the group and is not among its members; 0: none
u32 left_over(u32 group, u32 units_list, u32 units, u32 unit_size) {
    for (u32 place = game_list::first(units_list); place != game_list::END; place = game_list::next(units_list, place)) {
        const u32 candidate = units + place * unit_size;
        if (unit::team(candidate) == group && unit::routines(candidate) != LEAVING && !in_group(group, candidate)) return candidate;
    }
    return 0;
}

// puts a unit in the group's list, at its head, as the game does; the list has a free place
void add_to_group(u32 group, u32 unit) {
    const u32 members = team::members.at(group);
    const u32 used = game_list::used(members);
    const u32 old_first = game_list::first(members);
    const u32 place = mem_read16(game_list::free_row(members) + 2 * used);
    mem_write16(game_list::next_row(members) + 2 * place, (u16)old_first);
    mem_write16(game_list::previous_row(members) + 2 * place, (u16)game_list::END);
    if (old_first != game_list::END) mem_write16(game_list::previous_row(members) + 2 * old_first, (u16)place);
    game_list::first.set(members, place);
    game_list::used.set(members, used + 1);
    team::units.set(group, place, unit);
}
} // namespace

u32 figure_places() {
    constexpr s32 TEAMS_AND_MEMBERS_BY_GAME = 4;
    const bool more_buddies = g_six || g_team_max > TEAMS_AND_MEMBERS_BY_GAME;
    if (!more_lists() && !more_buddies) return 44;
    clear(FIGURES.here, FIGURES.places * FIGURES.size);
    return FIGURES.places;
}
u32 figures_at() { return at(FIGURES); }

u32 animal_places() {
    if (!more_lists()) return 8;
    copy_first(ANIMALS);
    return ANIMALS.places;
}
u32 animals_at() { return at(ANIMALS); }
u32 animals_now() { return game_list::places(ANIMALS.list); }

// GAME 800E449C, as a battle starts: how many places the list of crates gets
u32 crate_places() {
    if (!g_battle_more) return crate::PLACES;
    copy_first(CRATES);
    return CRATES.places;
}
u32 crates_at() { return at(CRATES); }
u32 crates_most() { return game_list::places(CRATES.list); }
u32 crates_dropped_most() { return crates_most() - PLACES_KEPT_FOR_PADS; }

// The next ones answer as the game lays out a battle. All of it is after the menus, where g_battle_more is set.
u32 vehicle_places() { return places_for_battle(LIVE_VEHICLES); }   // GAME 800F22FC, 800F2324
u32 vehicles_most() { return game_list::places(LIVE_VEHICLES.list); }
u32 vehicle_size() { return mem_read32(ra(0x8011A38Cu)); }          // GAME 800F2324 works it out for each battle

u32 gun_places() { return places_for_battle(GUNS); }           // GAME 80102FD4, 80102FFC
u32 guns_most() { return game_list::places(GUNS.list); }

// The game asks this for what the crates give, not for the vehicles a level places, and takes a gun without looking whether
// one is left. A vehicle has two guns at most.
bool vehicles_full() { return game_list::full(LIVE_VEHICLES.list) || game_list::used(GUNS.list) + 2 > guns_most(); }

u32 shot_places() { return places_for_battle(SHOTS); }         // GAME 80106D84, 80106DAC
u32 shots_most() { return game_list::places(SHOTS.list); }

u32 effect_places() { return places_for_battle(EFFECTS); }     // ENG 800841DC, 80084214
u32 effects_most() { return game_list::places(EFFECTS.list); }

// ENG 800A45C4: the bytes for one picture's drawing commands, which the game asks for twice and fills without looking at the
// end. With every list full they are more than it asks for, and ran over the models that come after them.
u32 picture_bytes(u32 game_bytes) { return g_battle_more ? MORE_PICTURE_BYTES : game_bytes; }

u32 item_places() {   // ENG 800729B0
    if (!g_battle_more) return GAME_ITEMS;
    copy_first(ITEMS);
    return ITEMS.places;
}
u32 items_at() { return at(ITEMS); }
u32 items_most() { return game_list::places(ITEMS.list); }

u32 small_effect_places() {   // ENG 800841DC
    if (!g_battle_more) return GAME_SMALL_EFFECTS;
    copy_first(SMALL);
    return SMALL.places;
}
u32 small_effects_at() { return at(SMALL); }
u32 small_effects_most() { return game_list::places(SMALL.list); }

u32 unit_return_places() {
    if (!more_lists()) return 17;
    clear(RETURNS.here, RETURNS.places * RETURNS.size);
    return RETURNS.places;
}
u32 unit_returns_at() { return at(RETURNS); }
u32 unit_returns_most() { return game_list::places(RETURNS.list); }

void link_places() {
    if (!more_lists()) return;
    lay_out(HEADS);
    lay_out(LINKS);
    const u32 routines = mem_read32(LINKS.game + 8);   // every link's table of routines
    for (u32 i = 0; i < LINKS.places; i++) mem_write32(LINKS.here + i * LINKS.size + 8, routines);
}
u32 link_heads_at() { return at(HEADS); }
u32 links_at() { return at(LINKS); }

u32 mind_places() { return more_lists() ? MORE_MIND_PLACES : MIND_PLACES; }
u32 mind_bytes(u32 size) { return game_list::places(MINDS) * size; }

namespace {
// what the game makes a placed unit of a type with, one of its routine's branches
u32 placed_maker(u32 type) {
    const u32 FIRST = 7, LISTED = 51;                        // the types that have a branch of their own
    return type - FIRST < LISTED ? mem_read32(PLACED_MAKERS + (type - FIRST) * 4) : MAKE_OTHER;
}

// the others go by the sort of body their moves are for
enum BodySort : u32 { ANIMAL_BODY = 1, BUDDY_BODY = 2, OTHER_BODY = 4 };
u32 body_sort(u32 type) {
    const u32 moves = unit_type::moves(mem_read32(UNIT_TYPES + type * 4));
    return moveset::flags(moves) & ~moveset::MOVES_OF_THE_FIRST;
}
} // namespace

bool animals_full(u32 type) {
    const u32 maker = placed_maker(type);
    const bool animal = maker == MAKE_ANIMAL || (maker == MAKE_OTHER && body_sort(type) == ANIMAL_BODY);
    return animal && game_list::full(ANIMALS.list);
}

bool can_be_placed(u32 type) {
    if (placed_maker(type) != MAKE_OTHER) return true;
    const u32 sort = body_sort(type);
    return sort == ANIMAL_BODY || sort == BUDDY_BODY || sort == OTHER_BODY;
}

// The list of a group has six places, and a level can put more units in one. The seventh and those after it took places
// that are not there: the list lost its units, and from the tenth on it could go round for ever. They stay out of it...
bool group_full(u32 group) { return game_list::full(team::members.at(group)); }

// ... until one that is in it goes: then the next comes in, so a group is empty only when all its units are gone
u32 group_count(u32 group) {
    if (more_lists() && !group_full(group)) {
        u32 waiting = left_over(group, ANIMALS.list, animals_at(), ANIMALS.size);
        if (!waiting) waiting = left_over(group, NPC_LIST, NPC_UNITS, NPC_SIZE);
        if (waiting) add_to_group(group, waiting);
    }
    return game_list::used(team::members.at(group));
}
