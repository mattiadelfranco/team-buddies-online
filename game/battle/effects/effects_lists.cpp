// effects_lists.cpp - the rewrite, family OURS_EFFECTS: the lists of effects, small effects and steam sources, and the step
// that all of them take together (effects.h). How many places the lists have is battle_lists.cpp's to say.
#include "game/battle/memory/battle_storage.h"
#include "game/battle/memory/lists.h"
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


// Where the routines stand in a kind's table, which the two lists do not have alike
constexpr u32 EFFECT_STEP = 3, SMALL_EFFECT_STEP = 1;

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
        const u32 goes_on = call_method(c, seen_effect::routines(effect), EFFECT_STEP, effect);
        if (!goes_on) call_method(c, seen_effect::routines(effect), shots::END, effect, shots::END_FOR_GOOD);
    });
}

void step_small_effects(CPU* c) {
    for_each_place(SMALL_LIST, [&](u32 place) {
        const u32 effect = small_effect_at(place);
        const u32 goes_on = call_method(c, small_effect::routines(effect), SMALL_EFFECT_STEP, effect);
        if (!goes_on) end_small_effect(effect, true);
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

u32 take_effect() {
    if (game_list::used(EFFECT_LIST) >= effects_most()) return 0;
    const u32 place = lists::take(EFFECT_LIST), effect = effect_at(place);
    seen_effect::number.set(effect, (s16)place);
    return effect;
}
u32 take_small_effect() {
    if (game_list::used(SMALL_LIST) >= small_effects_most()) return 0;
    const u32 place = lists::take(SMALL_LIST), effect = small_effect_at(place);
    small_effect::number.set(effect, (s16)place);
    return effect;
}
void give_back_effect(u32 effect) { lists::give_back(EFFECT_LIST, (u32)(s32)seen_effect::number(effect)); }
void give_back_small_effect(u32 effect) { lists::give_back(SMALL_LIST, (u32)(s32)small_effect::number(effect)); }

u32 take_source() {
    if (game_list::used(SOURCE_LIST) >= SOURCES_MOST) return 0;
    const u32 place = lists::take(SOURCE_LIST), source = source_at(place);
    steam_source::number.set(source, (s16)place);
    return source;
}

void end_small_effect(u32 effect, bool frees_place) {
    small_effect::routines.set(effect, BURST_ROUTINES);
    if (frees_place) give_back_small_effect(effect);
}

// The lists have no rows yet, and the small effects are all of a kind, so that each has a table of routines
void prepare() {
    for (const u32 list : {EFFECT_LIST, SMALL_LIST, SOURCE_LIST}) lists::forget_rows_of(list);
    for (u32 i = 0; i < GAME_SMALL_EFFECTS; i++)
        small_effect::routines.set(FIRST_SMALL_EFFECTS + i * small_effect::SIZE, BURST_ROUTINES);
}

void lay_out_lists() {
    lists::lay_out_list(EFFECT_LIST, effect_places());
    lists::lay_out_list(SMALL_LIST, small_effect_places());
}

// Each record is as long as the longest kind needs
void take_memory() {
    mem_write32(EFFECT_BYTES, seen_effect::SIZE);
    mem_write32(EFFECTS_AT, battle_storage::take(effect_places() * seen_effect::SIZE));
    mem_write16(HALF_800BFF34, 0);
}

void lay_out_sources(u32 how_many) {
    lists::lay_out_list(SOURCE_LIST, how_many);
    mem_write32(SOURCE_BYTES, steam_source::SIZE);
    if (how_many) mem_write32(SOURCES_AT, battle_storage::take(how_many * steam_source::SIZE));
}

// While the battle waits for its only player to look about, only the effects that say so go on: what belongs to that looking.
// The game calls it by its address too (ENG 800844B8), and it takes nothing
void step_all(CPU* c) {
    const bool battle_waits = mem_read32(BATTLE_WAITS) != 0;
    step_effects(c, battle_waits);
    if (battle_waits) return;
    step_small_effects(c);
    for_each_place(SOURCE_LIST, [&](u32 place) { give_off_steam(c, source_at(place)); });
}

void stop_steam_sounds() {
    for_each_place(SOURCE_LIST, [&](u32 place) { stop_hissing(source_at(place)); });
}

// Called by its address too (ENG 80085CD0), and it takes nothing
void begin_steam_sounds(CPU* c) {
    for_each_place(SOURCE_LIST, [&](u32 place) { begin_hissing(c, source_at(place)); });
}

// ---- still called by their addresses (recomp/effects.inc)
void prepare(CPU*) { prepare(); }                                                      // ENG 80085E60
u32  lay_out_lists(CPU*) { lay_out_lists(); return 1; }                                // ENG 800841DC
u32  take_memory(CPU*) { take_memory(); return 1; }                                    // ENG 80084214
void lay_out_sources(CPU* c) { lay_out_sources(c->r[4]); }                             // ENG 800842B8
u32  new_effect(CPU*) { return take_effect(); }                                        // ENG 80084314
u32  new_source(CPU*) { return take_source(); }                                        // ENG 8008437C
u32  new_small_effect(CPU*) { return take_small_effect(); }                            // ENG 800843E4
void free_effect(CPU* c) { give_back_effect(c->r[4]); }                                // ENG 80084440
void free_small_effect(CPU* c) { give_back_small_effect(c->r[4]); }                    // ENG 80084490
void end_small_effect(CPU* c) { end_small_effect(c->r[4], frees_its_place(c->r[5])); } // ENG 80087650
void stop_steam_sounds(CPU*) { stop_steam_sounds(); }                                  // ENG 80085C3C

}
