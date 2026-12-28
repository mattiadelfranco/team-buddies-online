// hud_radar.cpp - what the battle's HUD shows of where things are, read from the game's records.
//
// The game draws a round radar in each view (ENG 8008B7E0), one map for three or four views (ENG 8008C1F0) and a sign for each
// of Domination's zones (ENG 800A6CB4, 800A6E60), which the port does not show. What stands here is what those routines decide:
// what has a mark, of which kind and in whose colour. Everything here only reads.
#include "hud_radar.h"
#include "game_records.h"
#include "rec.h"
#include "teams.h"
#include <initializer_list>

namespace {

using Marks = std::vector<RadarMark>;

// ---------------------------------------------------------------- the lists of the battle
const u32 BUDDY_LIST = ra(0x8010C230u), PLACED_LIST = ra(0x8010E6DCu), ANIMAL_LIST = ra(0x8010E6F4u);
const u32 BUDDIES_OF_GAME = ra(0x80110058u);         // where the Buddies are, unless the port has moved them
constexpr u32 PLACED_BYTES = 904, ANIMAL_BYTES = 960;
const u32 BALLS = ra(0x80119590u), BALL_LIST = ra(0x80119574u);   // special crates, the ball is one
const u32 VEHICLES = ra(0x80117EF4u), VEHICLE_LIST = ra(0x8011736Cu), VEHICLE_BYTES = ra(0x8011A38Cu);
const u32 RULES = ra(0x8011A384u), RULE_LIST = ra(0x801197C0u);
const u32 PAD_COUNT = ra(0x8011669Cu);
const u32 SCENERY = ra(0x800BD900u);                 // -> the first of the scenery,
const u32 SCENERY_COUNT = ra(0x800C04F4u);           // s16: and how much there is

template <class Use> void for_each(u32 list, u32 records, u32 record_bytes, Use use) {
    for (u32 place = game_list::first(list); place != game_list::END; place = game_list::next(list, place)) use(records + place * record_bytes);
}
template <class Use> void for_each_buddy(Use use) { for_each(BUDDY_LIST, units_moved() ? units_at() : BUDDIES_OF_GAME, unit::SIZE, use); }
template <class Use> void for_each_placed(Use use) { for_each(PLACED_LIST, NPC_UNITS, PLACED_BYTES, use); }
template <class Use> void for_each_animal(Use use) { for_each(ANIMAL_LIST, animals_at(), ANIMAL_BYTES, use); }

bool on_one_of(std::initializer_list<u32> maps) {
    for (const u32 map : maps)
        if (setup::map(MATCH_SETUP) == map) return true;
    return false;
}

// ---------------------------------------------------------------- the marks
constexpr bool SHOWN_OUTSIDE = true;

RadarMark mark_of(u32 a_thing, HdBlip::Kind kind, int team, bool shown_outside = false) {
    return {kind, team, thing::x(a_thing), thing::z(a_thing), shown_outside};
}
int colour_of(u32 a_team) { return (int)team::colour(a_team); }

// What shows a team's colour or, with one of the others, that it is nobody's
int team_or_nobody(u32 colour) {
    constexpr u32 NOBODY = 3, COLOURS = 9;
    return colour == NOBODY || colour >= COLOURS ? HD_GREY : (int)colour;
}

bool is_out_of_sight(u32 one) { return (unit::effect_flags(one) & unit::OUT_OF_SIGHT) != 0; }

bool sees_the_invisible(u32 viewer) {
    constexpr u16 SEES_ALL = 75;                     // the toy of that power-up
    return powerup_slot(viewer, SEES_ALL) == SEES_ALL;
}

void add_ball(Marks& marks) {
    if (!setup::has(MATCH_SETUP, battle_trait::BALL)) return;
    const u32 place = game_list::first(BALL_LIST);
    if (place != game_list::END) marks.push_back(mark_of(BALLS + place * special_crate::SIZE, HdBlip::BALL, HD_WHITE));
}

// Units to be captured stand in groups, and each group is one of the first teams' own
int colour_of_captive(u32 one) {
    const u32 whose = (u32)team::number(unit::team(one)) - TEAMS_BY_GAME;
    return team_or_nobody(setup::colours(MATCH_SETUP, whose));
}
RadarMark mark_of_placed(u32 one) {
    if (setup::has(MATCH_SETUP, battle_trait::CAPTIVES)) return mark_of(one, HdBlip::SQUARE, colour_of_captive(one));
    return mark_of(one, HdBlip::NEUTRAL, HD_GREY);
}

// ---------------------------------------------------------------- Domination's zones and what else a rule guards
// On these maps a zone's sign is an object that is lit for one of two teams, on the others one painted in its team's colour
bool zones_are_lit() { return on_one_of({1, 19, 37, 45}); }

int colour_of_lit(u32 object) {
    if (scenery::tilt(object)) return HD_GREY;       // it lies on its other side
    return colour_of(team_at(scenery::flags(object) & scenery::SWITCHED_OFF ? 0 : 1));
}

template <class Use> void for_first_objects(rule::Mode mode, Use use) {
    for_each(RULE_LIST, mem_read32(RULES), rule::SIZE, [&](u32 a_rule) {
        if (rule::mode(a_rule) != mode || !rule::object_count(a_rule)) return;
        if (const u32 object = rule::objects(a_rule, 0)) use(object);
    });
}

void add_painted(Marks& marks) {
    for_first_objects(rule::PAINT_OBJECTS, [&](u32 object) {
        marks.push_back(mark_of(object, HdBlip::SQUARE, team_or_nobody((u16)scenery::shown_colour(object))));
    });
}

void add_zones(Marks& marks) {
    if (!setup::has(MATCH_SETUP, battle_trait::HELD_ZONES) && !on_one_of({1, 7, 19})) return;
    add_painted(marks);
    for_first_objects(rule::OBJECTS_OFF, [&](u32 object) { marks.push_back(mark_of(object, HdBlip::SQUARE, colour_of_lit(object))); });
}

// ---------------------------------------------------------------- only on the round radar
constexpr u32 MAP_OF_OWN_TEAM = 4;                   // it shows of the units only those of the first team

void add_buddies(Marks& marks, u32 viewer) {
    for_each_buddy([&](u32 one) {
        const u32 its_team = unit::team(one);
        if (is_out_of_sight(one) && its_team != unit::team(viewer) && !sees_the_invisible(viewer)) return;
        if (setup::map(MATCH_SETUP) == MAP_OF_OWN_TEAM && its_team != team_at(0)) return;
        if (!online_hides_on_radar(one)) marks.push_back(mark_of(one, HdBlip::BUDDY, colour_of(its_team)));
    });
}

void add_placed(Marks& marks, u32 viewer) {
    constexpr u32 TARGETS[] = {47, 57};              // units a mission is about
    for_each_placed([&](u32 one) {
        if (setup::map(MATCH_SETUP) == MAP_OF_OWN_TEAM && unit::vehicle(one)) return;
        if (is_out_of_sight(one) && !sees_the_invisible(viewer)) return;
        const u32 type = unit_type::number(unit::type(one));
        const bool target = type == TARGETS[0] || type == TARGETS[1];
        marks.push_back(target ? mark_of(one, HdBlip::TARGET, HD_WHITE, SHOWN_OUTSIDE) : mark_of_placed(one));
    });
}

// In the four missions with a big enemy: the enemies' vehicles, and what guards one of them
void add_enemies(Marks& marks) {
    constexpr u32 MACHINE = 74, BOSS = 81;
    const u32 GUARD = ra(0x800BCAD0u);               // -> it, 0 none
    for_each(VEHICLE_LIST, mem_read32(VEHICLES), mem_read32(VEHICLE_BYTES), [&](u32 one) {
        const u32 number = vehicle_type::number(vehicle::type(one));
        if (number == BOSS || number == MACHINE) marks.push_back(mark_of(one, HdBlip::TARGET, HD_WHITE, SHOWN_OUTSIDE));
        if (number == vehicle::FLINGS_CRATES) marks.push_back(mark_of(one, HdBlip::TARGET, HD_RED, SHOWN_OUTSIDE));
    });
    if (const u32 guard = mem_read32(GUARD)) marks.push_back(mark_of(guard, HdBlip::TARGET, HD_WHITE, SHOWN_OUTSIDE));
}

// ---------------------------------------------------------------- the bases
bool is_a_teams(u32 a_pad) { return pad::team(a_pad) && team::pad(pad::team(a_pad)) == a_pad; }

// The tutorial goes on in one part of its map at a time
bool is_in_tutorials_part(u32 a_pad) {
    const s16 x = pad::x(a_pad), z = pad::z(a_pad);
    return x > (s16)mem_read16(ra(0x800C04FCu)) && z > (s16)mem_read16(ra(0x800C0504u)) &&
           x < (s16)mem_read16(ra(0x800C0510u)) && z < (s16)mem_read16(ra(0x800C0518u));
}

void add_bases(Marks& marks) {
    for (u32 i = 0; i < mem_read32(PAD_COUNT); i++) {
        const u32 a_pad = pad_at(i);
        if (!is_a_teams(a_pad) || (setup::tutorial(MATCH_SETUP) && !is_in_tutorials_part(a_pad))) continue;
        const HdBlip::Kind kind = pad::off(a_pad) ? HdBlip::BASE_LOST : HdBlip::BASE;
        marks.push_back({kind, colour_of(pad::team(a_pad)), pad::x(a_pad), pad::z(a_pad), SHOWN_OUTSIDE});
    }
}

}  // namespace

Marks marks_of_radar(u32 viewer) {
    Marks marks;
    add_ball(marks);
    add_buddies(marks, viewer);
    for_each_animal([&](u32 one) { marks.push_back(mark_of_placed(one)); });
    add_placed(marks, viewer);
    if (on_one_of({4, 14, 22, 30})) add_enemies(marks);
    else add_bases(marks);
    add_zones(marks);
    return marks;
}

Marks marks_of_map() {
    Marks marks;
    for_each_buddy([&](u32 one) {
        if (!is_out_of_sight(one) && !online_hides_on_radar(one)) marks.push_back(mark_of(one, HdBlip::BUDDY, colour_of(unit::team(one))));
    });
    add_ball(marks);
    for (s32 i = 0; i < (s16)mem_read16(SCENERY_COUNT); i++) {
        const u32 object = mem_read32(SCENERY) + (u32)i * scenery::SIZE;
        if (scenery::flags(object) & scenery::ON_SHARED_MAP) marks.push_back(mark_of(object, HdBlip::BASE, scenery::shown_colour(object)));
    }
    if (setup::has(MATCH_SETUP, battle_trait::CAPTIVES)) {
        for_each_animal([&](u32 one) { marks.push_back(mark_of_placed(one)); });
        for_each_placed([&](u32 one) { marks.push_back(mark_of_placed(one)); });
    }
    if (setup::has(MATCH_SETUP, battle_trait::HELD_ZONES)) add_painted(marks);
    for (u32 i = 0; i < mem_read32(PAD_COUNT); i++) {
        const u32 a_pad = pad_at(i);
        if (pad::team(a_pad)) marks.push_back({HdBlip::BASE, colour_of(pad::team(a_pad)), pad::x(a_pad), pad::z(a_pad), false});
    }
    return marks;
}

std::vector<int> colours_of_zones() {
    // The sign of these two is a lantern, and with one view on the screen it tells whether it is lit, not for whom
    const bool lanterns = on_one_of({19, 37}) && setup::screens(MATCH_SETUP) == setup::ONE_VIEW;
    const auto colour_of_sign = [&](u32 object) {
        return lanterns ? !(scenery::flags(object) & scenery::SWITCHED_OFF) : colour_of_lit(object);
    };
    std::vector<int> colours;
    if (zones_are_lit()) for_first_objects(rule::OBJECTS_OFF, [&](u32 object) { colours.push_back(colour_of_sign(object)); });
    else for_first_objects(rule::PAINT_OBJECTS, [&](u32 object) { colours.push_back(team_or_nobody((u16)scenery::shown_colour(object))); });
    return colours;
}
