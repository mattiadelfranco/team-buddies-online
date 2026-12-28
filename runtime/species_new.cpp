// species_new.cpp - the rewrite's species family: a new unit of a type, a Buddy or one that the level places. The type's
// species makes it (species_birth.cpp) in a free place of its list; then it gets the numbers of its type.
#include "species.h"

namespace species {
namespace {

const u32 UNIT_TYPES = ra(0x80119B00u);              // -> the numbers of each type (unit_type), 0 not in this battle
const u32 MIND_STATES = ra(0x80119968u);             // for each type of mind, -> its states
const u32 MATCH_SETUP = ra(0x8004B394u);             // how the battle was set up (setup)
const u32 ROUTINE_PLACE_FOR_BUDDY = ra(0x800E3650u); // () -> a free one; the same for the next two
const u32 ROUTINE_PLACE_FOR_ANIMAL = ra(0x800E36A4u), ROUTINE_PLACE_FOR_PLACED = ra(0x800E36E8u);
const u32 ROUTINE_GIVE_OWN_WEAPON = ra(0x8005B490u); // (a unit): what its type comes with
const u32 ROUTINE_TOY_PLACE = ra(0x800EA4DCu);       // (toy::kind, which of that kind) -> which of the battle's piles gives it

u32 numbers_of_type(u32 type) { return mem_read32(UNIT_TYPES + type * 4); }

// A new one of a species, in the battle
u32 born(CPU* c, u32 routine_for_place, u32 routine_begin) {
    constexpr u32 IN_THE_BATTLE = 1;
    return ask(c, routine_begin, ask(c, routine_for_place), IN_THE_BATTLE);
}

void give_type(u32 one, u32 type) {
    const u32 numbers = numbers_of_type(type);
    unit::type.set(one, numbers);
    unit::life.set(one, (s16)unit_type::life(numbers));
}

// ---------------------------------------------------------------- a Buddy
// The routine that begins one of the species of a type, 0: no Buddy is of that type
u32 begins_buddy(u32 type) {
    switch (type) {
    case 0: case 36: return ra(0x80065250u);                    // commando_begin
    case 1: case 42: case 54: return ROUTINE_BEGIN_BUDDY;
    case 2: case 33: case 37: case 43: return ra(0x8006585Cu);  // ninja_begin
    case 3: case 41: return ra(0x80065EECu);                    // medic_begin
    case 4: case 40: return ra(0x80066234u);                    // sneak_begin
    case 5: case 39: return ra(0x80066464u);                    // superbuddy_begin
    case 31: case 38: case 52: return ra(0x80065324u);          // cyborg_begin
    default: return 0;
    }
}

void think_as(u32 buddy, u32 type_of_mind) {
    const u32 its_mind = buddy + unit::MIND;
    mind::type.set(its_mind, (u16)type_of_mind);
    mind::state_row.set(its_mind, mem_read32(MIND_STATES + type_of_mind * 4));
}

// With the ball a Buddy thinks as the pile it came from says, and one that came from no such pile as it was made
void think_of_ball(CPU* c, u32 buddy, u32 type) {
    constexpr u32 TOY_BUDDY = 3, FIRST_MIND = 0, SECOND_MIND = 1;
    switch (ask(c, ROUTINE_TOY_PLACE, TOY_BUDDY, type)) {
    case 3: case 10: return think_as(buddy, FIRST_MIND);
    case 7: case 14: return think_as(buddy, SECOND_MIND);
    }
}

void think_as_type(u32 buddy, u32 type) {
    const s16 model = unit_type::model(numbers_of_type(type));
    think_as(buddy, model == unit_type::NOTHING ? unit_type::number(numbers_of_type(type)) : (u32)model);
}

// ---------------------------------------------------------------- one that the level places
struct Maker { u32 place, begin; };                  // the routine that finds it a place, and the one that begins it

// Most types go by the sort of body their moves are for. Of a sort that is none of these no unit can be made
Maker maker_by_body(u32 type) {
    enum BodySort : u16 { FOUR_LEGS = 1, BUDDYS = 2, TWO_LEGS = 4 };
    switch (moveset::flags(unit_type::moves(numbers_of_type(type))) & ~moveset::MOVES_OF_THE_FIRST) {
    case FOUR_LEGS: return {ROUTINE_PLACE_FOR_ANIMAL, ra(0x800689BCu)};  // kicker_begin
    case BUDDYS: return {ROUTINE_PLACE_FOR_PLACED, ra(0x80069C24u)};     // puncher_begin
    case TWO_LEGS: return {ROUTINE_PLACE_FOR_PLACED, ra(0x8006A758u)};   // biped_begin
    default: return {0, 0};
    }
}

Maker maker_of(u32 type) {
    switch (type) {
    case 7: case 8: case 35: case 46: case 47: case 48: case 51: case 52: case 53: case 56: case 57:
        return {ROUTINE_PLACE_FOR_PLACED, ra(0x8006BFE8u)};              // fighter_begin
    case 13: return {ROUTINE_PLACE_FOR_PLACED, ra(0x80069A00u)};         // careful_puncher_begin
    case 15: case 20: case 55: return {ROUTINE_PLACE_FOR_ANIMAL, ra(0x800694B8u)};   // pack_animal_begin
    case 10: case 18: return {ROUTINE_PLACE_FOR_PLACED, ra(0x80069D84u)};            // house_animal_begin
    default: return maker_by_body(type);
    }
}

// What an animal does with a crate instead of sniffing at it
void does_with_crate(u32 animal, u16 deed) {
    quadruped::deeds.set(animal, (u16)((quadruped::deeds(animal) & ~quadruped::SNIFFS) | deed));
}

}  // namespace

// ENG 80070E48 (a type) -> a new Buddy of it, 0 no Buddy is of that type: the console's game stops there
u32 new_buddy(CPU* c) {
    const u32 type = c->r[4] & 0xFFFF, routine_begin = begins_buddy(type);
    if (!routine_begin) return 0;
    const u32 buddy = born(c, ROUTINE_PLACE_FOR_BUDDY, routine_begin);
    give_type(buddy, type);
    ask_own(c, buddy, own_routine::NEW_PICTURE);
    ask(c, ROUTINE_GIVE_OWN_WEAPON, buddy);
    if (setup::has(MATCH_SETUP, battle_trait::BALL)) think_of_ball(c, buddy, type);
    else think_as_type(buddy, type);
    return buddy;
}

// ENG 80071440 (a type) -> a new unit of it that the level places, 0 none can be made
u32 new_placed_unit(CPU* c) {
    constexpr u32 THROWS_CRATES_TYPE = 22, BLOWS_UP_TYPE = 49, FUSE_SOUND = 60;
    const u32 type = c->r[4] & 0xFFFF;
    const Maker maker = maker_of(type);
    if (!maker.begin) return 0;
    const u32 one = born(c, maker.place, maker.begin);
    give_type(one, type);
    if (type == THROWS_CRATES_TYPE) {
        quadruped::can_carry.set(one, 1);
        does_with_crate(one, quadruped::THROWS_CRATES);
    } else if (type == BLOWS_UP_TYPE) {
        does_with_crate(one, quadruped::BLOWS_UP);
        unit::long_sound.set(one, ask_own(c, one, own_routine::SAY, FUSE_SOUND, LOUDEST));
    }
    return one;
}

// Does the level's unit of this type take a place among the animals?
bool is_placed_as_animal(u32 type) { return maker_of(type).place == ROUTINE_PLACE_FOR_ANIMAL; }

}  // namespace species

bool can_be_placed(u32 type) { return species::maker_of(type).begin != 0; }
