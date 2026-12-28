// mode_deeds.cpp - the rewrite's rules family: what the rules of a level do to the battle (mode_rules.cpp decides when). They
// send units, vehicles and black crates, take units away, start and stop the zones where crates fall, and hand over zones
// that belong to a team. What they do to the scenery is in mode_objects.cpp.
#include "game/battle/map/level_parts.h"
#include "game/battle/effects/puffs.h"
#include "game/battle/weapons/shots.h"
#include "game/battle/teams/teams.h"

namespace {

const u32 CRATE_ZONES = ra(0x80119C28u);             // -> the zones where crates fall (zone),
const u32 CRATE_ZONE_COUNT = ra(0x80119C24u);        // u16
const u32 CRATE_LIST = ra(0x8011603Cu);              // the crates in the battle (game_list)
const u32 BLACK_KINDS = ra(0x800B57F4u);             // u8 for each toy a rule may drop: the pile that gives it
const u32 TOYS_OF_PILES = ra(0x8011A328u);           // -> the toy each pile gives, 0 when this battle does not have its model
const u32 UNIT_TYPES = ra(0x80119B00u);              // -> the numbers of each type (unit_type)
const u32 BATTLE_CLOCK = ra(0x800C048Cu);            // in steps

const u32 ROUTINE_FIRST_RULE = ra(0x800ED448u), ROUTINE_RULE_AFTER = ra(0x800ED494u);   // the one after the last is the first
const u32 ROUTINE_RUN_RULE = ra(0x800EE834u);        // (it)
const u32 ROUTINE_FIRST_SENSOR_OF = ra(0x800EBC84u), ROUTINE_NEXT_SENSOR_OF = ra(0x800EBCE8u);   // (-> its place, a sensor::Mode)

const u32 ROUTINE_NEW_PLACED_UNIT = ra(0x80071440u); // (a type) -> a new unit of the level's own
const u32 ROUTINE_JOIN_GROUP = ra(0x800E31FCu);      // (it, a group's number): it is one of them, and gets what its type has
const u32 ROUTINE_NEAREST_ROUTE = ra(0x80082088u);   // (-> a place) -> the round that begins nearest to it
const u32 ROUTINE_ROUTE_OF_NUMBER = ra(0x80082054u); // (which) -> a round (route), 0 none
const u32 ROUTINE_FIRST_PLACED = ra(0x800E3960u);    // () -> the first unit of the level's own, 0 none
const u32 ROUTINE_NEXT_PLACED = ra(0x800E3E54u);     // (one) -> the one after it, after the last the first
const u32 ROUTINE_GO_WITH = ra(0x800CD380u);         // (a mind, a unit): it goes with that one
const u32 ROUTINE_NEW_VEHICLE = ra(0x800F23F4u);     // (its number, -> a place) -> a vehicle that stands there
const u32 ROUTINE_PLACE_FOR_CRATE = ra(0x800E4744u); // () -> a free place in the list of crates
const u32 ROUTINE_NEW_CRATE = ra(0x800E6708u);       // (its place, 1) -> the crate
const u32 ROUTINE_MAKE_BLACK = ra(0x800E9120u);      // (a crate)
const u32 ROUTINE_MOVE_BODY = ra(0x80080EF4u);       // (a body, where its middle comes)
const u32 ROUTINE_SOUND = ra(0x800402E0u);           // (which, -> where, how loud)

constexpr u32 MAP_OUT_OF_A_VEHICLE = 4;              // what the rules send there comes out of an enemy's vehicle
constexpr u32 MAP_ONE_ROUND = 23;                    // and there it all goes the same round

// ---------------------------------------------------------------- the units it sends
// The first of its type's groups with fewer than four alive (sent_unit_group, sent_units.cpp, says what comes of it)
u32 group_with_room(u32 numbers) {
    constexpr s32 FULL = 4;
    u32 index = 0;
    while ((s32)team::alive(team_at(unit_type::groups(numbers, index))) >= FULL) index++;
    return index;
}

u32 new_unit(CPU* c, u32 type) {
    const u32 numbers = mem_read32(UNIT_TYPES + type * 4);
    const u32 index = group_with_room(numbers);
    const u32 one = call_game(c, ROUTINE_NEW_PLACED_UNIT, type);
    unit::type.set(one, numbers);
    unit::life.set(one, (s16)unit_type::life(numbers));
    call_game(c, ROUTINE_JOIN_GROUP, one, sent_unit_group(numbers, index));
    return one;
}

void go_round(u32 one, u32 its_route) {
    unit::route.set(one, its_route);
    unit::route_place.set(one, 0);
}

u32 nearest_route(CPU* c, u32 one) { return call_game(c, ROUTINE_NEAREST_ROUTE, one + unit::POSITION); }

// Behind the vehicle of the one who brings them, whom they go with. When that one has lost it they do not come at all
void come_out_of_vehicle(CPU* c, u32 one) {
    constexpr u32 WHO_BRINGS_THEM = 8;               // a type of unit; the level has one
    constexpr s32 CLEAR_OF_IT = 256;
    u32 bringer = call_game(c, ROUTINE_FIRST_PLACED);
    while (unit_type::number(unit::type(bringer)) != WHO_BRINGS_THEM) bringer = call_game(c, ROUTINE_NEXT_PLACED, bringer);
    const u32 its_vehicle = unit::vehicle(bringer);
    if (!its_vehicle) {
        call_own(c, one, own_routine::END, FREE_ITS_PLACE);
        return;
    }
    const u32 place = one + unit::POSITION, box = its_vehicle + vehicle::BODY;
    const shots::Vector from_its_middle = {(s16)(-(body::box_width(box) / 2) - CLEAR_OF_IT), position::y(place),
                                           (s16)-(body::box_depth(box) / 2)};
    const shots::Vector middle = shots::vector_at(vehicle::stands_at.at(its_vehicle, 0));
    shots::write_vector(place, shots::turned(vehicle::turn, its_vehicle, from_its_middle, middle));
    go_round(one, nearest_route(c, one));
    call_game(c, ROUTINE_GO_WITH, bringer + unit::MIND, one);
}

void send_anywhere(CPU* c, u32 type, u32 count) {
    for (u32 i = 0; i < count; i++) {
        if (sent_unit_left_out(type)) return;
        const u32 one = new_unit(c, type);
        go_round(one, nearest_route(c, one));
    }
}

void send_to_place(CPU* c, u32 sent) {
    constexpr u32 THE_ROUND = 3;
    const u32 map = setup::map(MATCH_SETUP);
    for (u32 i = 0; i < rule_sends::count(sent); i++) {
        if (sent_unit_left_out(rule_sends::type(sent))) return;
        const u32 one = new_unit(c, rule_sends::type(sent));
        position::first_half.set(one + unit::POSITION, position::first_half(sent + rule_sends::PLACE));
        position::second_half.set(one + unit::POSITION, position::second_half(sent + rule_sends::PLACE));
        go_round(one, map == MAP_ONE_ROUND ? call_game(c, ROUTINE_ROUTE_OF_NUMBER, THE_ROUND) : nearest_route(c, one));
        if (map == MAP_OUT_OF_A_VEHICLE) come_out_of_vehicle(c, one);
    }
}

// ---------------------------------------------------------------- the black crates it drops
// The toy a rule asks for, as a crate has it: a bit for it. None when this battle does not have it
u32 flag_of_toy(s16 pick) {
    const u32 pile = mem_read8(BLACK_KINDS + (s32)pick);
    return mem_read32(TOYS_OF_PILES + pile * 4) ? 1u << ((pick + crate::BLACK_GIVES_SHIFT) & 31) : 0;
}

void drop_black_crate(CPU* c, u32 one, u32 falls) {
    constexpr s16 FALL_SPEED = 1920;
    constexpr u16 RADIUS = 192;
    const u32 its_body = one + crate::BODY, place = one + crate::POSITION;
    call_game(c, ROUTINE_MAKE_BLACK, one);
    position::first_half.set(place, position::first_half(falls));
    position::second_half.set(place, position::second_half(falls));
    crate::flags.set(one, crate::flags(one) | crate::PARACHUTE | flag_of_toy(rule_drops::pick(falls)));
    crate::speed_y.set(one, FALL_SPEED);
    crate::zone.set(one, 0);
    call_game(c, ROUTINE_MOVE_BODY, its_body, place);
    body::shape.set(its_body, body::BALL);
    body::radius.set(its_body, RADIUS);
    body::radius_squared.set(its_body, RADIUS * RADIUS);
    crate::landing_x.set(one, crate::x(one));
    crate::landing_z.set(one, crate::z(one));
}

// ---------------------------------------------------------------- the zones that belong to a team
// The rules one after the other, once round
template <class Do> void each_rule(CPU* c, Do what) {
    const u32 first = call_game(c, ROUTINE_FIRST_RULE);
    u32 one = first;
    while (one) {
        what(one);
        one = call_game(c, ROUTINE_RULE_AFTER, one);
        if (one == first) return;
    }
}

bool asks_sensor(u32 some_rule, u32 some_sensor) {
    for (u32 i = 0; i < rule::condition_count(some_rule); i++)
        if (condition::sensor_a(rule::conditions(some_rule, i)) == some_sensor) return true;
    return false;
}

bool switches_objects(u32 some_rule) {
    return rule::mode(some_rule) == rule::OBJECTS_ON || rule::mode(some_rule) == rule::OBJECTS_OFF;
}

// Whether a rule shows whose a zone is: in the colour of a team, or as something that is there only while the first team
// does not have it
bool shows_owner(u32 some_rule, u32 a_zone) {
    if (!asks_sensor(some_rule, a_zone)) return false;
    if (rule::mode(some_rule) == rule::PAINT_OBJECTS) return true;
    return rule::mode(some_rule) == (sensor::owner(a_zone) == 0 ? rule::OBJECTS_OFF : rule::OBJECTS_ON);
}

void show_owner(CPU* c, u32 a_zone, u32 but_not_by) {
    each_rule(c, [&](u32 one) {
        if (one != but_not_by && shows_owner(one, a_zone)) call_game(c, ROUTINE_RUN_RULE, one);
    });
}

// The first condition that a zone belongs to someone. Such a rule has one: the game looks for it without an end
u32 condition_about_owner(u32 some_rule) {
    u32 index = 0;
    while (condition::operation(rule::conditions(some_rule, index)) != condition::ZONE_BELONGS_TO) index++;
    return rule::conditions(some_rule, index);
}

// ---------------------------------------------------------------- the sensors
// Those that measure one thing, one after the other
template <class Do> void each_sensor_of(CPU* c, u32 mode, Do what) {
    const StackRoom place(c, 8);
    u32 one = call_game(c, ROUTINE_FIRST_SENSOR_OF, place.address(), mode);
    while (one) {
        what(one);
        one = call_game(c, ROUTINE_NEXT_SENSOR_OF, place.address(), mode);
    }
}

// The game keeps 16 bits of each way
u32 distance_squared(s32 along_x, s32 along_z) {
    const s32 x = (s16)along_x, z = (s16)along_z;
    return (u32)(x * x) + (u32)(z * z);
}

}  // namespace

// ---------------------------------------------------------------- the zones where crates fall
// GAME 800EE510 (a rule, x, z, in half-tiles) -> the zone nearest to that place which the rule does not have yet, 0 none
void mode_nearest_crate_zone(CPU* c) {
    constexpr u32 HALF_TILE_SHIFT = 8;
    const u32 some_rule = c->r[4], across = c->r[5], along = c->r[6];
    const s32 x = (s32)((across << HALF_TILE_SHIFT) - MAP_HX);
    const s32 z = (s32)(((MAP_H * 2 - 1 - along) << HALF_TILE_SHIFT) - MAP_HZ);
    const auto has_already = [&](u32 a_zone) {
        for (u32 i = 0; i < rule::crate_zone_count(some_rule); i++)
            if (rule::crate_zones(some_rule, i) == a_zone) return true;
        return false;
    };
    u32 nearest = 0, least = 0xFFFFFFFF;
    for (u32 i = 0; i < mem_read16(CRATE_ZONE_COUNT); i++) {
        const u32 a_zone = mem_read32(CRATE_ZONES) + i * zone::SIZE, middle = a_zone + zone::POSITION;
        const u32 distance = distance_squared(x - position::x(middle), z - position::z(middle));
        if (distance >= least || has_already(a_zone)) continue;
        nearest = a_zone;
        least = distance;
    }
    c->r[2] = nearest;
}

// GAME 800EEA04 (a rule): its zones start or stop, and their times count from now
void mode_switch_crate_zones(CPU* c) {
    constexpr u32 SOUND_STARTS = 13, SOUND_STOPS = 14;
    const u32 some_rule = c->r[4];
    const bool stops = rule::mode(some_rule) != rule::START_CRATE_ZONE;
    const s32 now = (s32)mem_read32(BATTLE_CLOCK);
    for (u32 i = 0; i < rule::crate_zone_count(some_rule); i++) {
        const u32 a_zone = rule::crate_zones(some_rule, i);
        zone::closed.set(a_zone, stops);
        c->r[6] = LOUDEST;
        call_game(c, ROUTINE_SOUND, stops ? SOUND_STOPS : SOUND_STARTS, a_zone + zone::POSITION);
        for (u32 colour = 0; colour < zone::COLOURS; colour++) {
            zone::from.set(a_zone, colour, zone::from(a_zone, colour) + now);
            zone::to.set(a_zone, colour, zone::to(a_zone, colour) + now);
        }
    }
}

// ---------------------------------------------------------------- what comes and what goes
// GAME 800EE648 (a rule, a thing): that is no more
void mode_rule_forget(CPU* c) {
    const u32 some_rule = c->r[4], gone = c->r[5];
    for (u32 i = 0; i < rule::object_count(some_rule); i++)
        if (rule::objects(some_rule, i) == gone) rule::objects.set(some_rule, i, 0);
    for (u32 i = 0; i < rule::vehicle_count(some_rule); i++)
        if (rule::vehicles(some_rule, i) == gone) rule::vehicles.set(some_rule, i, 0);
}

// GAME 800EEB08 (a rule): its units come
void mode_send_units(CPU* c) {
    const u32 some_rule = c->r[4];
    for (u32 i = 0; i < rule::unit_count(some_rule); i++)
        send_anywhere(c, rule::unit_types(some_rule, i), rule::unit_counts(some_rule, i));
    for (u32 i = 0; i < rule::place_unit_count(some_rule); i++) send_to_place(c, rule::units_sent(some_rule, i));
}

// GAME 800EEEC0 (a rule): its vehicles come
void mode_bring_vehicles(CPU* c) {
    const u32 some_rule = c->r[4];
    for (u32 i = 0; i < rule::sent_vehicle_count(some_rule); i++) {
        const u32 sent = rule::vehicles_sent(some_rule, i);
        for (u32 come = 0; come < rule_sends::count(sent); come++)
            call_game(c, ROUTINE_NEW_VEHICLE, rule_sends::type(sent), sent + rule_sends::PLACE);
    }
}

// GAME 800EF110 (a rule, a unit): it goes up in smoke. -> 1: it is gone
void mode_take_unit_away(CPU* c) {
    constexpr u32 SOUND_GOES = 60;
    const u32 one = c->r[5];
    puffs_at(c, one + unit::POSITION);
    if (thing::link(one) != thing::NOT_LINKED) {
        say(c, one, SOUND_GOES);
        call_own(c, one, own_routine::END, FREE_ITS_PLACE);
    }
    c->r[2] = 1;
}

// GAME 800EF270 (a rule): its black crates fall, as many as there is room for. Only once
void mode_drop_black_crates(CPU* c) {
    const u32 some_rule = c->r[4];
    if (rule::state(some_rule) != rule::DONE) return;
    for (u32 i = 0; i < rule::black_crate_count(some_rule); i++) {
        if (game_list::used(CRATE_LIST) >= crates_most()) return;
        const u32 one = call_game(c, ROUTINE_NEW_CRATE, call_game(c, ROUTINE_PLACE_FOR_CRATE), 1);
        if (!one) return;
        drop_black_crate(c, one, rule::black_crate(some_rule, i));
    }
}

// GAME 800EF93C (a rule): its objects show the colour of a team, no team's to begin with
void mode_paint_for_nobody(CPU* c) {
    constexpr s16 NO_TEAMS_COLOUR = 9;
    constexpr u32 SHOWS_COLOUR = 0x200;
    const u32 some_rule = c->r[4];
    for (u32 i = 0; i < rule::object_count(some_rule); i++) {
        const u32 object = rule::objects(some_rule, i);
        scenery::own_colour.set(object, NO_TEAMS_COLOUR);
        scenery::shown_colour.set(object, NO_TEAMS_COLOUR);
        scenery::flags.set(object, scenery::flags(object) | SHOWS_COLOUR);
    }
}

// ---------------------------------------------------------------- the zones that belong to a team
// GAME 800ED928 (a rule, a zone's sensor): the other rules show whose it is now
void mode_show_owner(CPU* c) {
    const u32 but_not_by = c->r[4], a_zone = c->r[5];
    show_owner(c, a_zone, but_not_by);
}

// GAME 800EDA7C (a team's number, another's or rule::NO_OWNER): what zones the first has are the other's
void mode_hand_zones_over(CPU* c) {
    const s32 from = (s32)c->r[4], to = (s32)c->r[5];
    each_rule(c, [&](u32 one) {
        const u32 a_zone = rule::points_zone(one);
        if (!a_zone || sensor::owner(a_zone) != from) return;
        sensor::owner.set(a_zone, (s16)to);
        if (to == rule::NO_OWNER) rule::points_zone.set(one, 0);
        else call_game(c, ROUTINE_RUN_RULE, one);
        show_owner(c, a_zone, one);
    });
}

// GAME 800EDB50 (): as the battle begins each team gets the zone the script gives it, a zone for each
void mode_give_first_zones(CPU* c) {
    constexpr s32 NOBODY = -1;
    u32 given = 0;                                   // a bit for each of them
    s32 last = NOBODY;                               // who got the one before
    each_rule(c, [&](u32 one) {
        if (!switches_objects(one)) return;
        const u32 whose = condition_about_owner(one), a_zone = condition::sensor_a(whose);
        const u32 its_bit = 1u << (sensor::place(a_zone) & 31);
        if ((given & its_bit) || condition::value(whose) == last) return;
        given |= its_bit;
        call_game(c, ROUTINE_RUN_RULE, one);
        last = (s16)condition::value(whose);
        sensor::owner.set(a_zone, (s16)last);
    });
}

// ---------------------------------------------------------------- what the computers ask about the sensors
// GAME 800EBF5C (-> a place, a sensor::Mode, a team, another): the nearest zone that measures that, of the second team when
// that is one, else of anyone but the first, below 0 of anyone. 0 none
void mode_nearest_zone_of(CPU* c) {
    constexpr s32 ANY_TEAM = -1;
    const u32 place = c->r[4], mode = c->r[5];
    const s32 not_of = (s32)c->r[6], only_of = (s32)c->r[7];
    u32 nearest = 0, least = 0xFFFFFFFF;
    each_sensor_of(c, mode, [&](u32 one) {
        const s32 owner = sensor::owner(one);
        const bool counts = only_of != ANY_TEAM ? owner == only_of : not_of < 0 || owner != not_of;
        if (!sensor::zone_count(one) || !counts) return;
        const u32 distance = distance_squared(position::x(place) - sensor::middle_x(one), position::z(place) - sensor::middle_z(one));
        if (distance >= least) return;
        nearest = one;
        least = distance;
    });
    c->r[2] = nearest;
}

// GAME 800EC094 (a sensor::Mode, a team): how many measure that and are not that team's, below 0 all of them
void mode_count_not_of(CPU* c) {
    const u32 mode = c->r[4];
    const s32 not_of = (s32)c->r[5];
    u32 count = 0;
    each_sensor_of(c, mode, [&](u32 one) {
        if (not_of < 0 || sensor::owner(one) != not_of) count++;
    });
    c->r[2] = count;
}
