// rules.h - the rules of a battle. A level's mission script is read (mode_load.cpp) into the records of its sensors, conditions,
// rules and endings (mode_script.cpp; where they are: mode_lists.cpp). Once a step they are gone through (mode_rules.cpp), and what
// a rule does to the battle is in mode_deeds.cpp and mode_objects.cpp. The fields of the records are in game_records.h: sensor,
// condition, rule, ending.
//
// A function with a CPU* still calls a routine of the game by its address. It loses it with the last of those.
#pragma once
#include "rule_routines.h"
#include "game/battle/memory/things.h"
#include "game/battle/memory/game_records.h"
#include <vector>

namespace rules {

// ---- a level's script (mode_load.cpp)
void load_script(CPU* c);                  // of the battle's map, with the endings that it leaves to the game

// ---- a step (mode_rules.cpp), in this order
void step_endings(CPU* c);
void step_rules(CPU* c);
void step_sensors(CPU* c);
void step_ball(CPU* c);                    // battle_ball.cpp: of the special crates too

// ---- conditions, some of which are actions
bool condition_holds(u32 some_condition);  // one that is an action always does
void do_action(u32 some_condition);        // if it is one
u32 condition_on_counter(u32 operation, u32 value);    // -> a new one, about how many units the players' teams have
u32 condition_on_clock(u32 operation, u32 value);      // about how long a new clock has run

// ---- sensors
struct Sensor : Behaviour {                // behaviours.h
    using Behaviour::Behaviour;
    virtual void step(CPU* c, u32 one) const = 0;
};
const Sensor& type_of_sensor(u32 one);
extern const Sensor& MAP_SENSOR;           // looks at the whole map, or only counts
extern const Sensor& ZONE_SENSOR;
void count_unit(CPU* c, u32 some_sensor, u32 some_unit);     // if it is one the sensor looks for, as the next two
void count_vehicle(u32 some_sensor, u32 some_vehicle);
void count_item(u32 some_sensor, u32 some_item);
void count_vehicles(u32 some_sensor);      // those of the whole map
void count_items(u32 some_sensor);
bool looks_for_type(u32 some_sensor, u32 type);        // of unit; one that names none looks for them all
u32 team_alone_in_zone(u32 some_sensor);   // -> its number, all bits: there is none
std::vector<u32> zones_at(u32 place);      // the sensors with a zone that this place is in, but for those that are off
// The nearest sensor of that sensor::Mode, 0 none: of the team `only_of`; if that is below 0, of any but the team `not_of`; if
// that is too, of anyone
u32 nearest_zone_of(u32 place, u32 mode, s32 not_of, s32 only_of);
u32 count_not_of(u32 mode, s32 not_of);    // how many sensors measure that and are not that team's; below 0: all of them
void ball_in_goal(CPU* c, u32 goal, u32 ball);         // battle_ball.cpp: a special crate is in a goal's zone

// ---- rules
void run_rule(CPU* c, u32 some_rule);      // its conditions hold, or it goes on from the step before
void switch_crate_zones(u32 some_rule);    // its zones where crates fall start or stop, and their times count from now
void send_units(CPU* c, u32 some_rule);
void bring_vehicles(CPU* c, u32 some_rule);
void take_unit_away(CPU* c, u32 one);      // it goes up in smoke
void drop_black_crates(CPU* c, u32 some_rule);         // as many as there is room for, when the rule is done
void switch_objects(CPU* c, u32 some_rule);            // mode_objects.cpp: on, off, or in the colour of who has the zone
void turn_objects(u32 some_rule);          // the same: each on its other side
void paint_for_nobody(u32 some_rule);      // its objects show the colour of a team, no team's to begin with
u32 nearest_crate_zone(u32 some_rule, u32 across, u32 along);   // in half-tiles -> the nearest that the rule has not yet, 0 none
void show_owner(CPU* c, u32 a_zone, u32 but_not_by);   // the rules that show whose a zone is, but for one of them, do it now
void hand_zones_over(CPU* c, s32 from, s32 to);        // of a team to another, or to rule::NO_OWNER
void give_first_zones(CPU* c);             // as the battle begins each team gets the one that the script gives it

// ---- endings
void step_ending(CPU* c, u32 some_ending); // it comes if its conditions hold
bool limit_reached();                      // the time or the points are up
void add_loss_without_units();             // an ending more: lost by who has no units left, though the script says nothing of it
void add_end_of_time(u32 head, u32 by_points);         // when the time is up, or the points: by the endings that go by points, else lost by all
void spend(u32 some_ending);               // a bonus goal that was reached

// ---- the records (mode_lists.cpp). First the list of a kind is laid out, then its memory is taken; `take_` gives a free one
void list_conditions(u32 count);
void list_sensors(u32 count);
void list_rules(u32 count);
void list_endings(u32 count);
void list_vehicles();                      // the vehicles' too, though no script has them
void make_conditions(u32 count);
void make_sensors(u32 count);
void make_rules(u32 count);
void make_endings(u32 count);
void make_vehicles();
u32 take_condition();
u32 take_sensor();
u32 take_rule();
u32 take_ending();
u32 new_counter();                         // mode_script.cpp: a sensor of the port's that counts the players' units,
u32 new_clock();                           // and one that runs
void give_rule_back(u32 one);              // its place is free again
void give_ending_back(u32 one);
extern const Observer& RULE;               // the type of all of them: it watches the objects and the vehicles it is about (things.h)
void end_ending(u32 one, bool place_too);
void begin_rule(u32 one);                  // before any script
void clear_ending(u32 one);                // nothing in it, for every team
void clocks_in_steps();                    // the conditions about a clock have milliseconds in the script, and count steps from now on
u32 first_sensor();                        // of those in use, 0 none
u32 first_rule();
u32 rule_after(u32 one);                   // after the last, and after 0, the first
u32 first_sensor_of(u32 mode);             // sensor::Mode, 0 none
u32 next_sensor_of(u32 place, u32 mode);   // after the one with that place

// The rules one after the other, once round
template <class Do> void each_rule(Do what) {
    const u32 first = first_rule();
    u32 one = first;
    while (one) {
        what(one);
        one = rule_after(one);
        if (one == first) return;
    }
}
template <class Do> void each_sensor_of(u32 mode, Do what) {
    for (u32 one = first_sensor_of(mode); one; one = next_sensor_of((u32)(s32)sensor::place(one), mode)) what(one);
}

// ---- how a record of the script becomes one of the battle's (mode_script.cpp): its head, then its lists
void read_sensor(u32 one, u32 file);
void read_sensor_lists(u32 one, u32 file);
void read_zone_sensor(u32 one, u32 file);
void read_zone_sensor_lists(u32 one, u32 file);
void read_rule(u32 one, u32 file);
void read_rule_lists(CPU* c, u32 one, u32 file);
void read_ending(u32 one, u32 file);

}  // namespace rules
