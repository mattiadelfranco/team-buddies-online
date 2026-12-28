// tutorial_asks.cpp - the rewrite's tutorial family: the questions a lesson's script asks before it goes on ("wait") or takes
// another way ("if"): what the player's Buddy does and has, and what has become of the things on the map.
#include "tutorial.h"

namespace tutorial {
namespace {

const u32 ROUTINE_CARRIES = ra(0x800546F8u);         // (a unit) -> 1: it carries a crate
const u32 ROUTINE_CRATES_ON_PAD = ra(0x800E9CA0u);   // (a pad) -> how many
const u32 ROUTINE_PAD_FOLLOWS = ra(0x800E94C4u);     // (a pad, a pile's number, 1: with a blue crate, 1: finished) -> 1: that is on it
const u32 ROUTINE_SEEN_AT = ra(0x8006DBBCu);         // (a view, a bit for each ThingKind, -> a place, 0) -> what is seen there, 0 nothing
const u32 ROUTINE_FIRST_SENSOR = ra(0x800EBC84u), ROUTINE_NEXT_SENSOR = ra(0x800EBCE8u);   // (-> where it keeps count, sensor::Mode)
const u32 ROUTINE_HEALTH_PERCENT = ra(0x80076914u);  // (a thing) -> what it has left of its life, in hundredths
const u32 ROUTINE_HEALTH_SHARE = ra(0x800768E4u);    // the same of 4096
const u32 ROUTINE_BREAK_SCENERY = ra(0x80090820u);   // (a thing of the scenery)
const u32 ROUTINE_SOUND = ra(0x800402E0u);           // (which, -> where, how loud)
const u32 ITEM_LIST = ra(0x800B5874u);
const u32 SENSORS = ra(0x8011A37Cu);                 // -> the level's sensors

struct Asked {
    CPU* c;
    u32 buddy;                                       // the player's
    u32 pad;                                         // and their team's
};

u32 first_number_or(u32 otherwise) { return number_count() ? (u32)number(0) : otherwise; }

// ---------------------------------------------------------------- what the Buddy does and has

u32 carries_crate(const Asked& asked) { return call_game(asked.c, ROUTINE_CARRIES, asked.buddy); }

u32 has_ammunition(const Asked& asked) {
    constexpr u32 ENOUGH_TO_SHOOT = 51;
    return unit::ammo(asked.buddy) >= ENOUGH_TO_SHOOT;
}

u32 has_changed_buddy(const Asked&) { return view::wait_steps(view_at(0)); }
u32 has_weapon(const Asked& asked) { return unit::in_hand(asked.buddy) != 0; }
u32 presses_button(const Asked& asked) { return unit::buttons_held(asked.buddy) >> (number(0) & 31) & 1; }
u32 jumps(const Asked& asked) { return unit::body_flags(asked.buddy) & unit::IN_AIR; }
u32 strafes(const Asked& asked) { return unit::buttons_held(asked.buddy) & unit::KEEP_FACING; }
u32 strafes_round_target(const Asked& asked) { return strafes(asked) && unit::target(asked.buddy); }
u32 drives(const Asked& asked) { return unit::vehicle(asked.buddy) != 0; }

u32 tows_crates(const Asked& asked) {
    const u32 its_vehicle = unit::vehicle(asked.buddy);
    return its_vehicle && vehicle::crates(its_vehicle) >= first_number_or(1);
}

// Whether another Buddy is in the middle of the picture, as when the player looks about for it
u32 looks_at_buddy(const Asked& asked) {
    constexpr u32 KINDS = 1 << KIND_UNIT | 1 << KIND_CRATE | 1 << KIND_VEHICLE | 1 << KIND_SCENERY;
    const u32 its_view = unit::view(asked.buddy);
    const u32 seen = call_with(asked.c, ROUTINE_SEEN_AT, {its_view, KINDS, view::camera(its_view) + camera::LOOKS_AT, 0});
    return seen && kind_of(asked.c, seen) == KIND_UNIT && seen != asked.buddy;
}

// Two shares of the battlefield and a distance. In a vehicle it has to stop there
u32 is_close_to(const Asked& asked) {
    constexpr s16 NEARLY_STILL = 8;
    if (number_count() < 3) return 0;
    const u32 its_vehicle = unit::vehicle(asked.buddy);
    if (its_vehicle && unit::pace(its_vehicle) > NEARLY_STILL) return 0;
    const Flat place = place_on_field(number(0), number(1));
    const Flat away = {place.x - unit::x(asked.buddy), place.z - unit::z(asked.buddy)};
    return dot(away, away) < product(number(2), number(2));
}

u32 is_wounded(const Asked& asked) {
    constexpr s32 NEARLY_ALL = 4090;                 // of 4096
    return (s32)call_game(asked.c, ROUTINE_HEALTH_SHARE, asked.buddy) < NEARLY_ALL;
}

// ---------------------------------------------------------------- its team

u32 crate_is_on_pad(const Asked& asked) { return (s32)call_game(asked.c, ROUTINE_CRATES_ON_PAD, asked.pad) > 0; }
u32 builds_freely(const Asked& asked) { return team::free_build(unit::team(asked.buddy)); }
u32 has_buddies(const Asked& asked) { return team::alive(unit::team(asked.buddy)) >= (u32)number(0); }
u32 has_ordered(const Asked& asked) { return team::build_item(unit::team(asked.buddy)) == (u32)number(0); }

// A pile's number and, after it, whether a blue crate is to be in it
u32 pad_follows(const Asked& asked, bool finished) {
    if (!number_count()) return 0;
    const bool with_blue = number_count() >= 2 && number(1) > 0;
    return call_with(asked.c, ROUTINE_PAD_FOLLOWS, {asked.pad, (u32)number(0), with_blue, finished});
}
u32 could_build(const Asked& asked) { return pad_follows(asked, false); }
u32 has_built(const Asked& asked) { return pad_follows(asked, true); }

u32 someone_is_armed(const Asked& asked) {
    bool armed = false;
    for_each_unit([&](u32 one) {
        if (unit::team(one) == unit::team(asked.buddy) && (unit::in_hand(one) || unit::vehicle(one))) armed = true;
    });
    return armed;
}

u32 has_scored(const Asked&) {
    if (number_count() < 2) return 0;
    return team::points(team_at((u32)number(0))) >= number(1);
}

u32 enemies_are_gone(const Asked&) { return team::alive(team_at(1)) == 0; }

u32 has_ordered_attack(const Asked&) {
    const u32 enemy_base = pad::base_thing(team::pad(team_at(1)));
    return enemy_base && thing::flash(enemy_base) == thing::ORDERED;
}

u32 holds_zones(const Asked& asked) {
    constexpr s16 PLAYERS_TEAM = 0;
    u32 held = 0;
    const StackRoom count_kept(asked.c, position::SIZE);
    u32 zone = call_game(asked.c, ROUTINE_FIRST_SENSOR, count_kept.address(), sensor::ZONE_TO_TAKE);
    for (; zone; zone = call_game(asked.c, ROUTINE_NEXT_SENSOR, count_kept.address(), sensor::ZONE_TO_TAKE))
        if (sensor::owner(zone) == PLAYERS_TEAM) held++;
    return held >= first_number_or(1);
}

// ---------------------------------------------------------------- the lesson and the map

u32 always(const Asked&) { return 1; }
u32 clock_has_run_down(const Asked&) { return lesson::steps_left(LESSON) < 1; }
u32 toy_lies_about(const Asked&) { return game_list::used(ITEM_LIST) != 0; }

u32 counter_shows(const Asked&) {
    if (number_count() < 2) return 0;
    const u32 counter = mem_read32(SENSORS) + (u32)number(0) * sensor::SIZE;
    const u16 counted = (u16)(sensor::teams_in(counter) + sensor::vehicles_in(counter) + sensor::count(counter));
    return counted == (u32)number(1);
}

u32 dog_is_wounded(const Asked& asked) {
    constexpr u32 HALF = 50;
    const u32 dog = call_game(asked.c, ROUTINE_FIRST_ANIMAL);
    if (!dog) return 0;
    const s32 percent = (s32)call_game(asked.c, ROUTINE_HEALTH_PERCENT, dog);
    return percent < (s32)first_number_or(HALF);
}

// ---------------------------------------------------------------- what the player shoots at
// Targets are things of the scenery. One that is gone is in no sector of the map; so are those not put up yet.

bool is_target(u32 one) { return thing::sector(one) && !(scenery::flags(one) & scenery::NO_TARGET); }

// With a number: the target farthest up the map is gone. Without: one has lost all its life, or none is left
u32 target_is_broken(const Asked& asked) {
    s32 least_z = INT32_MAX;
    bool farthest_is_gone = false, any_whole = false, any_broken = false;
    for (const u32 one : AllScenery()) {
        const bool gone = !thing::sector(one);
        if (thing::z(one) < least_z && is_open(one)) {
            least_z = thing::z(one);
            farthest_is_gone = gone;
        }
        if (gone || scenery::flags(one) & scenery::BASE) continue;
        ((s32)call_game(asked.c, ROUTINE_HEALTH_SHARE, one) > 0 ? any_whole : any_broken) = true;
    }
    return number_count() ? farthest_is_gone : any_broken || !any_whole;
}

// Here a target breaks as soon as a blow makes it lean
u32 targets_are_shattered(const Asked& asked) {
    constexpr u32 SHATTERS = 41;                     // a sound
    u32 whole = 0;
    for (const u32 one : AllScenery()) {
        if (!is_target(one)) continue;
        if (!scenery::lean(one, 0) && !scenery::lean(one, 1)) {
            whole++;
            continue;
        }
        call_game(asked.c, ROUTINE_BREAK_SCENERY, one);
        call_with(asked.c, ROUTINE_SOUND, {SHATTERS, asked.buddy + unit::POSITION, LOUDEST});
    }
    return whole == 0;
}

u32 targets_are_destroyed(const Asked&) {
    for (const u32 one : AllScenery())
        if (is_target(one) && is_open(one)) return 0;
    return 1;
}

u32 stump_is_left(const Asked&) {
    for (const u32 one : AllScenery())
        if (scenery::flags(one) & scenery::UNKNOWN_20 && thing::sector(one)) return 1;
    return 0;
}

// The first whose word is the question's is meant. The words lie one after the other from WORDS on (tutorial.h); of some the
// game looks at the beginning only
struct Question {
    u32 word, letters;
    u32 (*ask)(const Asked& asked);
};
constexpr Question QUESTIONS[] = {
    {56, 9, carries_crate},           {68, 4, has_ammunition},          {76, 10, crate_is_on_pad},
    {88, 8, has_changed_buddy},       {100, 9, builds_freely},          {112, 9, has_weapon},
    {124, 8, has_buddies},            {136, 10, could_build},           {148, 8, has_built},
    {160, 8, enemies_are_gone},       {172, 9, has_ordered_attack},     {184, 11, looks_at_buddy},
    {196, 13, always},                {208, 13, presses_button},        {224, 10, toy_lies_about},
    {236, 9, jumps},                  {248, 8, tows_crates},            {260, 9, clock_has_run_down},
    {272, 13, counter_shows},         {288, 12, is_close_to},           {304, 8, has_ordered},
    {316, 8, strafes},                {328, 16, strafes_round_target},  {348, 9, drives},
    {360, 9, holds_zones},            {372, 6, has_scored},             {380, 10, dog_is_wounded},
    {392, 12, is_wounded},            {408, 13, target_is_broken},      {424, 16, targets_are_shattered},
    {444, 16, targets_are_destroyed}, {464, 14, someone_is_armed},      {480, 5, stump_is_left},
};

}  // namespace

u32 answer(CPU* c, u32 question, u32 buddy) {
    const Asked asked{c, buddy, pad_of(buddy)};
    for (const Question& one : QUESTIONS)
        if (same_word(c, WORDS + one.word, question, one.letters)) return one.ask(asked);
    return 0;
}

// TUTO 8011B89C (-> the question's word, the player's Buddy) -> not 0: yes
u32 ask(CPU* c) { return answer(c, c->r[4], c->r[5]); }

}  // namespace tutorial
