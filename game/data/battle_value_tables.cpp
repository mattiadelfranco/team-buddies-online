// battle_value_tables.cpp - see battle_value_tables.h. The places are those of the game's records (game_records.h), by the names
// they have there.
#include "battle_value_tables.h"
#include "game/battle/memory/game_records.h"
#include <algorithm>
#include <deque>
#include <string>

namespace battle_values {
namespace {

constexpr u32 COMMON_FILE = 954, TYPES_FILE = 956;    // the files of the disc: what all battles share, and the types of things
constexpr Part TOYS{"TOYS.BIN", 0}, POWERUPS{"POWERUP.BIN", 0}, FIRST_RECIPE{nullptr, 10};
constexpr Part UNITS{nullptr, 1}, VEHICLES{nullptr, 2}, WEAPONS{nullptr, 3}, SHOTS{nullptr, 4};

template <class T> Column column(const char* name, Field<T> place, const char* about = nullptr) { return {name, place.offset, (u32)sizeof(T), about}; }

std::vector<Column> of_weapons() {
    using namespace weapon_row;
    return {
        column("folder", folder, "the folder of the game's files with what it looks like, -1 none"),
        column("ammunition", ammunition, "rounds it comes with, and that one more brings to who has one already"),
        column("ammo_a_shot", ammo_a_shot, "rounds a shot takes"),
        column("between_shots", between_shots, "steps from any shot to the next, 25 a second"),
        column("between_bursts", between_bursts, "steps from the last shot of a burst, on top of those"),
        column("spread", spread, "the angle its shots leave within, 4096 a full turn"),
        column("unknown_02", unknown_02),
        column("burst", burst, "shots in a burst"),
        column("reach", reach, "from how far the computer uses it, 0: as its shot says"),
        column("shot_speed", shot_speed, "how fast its shots leave"),
        column("tilt", tilt, "the angle they leave at, up from where it looks"),
        column("shot_number", shot_number, "what it shoots: a record of shots.txt"),
        column("lock_least", lock_least, "so near, a target is in reach whatever its direction"),
        column("lock_most", lock_most, "so far it can be aimed at, 0: it is not aimed"),
        column("aim_up", aim_up, "how far it can be tilted, as an angle"),
        column("aim_round", aim_round, "how far to each side it finds targets and follows them"),
        column("aim_step", aim_step, "the most its aim turns in a step"),
        column("targets", targets, "what it aims at by itself, added up: 3 bases, 4 crates, 8 toys, 16 vehicles, 32 units, 256 shots"),
        column("shots_at_once", shots_at_once, "shots that leave together"),
        column("waits_for_move", waits_for_move, "1: its shot leaves at a certain frame of the move it is shot with"),
        column("recoil", recoil, "how hard it pushes back who fires it"),
        column("value", value, "how much the computer likes it"),
        column("best_distance", best_distance, "from where the computer likes to use it"),
    };
}

std::vector<Column> of_shots() {
    using namespace shot_row;
    return {
        column("looks", looks, "which model it has, -1 none"),
        column("speed_gain", speed_gain, "speed it gains in a step"),
        column("drag", drag, "share of its speed the air takes in a step, of 4096, if it gains none"),
        column("gravity", gravity, "how strongly it falls, 4096 as things do"),
        column("speed_loss", speed_loss, "speed lost in a step, for the kind that slows down by itself"),
        column("bend", bend, "the angle its path turns by in a step"),
        column("lightness", lightness, "what its fall is less by, beyond 4096"),
        column("bounce", bounce, "share of its fall it bounces back with, of 4096; 0 it does not bounce"),
        column("damage", damage, "life it takes"),
        column("fuse", fuse, "steps before it explodes, below 0 it has none; of a puddle, how long it lasts"),
        column("reach", reach, "the radius of its explosion"),
        column("range", range, "how far it goes, 0 no limit"),
        column("seek_distance", seek_distance, "how far away it finds what it seeks"),
        column("seek_cone", seek_cone, "how far to each side of its heading it finds it, as an angle"),
        column("choose_every", choose_every, "steps between two choices of what it seeks"),
        column("top_speed", top_speed, "its speed at most"),
        column("flags", flags, "added up: 1 explodes at the end of its range, 2 bounces aside, 4 explodes on touch, 8 slows down to turn, "
                               "16 glides when it has no target, 32 makes a crater, 128 frightens whom it hits"),
        column("beam", beam, "1: a ray that strikes at once"),
        column("seeks_aside", seeks_aside, "1: it finds all that is not behind it"),
        column("half_60", half_60),
        column("temperature", temperature, "above 0 it burns, below 0 it freezes"),
        column("keeps_level", keeps_level, "1: it does not turn around its own path"),
        column("push", push, "how hard it throws what it hits"),
        column("child", child, "the shot it bursts into, -1 none"),
        column("children", children, "and how many of them"),
        column("palettes_on", word_76, "its colours: so many sets after those of its model"),
    };
}

std::vector<Column> of_vehicles() {
    using namespace vehicle_row;
    return {
        column("species", species, "what sort of vehicle it is, 1 to 12"),
        column("weapon", vehicle_row::weapon, "the weapon it comes with, a record of weapons.txt, -1 none"),
        column("second_weapon", second_weapon, "its second one, -1 none"),
        column("third_weapon", third_weapon, "one more that the battle gets ready for it, -1 none"),
        column("speed", speed, "64ths of a step, as the five below"),
        column("reverse_speed", reverse_speed),
        column("reverse_acceleration", reverse_acceleration),
        column("acceleration", acceleration),
        column("braking", braking, "below 0"),
        column("slowing", slowing, "how much slower it gets when its driver asks for nothing"),
        column("steering", steering, "how far its wheels or tracks turn it in a step"),
        column("steering_back", steering_back, "how fast its wheels go straight again"),
        column("most_steering", most_steering, "and how far from there they turn at most"),
        column("half_326", half_326),
        column("life", life, "what it starts with"),
        column("half_332", half_332),
        column("hover_turning", hover_turning, "as the steering of wheels, for one that floats"),
        column("hover_most_turn", hover_most_turn, "and at most"),
        column("climb", climb, "how hard a helicopter climbs"),
        column("drag", drag, "of one that flies: how much of its speed the air takes"),
        column("roll", roll, "the angle it leans aside at to turn"),
        column("pitch", pitch, "the angle it leans forwards or back at"),
        column("turns_by_roll", turns_by_roll, "how much it turns for leaning aside"),
        column("roll_sharply", roll_sharply, "how many times `roll` with the hand brake, of 4096"),
        column("highest", highest, "it climbs no higher"),
        column("most_rolling", most_rolling, "how fast it leans aside at most"),
        column("most_pitching", most_pitching, "and forwards"),
        column("most_rolling_back", most_rolling_back, "how fast it comes back from there at most"),
        column("most_pitching_back", most_pitching_back),
        column("rolling", rolling, "how much those four change in a step"),
        column("rolling_back", rolling_back),
        column("pitching", pitching),
        column("pitching_back", pitching_back),
        column("sneaks", sneaks, "not 0: it can make itself invisible"),
        column("friction", friction, "how much of its speed is left after a step on the ground"),
        column("half_380", half_380),
        column("ram_force", ram_force, "the life a unit loses that it runs into"),
        column("blast_radius", blast_radius, "how far the blast reaches when it blows up"),
        column("most_crates", most_crates, "crates it can carry"),
        column("burns_from", burns_from, "so many degrees set it on fire"),
    };
}

std::vector<Column> of_units() {
    using namespace unit_row;
    return {
        column("life", life, "what it starts with"),
        column("top_speed", top_speed, "with free hands"),
        column("top_speed_carrying", top_speed_carrying, "with a crate or a caught unit"),
        column("top_speed_heavy", top_speed_heavy, "with a heavy crate"),
        column("push", push, "how fast it gathers speed"),
        column("brake", brake, "how fast it loses it"),
        column("turn", turn, "the most it turns in a step"),
        column("jump", jump, "how hard it jumps"),
        column("blow_damage", blow_damage, "of its bare hands, and of being thrown by it"),
        column("throw_strength", throw_strength, "how fast what it held up flies away, 0: the usual, 4000"),
        column("own_weapon", own_weapon, "the weapon it comes with, a record of weapons.txt, -1 none"),
        column("own_vehicle", own_vehicle, "the vehicle it comes with, a record of vehicles.txt, -1 none"),
        column("sneaks", sneaks, "not 0: it can make itself invisible"),
        column("never_grabs", never_grabs, "not 0: it catches no other unit; 2: no one is invisible to it either"),
        column("look_distance", look_distance, "how far its player can look about"),
        column("aim_quickness", aim_quickness, "how fast it aims, times what its weapon says, of 4096"),
        column("aim_freedom", aim_freedom, "and how far round"),
        column("warmth_kept", warmth_kept, "how much warmer or colder than its place it still is a step later, of 4096"),
        column("struggle_presses", struggle_presses, "caught, it is free after so many presses, 0: the usual, 10"),
        column("struggle_pause", struggle_pause, "whom it holds must press again within so many steps, 0: the usual, 8"),
        column("stun_limit", stun_limit, "how much stuns it, 0: the usual"),
        column("stun_steps", stun_steps, "for how many steps, 0: the usual"),
        column("alike", alike, "another type that looks the same, -1 none"),
        column("model", unit_row::model, "whose model it has, -1 its own"),
        column("half_10", half_10),
        column("half_14", half_14),
        column("half_18", half_18),
        column("half_22", half_22),
        column("half_36", half_36),
    };
}

// The numbers of the disc's records that have no name yet are in the files all the same, or the files would not say it all
void name_the_rest(Table& table) {
    static std::deque<std::string> names;         // the columns point into them
    for (u32 offset = 0; offset < table.record_bytes; offset += 4) {
        const auto within = [offset](const Column& known) { return known.offset >= offset && known.offset < offset + 4; };
        if (std::any_of(table.columns.begin(), table.columns.end(), within)) continue;
        names.push_back("word_" + std::to_string(offset));
        table.columns.push_back({names.back().c_str(), offset, 4, nullptr});
    }
}

std::vector<Table> make_tables() {
    std::vector<Table> all = {
        {"weapons", "The weapons.", TYPES_FILE, WEAPONS, Table::ROWS, weapon_row::SIZE, of_weapons(), {}},
        {"shots", "What the weapons shoot.", TYPES_FILE, SHOTS, Table::ROWS, shot_row::SIZE, of_shots(),
         {{"kind", 0, 4, "1 a ray, 2 straight on, 3 with a fuse, 4 seeks a target, 6 bursts into others, 7 a puddle"}}},
        {"vehicles", "The vehicles and the turrets.", TYPES_FILE, VEHICLES, Table::ROWS, vehicle_row::SIZE, of_vehicles(), {}},
        {"units", "The Buddies, the animals and whoever else walks about.", TYPES_FILE, UNITS, Table::ROWS, unit_row::SIZE, of_units(), {}},
        {"toys", "All that a crate can hold. The recipes name them by their numbers here.", COMMON_FILE, TOYS, Table::ROWS, 12,
         {{"kind", 0, 4, "0 a power-up, 1 a vehicle, 2 a weapon, 3 a Buddy"},
          {"number", 4, 4, "which one of that kind: a record of vehicles.txt, weapons.txt or units.txt"},
          {"picture", 8, 4, "the picture for it"}}, {}},
        {"powerups", "The kinds of power-ups.", COMMON_FILE, POWERUPS, Table::ROWS, 0, {},
         {{"amount", 0, 4, "of life the heart gives"}, {"word_0", 4, 4, nullptr}}},
        {"recipes", "What the crates build on each map, by the map's number: records of toys.txt, -1 nothing.\n"
                    "# The shapes are the six the disc has recipes for, in its order; blue: the same shape with a blue crate among them.",
         COMMON_FILE, FIRST_RECIPE, Table::A_PART_EACH, 28,
         {{"shape_1", 4, 2, nullptr}, {"shape_1_blue", 6, 2, nullptr}, {"shape_2", 8, 2, nullptr}, {"shape_2_blue", 10, 2, nullptr},
          {"shape_3", 12, 2, nullptr}, {"shape_3_blue", 14, 2, nullptr}, {"shape_4", 16, 2, nullptr}, {"shape_4_blue", 18, 2, nullptr},
          {"shape_5", 20, 2, nullptr}, {"shape_5_blue", 22, 2, nullptr}, {"shape_6", 24, 2, nullptr}, {"shape_6_blue", 26, 2, nullptr}}, {}},
    };
    for (Table& table : all)
        if (table.shape == Table::ROWS) name_the_rest(table);   // of a recipe the rest is a name that nothing reads
    return all;
}

} // namespace

const std::vector<Table>& tables() {
    static const std::vector<Table> k_all = make_tables();
    return k_all;
}

} // namespace battle_values
