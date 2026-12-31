// battle_value_tables.cpp - see battle_value_tables.h. The places are those of the game's records (game_records.h), by the names
// they have there.
#include "battle_value_tables.h"
#include "game/battle/memory/game_records.h"
#include <algorithm>
#include <deque>
#include <string>

namespace battle_values {
namespace {

template <class T> Column column(const char* name, Field<T> place) { return {name, place.offset, (u32)sizeof(T)}; }
template <class T> Column column(const char* name, Fields<T> places, u32 which) { return {name, places.at(0, which), (u32)sizeof(T)}; }

std::vector<Column> of_weapons() {
    using namespace weapon_row;
    return {
        column("folder", folder),
        column("ammunition", ammunition),
        column("ammo_a_shot", ammo_a_shot),
        column("between_shots", between_shots),
        column("between_bursts", between_bursts),
        column("spread", spread),
        column("unknown_02", unknown_02),
        column("burst", burst),
        column("reach", reach),
        column("shot_speed", shot_speed),
        column("tilt", tilt),
        column("shot_number", shot_number),
        column("lock_least", lock_least),
        column("lock_most", lock_most),
        column("aim_up", aim_up),
        column("aim_round", aim_round),
        column("aim_step", aim_step),
        column("targets", targets),
        column("shots_at_once", shots_at_once),
        column("waits_for_move", waits_for_move),
        column("recoil", recoil),
        column("value", value),
        column("best_distance", best_distance),
    };
}

std::vector<Column> of_shots() {
    using namespace shot_row;
    return {
        column("looks", looks),
        column("speed_gain", speed_gain),
        column("drag", drag),
        column("gravity", gravity),
        column("speed_loss", speed_loss),
        column("bend", bend),
        column("lightness", lightness),
        column("bounce", bounce),
        column("damage", damage),
        column("fuse", fuse),
        column("reach", reach),
        column("range", range),
        column("seek_distance", seek_distance),
        column("seek_cone", seek_cone),
        column("choose_every", choose_every),
        column("top_speed", top_speed),
        column("flags", flags),
        column("beam", beam),
        column("seeks_aside", seeks_aside),
        column("half_60", half_60),
        column("temperature", temperature),
        column("keeps_level", keeps_level),
        column("push", push),
        column("child", child),
        column("children", children),
        column("palettes_on", word_76),
    };
}

std::vector<Column> of_vehicles() {
    using namespace vehicle_row;
    return {
        column("species", species),
        column("weapon", vehicle_row::weapon),
        column("second_weapon", second_weapon),
        column("third_weapon", third_weapon),
        column("speed", speed),
        column("reverse_speed", reverse_speed),
        column("reverse_acceleration", reverse_acceleration),
        column("acceleration", acceleration),
        column("braking", braking),
        column("slowing", slowing),
        column("steering", steering),
        column("steering_back", steering_back),
        column("most_steering", most_steering),
        column("half_326", half_326),
        column("life", life),
        column("half_332", half_332),
        column("hover_turning", hover_turning),
        column("hover_most_turn", hover_most_turn),
        column("climb", climb),
        column("drag", drag),
        column("roll", roll),
        column("pitch", pitch),
        column("turns_by_roll", turns_by_roll),
        column("roll_sharply", roll_sharply),
        column("highest", highest),
        column("most_rolling", most_rolling),
        column("most_pitching", most_pitching),
        column("most_rolling_back", most_rolling_back),
        column("most_pitching_back", most_pitching_back),
        column("rolling", rolling),
        column("rolling_back", rolling_back),
        column("pitching", pitching),
        column("pitching_back", pitching_back),
        column("sneaks", sneaks),
        column("friction", friction),
        column("half_380", half_380),
        column("ram_force", ram_force),
        column("blast_radius", blast_radius),
        column("most_crates", most_crates),
        column("burns_from", burns_from),
    };
}

std::vector<Column> of_units() {
    using namespace unit_row;
    return {
        column("life", life),
        column("top_speed", top_speed),
        column("top_speed_carrying", top_speed_carrying),
        column("top_speed_heavy", top_speed_heavy),
        column("push", push),
        column("brake", brake),
        column("turn", turn),
        column("jump", jump),
        column("blow_damage", blow_damage),
        column("throw_strength", throw_strength),
        column("own_weapon", own_weapon),
        column("own_vehicle", own_vehicle),
        column("sneaks", sneaks),
        column("never_grabs", never_grabs),
        column("look_distance", look_distance),
        column("aim_quickness", aim_quickness),
        column("aim_freedom", aim_freedom),
        column("warmth_kept", warmth_kept),
        column("struggle_presses", struggle_presses),
        column("struggle_pause", struggle_pause),
        column("stun_limit", stun_limit),
        column("stun_steps", stun_steps),
        column("alike", alike),
        column("model", unit_row::model),
        column("half_10", half_10),
        column("half_14", half_14),
        column("half_18", half_18),
        column("half_22", half_22),
        column("half_36", half_36),
    };
}

// The numbers of the records that have no name yet are in the files all the same, or the files would not say it all
void name_the_rest(Table& table) {
    static std::deque<std::string> names;         // the columns point into them
    for (u32 offset = 0; offset < table.record_bytes; offset += 4) {
        const auto within = [offset](const Column& known) { return known.offset >= offset && known.offset < offset + 4; };
        if (std::any_of(table.columns.begin(), table.columns.end(), within)) continue;
        names.push_back("word_" + std::to_string(offset));
        table.columns.push_back({names.back().c_str(), offset, 4});
    }
}

// The settings of a map but for when crates and power-ups fall, which its own text says (level_texts.h)
std::vector<Column> of_maps() {
    using namespace level_row;
    return {
        column("motion_1", motion, 0),
        column("falling", motion, 1),
        column("motion_3", motion, 2),
        column("cold_limit", cold_limit),
        column("lava_temperature", lava_temperature),
        column("song", song),
        column("pause", pause),
        column("word_108", word_108),
        column("word_112", word_112),
        column("hidden_toy_1", level_row::hidden_toys, 0),
        column("hidden_toy_2", level_row::hidden_toys, 1),
    };
}

std::vector<Table> make_tables() {
    std::vector<Table> all = {
        {"weapons", weapon_row::SIZE, of_weapons(), {}},
        {"shots", shot_row::SIZE, of_shots(), {{"kind", 0, 4}}},
        {"vehicles", vehicle_row::SIZE, of_vehicles(), {}},
        {"units", unit_row::SIZE, of_units(), {}},
        {"toys", 12, {{"kind", 0, 4}, {"number", 4, 4}, {"picture", 8, 4}}, {}},
        {"powerups", 0, {}, {{"amount", 0, 4}, {"word_0", 4, 4}}},
    };
    for (Table& table : all) name_the_rest(table);
    all.push_back({"maps", level_row::SIZE, of_maps(), {}});
    all.push_back({"recipes", 24,
                   {{"shape_1", 0, 2}, {"shape_1_blue", 2, 2}, {"shape_2", 4, 2}, {"shape_2_blue", 6, 2}, {"shape_3", 8, 2}, {"shape_3_blue", 10, 2},
                    {"shape_4", 12, 2}, {"shape_4_blue", 14, 2}, {"shape_5", 16, 2}, {"shape_5_blue", 18, 2}, {"shape_6", 20, 2}, {"shape_6_blue", 22, 2}}, {}});
    return all;
}

} // namespace

const std::vector<Table>& tables() {
    static const std::vector<Table> k_all = make_tables();
    return k_all;
}

} // namespace battle_values
