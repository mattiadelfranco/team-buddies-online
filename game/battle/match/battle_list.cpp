// battle_list.cpp - the battles there are to choose from: the game's maps, from the table BATTLE SELECT reads on the disc,
// and the custom levels. It needs the disc alone, not the game running: the launcher has the list from the run that makes
// the maps' pictures too (launcher_files.h), so that a battle can be chosen before the game is started.
#include "battle_list.h"
#include "battle_setup.h"
#include "game/console/psx.h"
#include "game/data/archive.h"
#include "game/data/battle_maps.h"
#include "game/data/disc_files.h"
#include "game/data/disc_texts.h"
#include "shared/tbmap.h"
#include <algorithm>

namespace {

// The disc's table: after a head of 4 bytes, for each map how many battles it has and which is its first (counted from the
// table's start), then the battles: most teams, type, and in two bytes the mission
constexpr size_t WORD = 4;
constexpr u32 MAPS_IN_TABLE = 46;

std::vector<std::vector<BattleOffered>> read_table() {
    std::vector<u8> table;
    disc_file(archive::BATTLES, table);
    const auto half = [&](size_t at) { return at + 2 <= table.size() ? (u32)(table[at] | table[at + 1] << 8) : 0; };
    if (half(2) != MAPS_IN_TABLE) {
        plog("battle list: the disc's table of battles does not read as one\n");
        return {};
    }
    std::vector<std::vector<BattleOffered>> maps(MAPS_IN_TABLE);
    for (u32 map = 0; map < MAPS_IN_TABLE; map++) {
        const size_t entry = WORD * (1 + map), first = half(entry + 2);
        for (size_t battle = first; battle < first + half(entry); battle++)
            if (WORD * (battle + 1) <= table.size()) maps[map].push_back({table[WORD * battle], table[WORD * battle + 1], half(WORD * battle + 2)});
    }
    return maps;
}

const std::vector<std::vector<BattleOffered>>& maps_of_disc() {
    static const std::vector<std::vector<BattleOffered>> maps = read_table();
    return maps;
}

const BattleOffered* battle_of_type(const std::vector<BattleOffered>& battles, u32 record) {
    for (const BattleOffered& battle : battles) if (battle.record == record) return &battle;
    return nullptr;
}

// The rules of a level's own battle: those of the disc's map it takes them from, or of the first map with that type
const BattleOffered* battle_with_rules(const tbmap::Map& level, const tbmap::Battle& own) {
    const u32 record = tbmap::type_of_mode(own.mode).record;
    const size_t map = (size_t)(own.rules >= 0 ? own.rules : level.base);
    if (map < maps_of_disc().size())
        if (const BattleOffered* battle = battle_of_type(maps_of_disc()[map], record)) return battle;
    for (const std::vector<BattleOffered>& battles : maps_of_disc())
        if (const BattleOffered* battle = battle_of_type(battles, record)) return battle;
    return nullptr;
}

// A custom level has battles of its own, or those of the map it stands in for: the types it wants, for as many teams as
// it has bases
std::vector<BattleOffered> battles_of_level(const tbmap::Map& level) {
    std::vector<BattleOffered> battles;
    for (const tbmap::Battle& own : level.battles)
        if (const BattleOffered* rules = battle_with_rules(level, own)) battles.push_back({(u32)own.players, rules->record, rules->mission});
    if (!level.battles.empty() || (size_t)level.base >= maps_of_disc().size()) return battles;
    const u32 bases = (u32)std::max(level.bases, 2);
    for (const BattleOffered& of_base : maps_of_disc()[(size_t)level.base])
        if (!level.modes || (level.modes & tbmap::mode_of_record(of_base.record)))
            battles.push_back({std::min(of_base.most_teams, bases), of_base.record, of_base.mission});
    return battles;
}

// The port's own two maps, made from one of the disc's (Four Fords, The Great Flood), have its Death Match alone
std::vector<BattleOffered> battles_of_made(u32 made_from) {
    std::vector<BattleOffered> battles;
    if (made_from >= maps_of_disc().size()) return battles;
    for (const BattleOffered& of_base : maps_of_disc()[made_from])
        if (of_base.record == tbmap::type_of_mode(tbmap::DEATHMATCH).record) battles.push_back(of_base);
    return battles;
}

// A name or a word of the game goes in a line without what separates them there
std::string in_a_line(const std::string& words) {
    std::string out;
    for (const char ch : words) out += ch == ' ' || ch == '|' || ch == '/' || ch == '\n' ? '_' : ch;
    return out;
}

std::string joined(const std::vector<std::string>& parts, const char* between) {
    std::string all;
    for (const std::string& part : parts) all += (&part == &parts.front() ? "" : between) + part;
    return all;
}

std::string map_line(u32 map, const std::vector<BattleOffered>& battles) {
    std::vector<std::string> records;
    for (const BattleOffered& battle : battles) records.push_back(std::to_string(battle.record) + "/" + std::to_string(battle.most_teams));
    return std::to_string(map) + ":" + joined(records, ",") + ";";
}

// What the rows of BATTLE SELECT say, in English (the launcher has them in its own languages), and what they stand for
std::string words_line() {
    constexpr size_t FIRST_LENGTH = 160, FIRST_TOYS = FIRST_LENGTH + BATTLE_LENGTHS, TOYS = 25;   // of the text's lines
    const std::vector<std::string> text = disc_texts::lines(0);
    if (text.size() < FIRST_TOYS + TOYS) return "";
    std::vector<std::string> lengths, seconds, toys, points;
    for (u32 i = 0; i < BATTLE_LENGTHS; i++) {
        lengths.push_back(in_a_line(text[FIRST_LENGTH + i]));
        seconds.push_back(std::to_string(battle_length_seconds(i)));
    }
    for (size_t i = 0; i < TOYS; i++) toys.push_back(in_a_line(text[FIRST_TOYS + i]));
    for (u32 type = 0; type < (u32)tbmap::BATTLE_TYPE_COUNT; type++) points.push_back(std::to_string(battle_points_to_win(type)));
    return "TBTEXT 1 limits=" + joined(lengths, "|") + " toys=" + joined(toys, "|") + " seconds=" + joined(seconds, "|") +
           " points=" + joined(points, "|");
}

}  // namespace

std::vector<BattleOffered> battles_offered(u32 map) {
    if (const tbmap::Map* level = battle_maps::custom_level(map)) return battles_of_level(*level);
    if (const int made_from = battle_maps::made_from(map); made_from != battle_maps::NONE) return battles_of_made((u32)made_from);
    return map < maps_of_disc().size() ? maps_of_disc()[map] : std::vector<BattleOffered>{};
}

std::string battle_list_lines() {
    constexpr u32 MAPS_MOST = 64;   // the launcher takes as many
    const std::string words = words_line();
    if (maps_of_disc().empty() || words.empty()) return "";
    std::string maps, names, most_buddies;
    std::vector<std::string> armed;
    for (u32 map = 0; map < MAPS_MOST; map++) {
        const std::vector<BattleOffered> battles = battles_offered(map);
        if (battles.empty()) continue;
        maps += map_line(map, battles);
        const tbmap::Map* level = battle_maps::custom_level(map);
        if (!level) continue;
        const std::string number = std::to_string(map);
        names += number + "=" + in_a_line(level->name) + "/" + level->id + "|";
        if (level->team_max) most_buddies += number + ":" + std::to_string(level->team_max) + ";";
        if (!level->weapons.empty()) armed.push_back(number);
    }
    return "TBMAPS 1 " + maps + "\n" + words + "\nTBPACKS 1 " + names + "\nTBBUDDIES 1 " + most_buddies + "\nTBARMED 1 " + joined(armed, ",");
}
