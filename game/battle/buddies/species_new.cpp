// species_new.cpp - a new unit of a type, a Buddy or one that the level places. The type's
// species makes it (species_birth.cpp) in a free place of its list; then it gets the numbers of its type.
#include "game/battle/crates/crates.h"
#include "game/battle/memory/unit_places.h"
#include "species.h"

namespace species {
namespace {

const u32 UNIT_TYPES = ra(0x80119B00u);              // -> the numbers of each type (unit_type), 0 not in this battle
const u32 MIND_STATES = ra(0x80119968u);             // for each type of mind, -> its states
const u32 MATCH_SETUP = ra(0x8004B394u);             // how the battle was set up (setup)

u32 numbers_of_type(u32 type) { return mem_read32(UNIT_TYPES + type * 4); }

// What finds a free place for a new one: a Buddy, an animal or another that the level places
using TakePlace = u32();

// A new one of a species, in the battle
u32 born(CPU* c, TakePlace* take_place, Begin* begin) {
    constexpr bool IN_THE_BATTLE = true;
    return begin(c, take_place(), IN_THE_BATTLE);
}

void give_type(u32 one, u32 type) {
    const u32 numbers = numbers_of_type(type);
    unit::type.set(one, numbers);
    unit::life.set(one, (s16)unit_type::life(numbers));
}

// ---------------------------------------------------------------- a Buddy
// What begins one of the species of a type, null: no Buddy is of that type
Begin* begins_buddy(u32 type) {
    switch (type) {
    case 0: case 36: return commando_begin;
    case 1: case 42: case 54: return plain_buddy_begin;
    case 2: case 33: case 37: case 43: return ninja_begin;
    case 3: case 41: return medic_begin;
    case 4: case 40: return sneak_begin;
    case 5: case 39: return superbuddy_begin;
    case 31: case 38: case 52: return cyborg_begin;
    default: return nullptr;
    }
}

void think_as(u32 buddy, u32 type_of_mind) {
    const u32 its_mind = buddy + unit::MIND;
    mind::type.set(its_mind, (u16)type_of_mind);
    mind::state_row.set(its_mind, mem_read32(MIND_STATES + type_of_mind * 4));
}

// With the ball a Buddy thinks as the pile it came from says, and one that came from no such pile as it was made
void think_of_ball(u32 buddy, u32 type) {
    constexpr u32 TOY_BUDDY = 3, FIRST_MIND = 0, SECOND_MIND = 1;
    switch (crates::toy_place(TOY_BUDDY, type)) {
    case 3: case 10: return think_as(buddy, FIRST_MIND);
    case 7: case 14: return think_as(buddy, SECOND_MIND);
    }
}

void think_as_type(u32 buddy, u32 type) {
    const s16 model = unit_type::model(numbers_of_type(type));
    think_as(buddy, model == unit_type::NOTHING ? unit_type::number(numbers_of_type(type)) : (u32)model);
}

// ---------------------------------------------------------------- one that the level places
struct Maker { TakePlace* take_place; Begin* begin; };

// Most types go by the sort of body their moves are for. Of a sort that is none of these no unit can be made
Maker maker_by_body(u32 type) {
    switch (moveset::body_sort(unit_type::moves(numbers_of_type(type)))) {
    case moveset::ANIMAL_BODY: return {unit_places::take_for_animal, kicker_begin};
    case moveset::OTHER_BODY: return {unit_places::take_for_placed, puncher_begin};
    case moveset::BUDDY_BODY: return {unit_places::take_for_placed, biped_begin};
    default: return {nullptr, nullptr};
    }
}

Maker maker_of(u32 type) {
    switch (type) {
    case 7: case 8: case 35: case 46: case 47: case 48: case 51: case 52: case 53: case 56: case 57:
        return {unit_places::take_for_placed, fighter_begin};
    case 13: return {unit_places::take_for_placed, careful_puncher_begin};
    case 15: case 20: case 55: return {unit_places::take_for_animal, pack_animal_begin};
    case 10: case 18: return {unit_places::take_for_placed, house_animal_begin};
    default: return maker_by_body(type);
    }
}

// What an animal does with a crate instead of sniffing at it
void does_with_crate(u32 animal, u16 deed) {
    quadruped::deeds.set(animal, (u16)((quadruped::deeds(animal) & ~quadruped::SNIFFS) | deed));
}

}  // namespace

bool is_buddy(u32 type) { return begins_buddy(type) != nullptr; }

// -> a new Buddy of a type. Of a type that no Buddy is of (a toy's Frozen Scientist, whom only a mission has) it is a plain
// one: the console's game stops there
u32 new_buddy(CPU* c, u32 type) {
    if (!is_buddy(type)) type = unit_type::BUDDY;
    Begin* const begin = begins_buddy(type);
    rely_on(numbers_of_type(type) != 0, "a battle has the numbers of every Buddy that its crates give");
    const u32 buddy = born(c, unit_places::take_for_buddy, begin);
    give_type(buddy, type);
    type_of_unit(buddy).new_picture(buddy);
    unit_equip(c, buddy);
    if (setup::has(MATCH_SETUP, battle_trait::BALL)) think_of_ball(buddy, type);
    else think_as_type(buddy, type);
    return buddy;
}

// -> a new unit of a type that the level places, 0 none can be made
u32 new_placed_unit(CPU* c, u32 type) {
    constexpr u32 THROWS_CRATES_TYPE = 22, BLOWS_UP_TYPE = 49, FUSE_SOUND = 60;
    const Maker maker = maker_of(type);
    if (!maker.begin) return 0;
    const u32 one = born(c, maker.take_place, maker.begin);
    give_type(one, type);
    if (type == THROWS_CRATES_TYPE) {
        quadruped::can_carry.set(one, 1);
        does_with_crate(one, quadruped::THROWS_CRATES);
    } else if (type == BLOWS_UP_TYPE) {
        does_with_crate(one, quadruped::BLOWS_UP);
        unit::long_sound.set(one, type_of_unit(one).say(c, one, FUSE_SOUND, LOUDEST));
    }
    return one;
}

// Does the level's unit of this type take a place among the animals?
bool is_placed_as_animal(u32 type) { return maker_of(type).take_place == unit_places::take_for_animal; }

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
u32 new_buddy(CPU* c) { return new_buddy(c, c->r[4] & 0xFFFF); }                // ENG 80070E48
u32 new_placed_unit(CPU* c) { return new_placed_unit(c, c->r[4] & 0xFFFF); }    // ENG 80071440

}  // namespace species

bool can_be_placed(u32 type) { return species::maker_of(type).begin != nullptr; }
