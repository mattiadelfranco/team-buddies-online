// effects_lists.cpp - the rewrite, family OURS_EFFECTS: the lists of effects, small effects and steam sources, and the step
// that all of them take together (effects.h). How many places the lists have is battle_lists.cpp's to say.
#include "effects.h"

namespace effects {
namespace {

const u32 EFFECT_LIST = ra(0x800BC240u), SMALL_LIST = ra(0x800BC258u), SOURCE_LIST = ra(0x800BC270u);   // namespace game_list
const u32 EFFECTS_AT = ra(0x800BFF00u);            // -> the record of the first place,
const u32 EFFECT_BYTES = ra(0x800BFF04u);          // and how long one is
const u32 SOURCES_AT = ra(0x800BFEFCu), SOURCE_BYTES = ra(0x800BFF08u);   // the same for the sources
const u32 HALF_800BFF34 = ra(0x800BFF34u);         // cleared with the list; nothing known looks at it
const u32 FIRST_SMALL_EFFECTS = ra(0x800BC288u);   // the game's own 50 records of small effects
constexpr u32 GAME_SMALL_EFFECTS = 50, SOURCES_MOST = 4;

const u32 BATTLE_WAITS = ra(0x800C0460u);          // not 0: while its only player looks about

const u32 ROUTINE_LAY_OUT_LIST = ra(0x8007490Cu);  // (a list, how many places)
const u32 ROUTINE_FORGET_ROWS = ra(0x80074834u);   // (a list): it has no rows yet
const u32 ROUTINE_TAKE_PLACE = ra(0x800749C4u);    // (a list) -> the number of the place, which is then in use
const u32 ROUTINE_FREE_PLACE = ra(0x80074A34u);    // (a list, the number of a place)
const u32 ROUTINE_TAKE_MEMORY = ra(0x8003D44Cu);   // (bytes, 0, -> a name for it): memory for this battle
const u32 NAME_OF_EFFECTS = ra(0x800537ACu), NAME_OF_SOURCES = ra(0x800537BCu);

// Where the routines stand in a kind's table, which the two lists do not have alike
constexpr shots::Method EFFECT_STEP = (shots::Method)3, SMALL_EFFECT_STEP = (shots::Method)1;

u32 effect_at(u32 number) { return mem_read32(EFFECTS_AT) + number * mem_read32(EFFECT_BYTES); }
u32 small_effect_at(u32 number) { return small_effects_at() + number * small_effect::SIZE; }
u32 source_at(u32 number) { return mem_read32(SOURCES_AT) + number * mem_read32(SOURCE_BYTES); }

// Does something for the number of each place in use. The one after it is read first: the place may be freed meanwhile
template <class What> void for_each_place(u32 list, What what) {
    for (u32 place = game_list::first(list); place != game_list::END;) {
        const u32 next = game_list::next(list, place);
        what(place);
        place = next;
    }
}

void step_effects(CPU* c, bool battle_waits) {
    for_each_place(EFFECT_LIST, [&](u32 place) {
        const u32 effect = effect_at(place);
        if (battle_waits && !(seen_effect::flags(effect) & seen_effect::GOES_ON)) return;
        const u32 goes_on = shots::call_method(c, seen_effect::routines(effect), EFFECT_STEP, effect);
        if (!goes_on) shots::call_method(c, seen_effect::routines(effect), shots::END, effect, shots::END_FOR_GOOD);
    });
}

void step_small_effects(CPU* c) {
    for_each_place(SMALL_LIST, [&](u32 place) {
        const u32 effect = small_effect_at(place);
        const u32 goes_on = shots::call_method(c, small_effect::routines(effect), SMALL_EFFECT_STEP, effect);
        if (!goes_on) end_small_effect_of_any_kind(c, effect, shots::END_FOR_GOOD);
    });
}

}  // namespace

std::vector<u32> effects_there_are() {
    std::vector<u32> all;
    for_each_place(EFFECT_LIST, [&](u32 place) { all.push_back(effect_at(place)); });
    return all;
}
std::vector<u32> small_effects_there_are() {
    std::vector<u32> all;
    for_each_place(SMALL_LIST, [&](u32 place) { all.push_back(small_effect_at(place)); });
    return all;
}

u32 take_effect(CPU* c) {
    if (game_list::used(EFFECT_LIST) >= effects_most()) return 0;
    const u32 place = call_game(c, ROUTINE_TAKE_PLACE, EFFECT_LIST), effect = effect_at(place);
    seen_effect::number.set(effect, (s16)place);
    return effect;
}
u32 take_small_effect(CPU* c) {
    if (game_list::used(SMALL_LIST) >= small_effects_most()) return 0;
    const u32 place = call_game(c, ROUTINE_TAKE_PLACE, SMALL_LIST), effect = small_effect_at(place);
    small_effect::number.set(effect, (s16)place);
    return effect;
}
void give_back_effect(CPU* c, u32 effect) {
    call_game(c, ROUTINE_FREE_PLACE, EFFECT_LIST, (u32)(s32)seen_effect::number(effect));
}
void give_back_small_effect(CPU* c, u32 effect) {
    call_game(c, ROUTINE_FREE_PLACE, SMALL_LIST, (u32)(s32)small_effect::number(effect));
}

void end_small_effect_of_any_kind(CPU* c, u32 effect, u32 flags) {
    small_effect::routines.set(effect, BURST_ROUTINES);
    if (flags & FREE_ITS_PLACE) give_back_small_effect(c, effect);
}

// ENG 80085E60: once, when the game's code for battles is loaded: the lists have no rows yet, and the small effects are
// all of a kind, so that each has a table of routines
void prepare(CPU* c) {
    for (const u32 list : {EFFECT_LIST, SMALL_LIST, SOURCE_LIST}) call_game(c, ROUTINE_FORGET_ROWS, list);
    for (u32 i = 0; i < GAME_SMALL_EFFECTS; i++)
        small_effect::routines.set(FIRST_SMALL_EFFECTS + i * small_effect::SIZE, BURST_ROUTINES);
}

// ENG 800841DC: a battle is being prepared: both lists of effects are laid out, empty.
// out: 1, always
u32 lay_out_lists(CPU* c) {
    call_game(c, ROUTINE_LAY_OUT_LIST, EFFECT_LIST, effect_places());
    call_game(c, ROUTINE_LAY_OUT_LIST, SMALL_LIST, small_effect_places());
    return 1;
}

// ENG 80084214: the memory for the records of the effects, each as long as the longest kind needs.
// out: 1, always
u32 take_memory(CPU* c) {
    mem_write32(EFFECT_BYTES, seen_effect::SIZE);
    mem_write32(EFFECTS_AT, call_game(c, ROUTINE_TAKE_MEMORY, effect_places() * seen_effect::SIZE, 0, NAME_OF_EFFECTS));
    mem_write16(HALF_800BFF34, 0);
    return 1;
}

// ENG 800842B8: the list of the level's steam sources, and the memory for them.
// in: how many the level has
void lay_out_sources(CPU* c) {
    const u32 how_many = c->r[4];
    call_game(c, ROUTINE_LAY_OUT_LIST, SOURCE_LIST, how_many);
    mem_write32(SOURCE_BYTES, steam_source::SIZE);
    if (how_many) mem_write32(SOURCES_AT, call_game(c, ROUTINE_TAKE_MEMORY, how_many * steam_source::SIZE, 0, NAME_OF_SOURCES));
}

// ENG 80084314: out: the record of a new effect, 0 when there are too many
u32 new_effect(CPU* c) { return take_effect(c); }

// ENG 8008437C: out: the record of one more steam source, 0 when the level has too many
u32 new_source(CPU* c) {
    if (game_list::used(SOURCE_LIST) >= SOURCES_MOST) return 0;
    const u32 place = call_game(c, ROUTINE_TAKE_PLACE, SOURCE_LIST), source = source_at(place);
    steam_source::number.set(source, (s16)place);
    return source;
}

// ENG 800843E4: out: the record of a new small effect, 0 when there are too many
u32 new_small_effect(CPU* c) { return take_small_effect(c); }

// ENG 80084440: the place of an effect is free again.
// in: the effect
void free_effect(CPU* c) { give_back_effect(c, c->r[4]); }

// ENG 80084490: the place of a small effect is free again.
// in: the small effect
void free_small_effect(CPU* c) { give_back_small_effect(c, c->r[4]); }

// ENG 80087650: the end of a small effect of any kind.
// in: the small effect, FREE_ITS_PLACE or 0
void end_small_effect(CPU* c) { end_small_effect_of_any_kind(c, c->r[4], c->r[5]); }

// ENG 800844B8: a step of all that is seen. While the battle waits for its only player to look about, only the effects
// that say so go on: what belongs to that looking.
void step_all(CPU* c) {
    const bool battle_waits = mem_read32(BATTLE_WAITS) != 0;
    step_effects(c, battle_waits);
    if (battle_waits) return;
    step_small_effects(c);
    for_each_place(SOURCE_LIST, [&](u32 place) { give_off_steam(c, source_at(place)); });
}

// ENG 80085C3C: the battle is paused: the steam falls silent
void stop_steam_sounds(CPU* c) {
    for_each_place(SOURCE_LIST, [&](u32 place) { stop_hissing(c, source_at(place)); });
}

// ENG 80085CD0: the battle goes on: the steam is heard again
void begin_steam_sounds(CPU* c) {
    for_each_place(SOURCE_LIST, [&](u32 place) { begin_hissing(c, source_at(place)); });
}

}
