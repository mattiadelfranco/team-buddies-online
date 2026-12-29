// animations.cpp - see animations.h. What the texts look like: animations/README.md
#include "animations.h"
#include "text_file.h"
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "shared/files.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>

namespace animations {
namespace {

using text_file::Line, text_file::Lines;

// Their numbers are their places here, from 1 on
constexpr const char* NAMES[] = {
    "AGENT0",  "AGENT1",  "AGENT3",  "AGENT4",  "AGENT5",  "AGENT6",  "AGENT7",  "AGENT8",  "AGENT9",  "AGENT10", "AGENT11",
    "AGENT12", "AGENT13", "AGENT14", "AGENT15", "AGENT16", "AGENT17", "AGENT18", "AGENT19", "AGENT20", "AGENT21", "AGENT22",
    "AGENT23", "AGENT24", "AGENT25", "AGENT26", "AGENT27", "AGENT28", "MECH", "BADDIE_BOSS",
    "WEAP_1", "WEAP_2", "WEAP_3", "WEAP_4", "WEAP_5", "WEAP_6", "WEAP_7", "WEAP_8", "WEAP_10", "WEAP_11", "WEAP_12", "WEAP_13", "WEAP_14",
};
const char* const MOVES = "moves";

std::vector<Animation> s_animations;                  // by their numbers; the first has no bones
std::map<u32, UnitMoves> s_moves;                     // by the type of unit
u64 s_hash;

// ---------------------------------------------------------------- the files
// In animations/ beside the program (a build from the sources), or in maker/, where a release has them (level_texts.cpp)
std::string path_of(const std::string& name) {
    const std::string own = g_base_dir + "animations" + PATH_SEP + name + ".txt";
    return file_exists(own) ? own : g_base_dir + "maker" + PATH_SEP + "animation_" + name + ".txt";
}

void add_to_hash(const Lines& lines) {
    const auto add = [](char letter) { s_hash = (s_hash ^ (u8)letter) * 1099511628211ull; };   // FNV-1a, 64 bits
    for (const Line& line : lines) {
        for (const std::string_view word : line.words) {
            for (const char letter : word) add(letter);
            add(' ');
        }
        add('\n');
    }
}

// What `make` makes of the lines of a text; one that is wrong ends the program, saying where
template <class Make> auto made_of(const std::string& name, Make make) {
    const std::string path = path_of(name);
    std::ifstream file(std::filesystem::u8path(path), std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(file), {}};
    if (text.empty()) fatal("A file of the game is missing:\n%s\nInstall the game again.", path.c_str());
    try {
        const Lines lines = text_file::lines_of(text);
        add_to_hash(lines);
        return make(lines);
    } catch (const text_file::Error& error) {
        fatal("%s\n%s", path.c_str(), error.what());
    }
}

// ---------------------------------------------------------------- an animation
Pose pose_in(const Line& line) {
    constexpr int LAST_ANGLE = 4095, FARTHEST = 4096;
    line.expect(6);
    Pose pose;
    for (size_t i = 0; i < 3; i++) pose.angles[i] = (s16)line.whole(i, 0, LAST_ANGLE);
    for (size_t i = 0; i < 3; i++) pose.place[i] = (s16)line.whole(3 + i, -FARTHEST, FARTHEST - 1);
    return pose;
}

Animation animation_in(const Lines& lines) {
    constexpr int MOST_FRAMES = 2000;
    if (lines.empty() || lines[0].words[0] != "poses") throw text_file::Error(1, "the text has to begin with how many poses there are");
    lines[0].expect(2);
    const size_t frames = (size_t)lines[0].whole(1, 1, MOST_FRAMES);
    const std::string right = "every bone has to have " + std::to_string(frames) + " poses";
    std::vector<Pose> poses;
    for (size_t i = 1; i < lines.size(); i++) {
        const bool is_bone = lines[i].words[0] == "bone", has_to_be = (i - 1) % (frames + 1) == 0;
        if (is_bone != has_to_be) lines[i].wrong(right);
        if (!is_bone) poses.push_back(pose_in(lines[i]));
    }
    if (poses.empty() || (lines.size() - 1) % (frames + 1)) lines.back().wrong(right + ", and here the text ends");
    return Animation((u32)frames, std::move(poses));
}

// ---------------------------------------------------------------- the moves
struct Sort { std::string_view name; u16 number; };
constexpr Sort BODIES[] = {{"animal", moveset::ANIMAL_BODY}, {"other", moveset::OTHER_BODY}, {"buddy", moveset::BUDDY_BODY}};
constexpr Sort CLIPS[] = {
    {"laden", clip::LADEN}, {"jump", clip::JUMP}, {"kick", clip::KICK}, {"idle", clip::IDLE}, {"lookout", clip::LOOKOUT}, {"victory", clip::VICTORY},
    {"order", clip::ORDER}, {"celebrate", clip::CELEBRATE}, {"brake", clip::BRAKE}, {"death", clip::DEATH}, {"sort_10", clip::SORT_10},
    {"defeat", clip::DEFEAT},
};

template <size_t COUNT> u16 number_in(const Sort (&sorts)[COUNT], const Line& line, size_t word) {
    const auto found = std::find_if(std::begin(sorts), std::end(sorts), [&](const Sort& one) { return one.name == line.words[word]; });
    if (found == std::end(sorts)) line.wrong("\"" + std::string(line.words[word]) + "\" is not known");
    return found->number;
}

bool is_of_buddy(const Line& line, size_t word) {
    const std::string_view whose = line.words[word];
    if (whose != "buddy" && whose != "own") line.wrong("the poses are \"own\" or of the \"buddy\"");
    return whose == "buddy";
}

UnitMoves unit_in(const Line& line) {                  // unit 0 AGENT19 buddy, or unit 6 like 1
    constexpr std::string_view AGENT = "AGENT";
    UnitMoves unit;
    line.expect(4);
    unit.like_buddy = line.words[2] == "like";
    if (unit.like_buddy) {
        line.whole(3, unit_type::BUDDY, unit_type::BUDDY);
        return unit;
    }
    if (line.words[2].substr(0, AGENT.size()) != AGENT) line.wrong("the animation of a unit is called AGENT and a number");
    unit.poses = (u16)line.whole(line.words[2].substr(AGENT.size()), 0, UINT16_MAX);
    unit.body = number_in(BODIES, line, 3);
    return unit;
}

Gait gait_in(const Line& line) {                       // walk 0 4 15 19 own 1
    line.expect(7);
    return {(u16)line.u16(1), (u16)line.u16(2), (u16)line.u16(3), (u16)line.u16(4), is_of_buddy(line, 5), (u16)line.u16(6)};
}

Clip clip_in(const Line& line) {                       // kick 40 48 own 0
    line.expect(5);
    const u16 whose = is_of_buddy(line, 3) ? clip::POSES_OF_BUDDY : 0;
    return {(u16)line.u16(1), (u16)line.u16(2), (u16)(number_in(CLIPS, line, 0) | whose | line.u16(4))};
}

std::map<u32, UnitMoves> moves_in(const Lines& lines) {
    std::map<u32, UnitMoves> all;
    UnitMoves* unit = nullptr;
    for (const Line& line : lines) {
        if (line.words[0] == "unit") {
            const UnitMoves read = unit_in(line);
            const auto added = all.emplace((u32)line.u16(1), read);
            if (!added.second) line.wrong("this unit is there twice");
            unit = &added.first->second;
        } else if (!unit || unit->like_buddy) {
            line.wrong("a move has to come after the unit it is of");
        } else if (line.words[0] == "walk") {
            unit->gaits.push_back(gait_in(line));
        } else {
            unit->clips.push_back(clip_in(line));
        }
    }
    return all;
}

} // namespace

Pose Animation::pose(u32 bone, u32 frame) const {
    if (bone >= bones()) return {};
    return poses_[bone * frames_ + std::min(frame, frames_ - 1)];
}

u32 number_of(const std::string& name) {
    const auto found = std::find(std::begin(NAMES), std::end(NAMES), name);
    if (found == std::end(NAMES)) fatal("The game has no animation %s.", name.c_str());
    return (u32)(found - std::begin(NAMES)) + 1;
}

const Animation& numbered(u32 number) { return s_animations[number < s_animations.size() ? number : NONE]; }

const UnitMoves& moves_of(u32 unit_type) {
    static const UnitMoves NO_MOVES;
    const auto found = s_moves.find(unit_type);
    return found == s_moves.end() ? NO_MOVES : found->second;
}

void open() {
    s_hash = 14695981039346656037ull;
    s_animations.assign(1, {});
    for (const char* name : NAMES) s_animations.push_back(made_of(name, animation_in));
    s_moves = made_of(MOVES, moves_in);
    plog("animations: fnv %016llx\n", (unsigned long long)s_hash);
}

u64 hash() { return s_hash; }

} // namespace animations
