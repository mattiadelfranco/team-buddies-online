// tbmap.h - custom levels: the .tbmap package (a zip file) and what the port takes from it.
// The format's reference: docs/TBMAP_FORMAT.md.
//
// A package holds:
//   manifest.json   {"format": 1, "id": "author.map-name", "version": "1.0.0", "name": "...", "author": "...",
//                    "description": "...", "base": 6, "modes": ["deathmatch", "capture"]}
//                   base: the game's BATTLE SELECT map (0-45) whose world the level plays in: its crate contents,
//                   music, rules and player count; modes: the battle types offered (deathmatch, bombball,
//                   domination, capture), each one the base map has (none given: all of them).
//   level.bind      the level: the BIND of a BUDDIES.DAT level entry (TIM, TIM.BND, MDL.BND, PLD, PND, CL2, PTH),
//   or level/       the same files one by one, put together in that order (by their extensions).
//   textures/       <hash>.png: pictures drawn in place of the game's texels while the level is picked (texpack.h).
//   music.mp3       the level's own battle music, played in place of the game's track (game/audio/battle_music.cpp).
// id: a-z 0-9 . - _, no dot first or last, not a Windows device name (con, nul, com1...): it names the file in maps/.
// Any other file is kept for later formats and the launcher (preview.png ...) and ignored here.
// No code from a package ever runs: it is data the game reads as one of its own levels.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace tbmap {

typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int32_t s32;
typedef int64_t s64;

const int FORMAT = 2;                       // the newest manifest format this build reads (docs/TBMAP_FORMAT.md)
const u32 MAX_LEVEL_BYTES = 8u << 20;       // a level's BIND, at most (main RAM is 16 MB, rec.h)
const u32 MAX_PACKAGE_BYTES = 32u << 20;    // a .tbmap file, at most
inline constexpr int MOST_TEAMS = 12;              // in a battle, each with a base
const u32 MOST_GROUPS = 8;                  // of the units a level places; each is a team to the game (team_table.h)
// A PNG is small on disk and big once read (4 bytes a pixel): a picture is at most PNG_MAX_SIDE on each side, and the
// pictures of one level (its textures/ and loading.png) at most MAX_LEVEL_PIXELS together (4 such pictures, 64 MB
// read). parse() turns a package over either down (the game, the launcher, a level that came from the host);
// png_read reads no bigger picture.
const u32 PNG_MAX_SIDE = 2048;
const u64 MAX_LEVEL_PIXELS = 4ull * PNG_MAX_SIDE * PNG_MAX_SIDE;

// The level's own HD models (hd/): so many files at most, each so large. Their pictures count among the level's.
const size_t MAX_HD_FILES = 256;
const u32 MAX_HD_BYTES = 8u << 20;

// The strength stars of a battle's teams, 0 to 5 each, by the team's number. What hits a team's buddies does 1 / (stars + 1) of
// its damage, a point at least (ENG 8005B54C). As text, between the game and its launcher: a digit a team
inline constexpr int MOST_STARS = 5;
using TeamStars = std::array<u8, MOST_TEAMS>;
inline std::string stars_as_text(const TeamStars& stars) {
    std::string text;
    for (const u8 of_team : stars) text += (char)('0' + of_team);
    return text;
}
inline bool stars_from_text(const std::string& text, TeamStars& stars) {   // the teams that are not said have none
    if (text.size() > stars.size() || text.find_first_not_of("012345") != std::string::npos) return false;
    stars = {};
    for (size_t i = 0; i < text.size(); i++) stars[i] = (u8)(text[i] - '0');
    return true;
}

// How many Buddies a team of a battle can have at most, once for the game, the rooms, the levels and the launcher: the battle
// or its level picks a number from the first, which is the game's own, to the second (six.cpp, g_team_max)
inline constexpr int FEWEST_MEMBERS = 4, MOST_MEMBERS = 12;
// More buddies in all than six teams of six build, carry and watch more than the original limits have room for
constexpr bool needs_extended_limits(int teams, int members) { return teams * members > 6 * 6; }
inline constexpr bool members_allowed(int most) { return most >= FEWEST_MEMBERS && most <= MOST_MEMBERS; }

enum Mode : u32 { DEATHMATCH = 1, BOMBBALL = 2, DOMINATION = 4, CAPTURE = 8 };

// The types of battle, once for the game, the rooms, the levels and the launcher, in BATTLE SELECT's order: a room and the
// launcher name a type by its place here (BattleSetup::type). One more is a line at the end, its card in battle_types.cpp
// and its title's Italian and Spanish in launcher/ui/words.inc. The game's own BATTLE SELECT has a row of four.
struct BattleType {
    const char* title;         // as the launcher and Discord show it, in English
    const char* key;           // as a level names it: in "modes", "battles" and rules/<key>.bin
    Mode mode;
    u32 record;                // the game's number for it: setup::BattleType, and the records of BATTLE SELECT's map table
};
inline constexpr BattleType BATTLE_TYPES[] = {
    {"Death Match", "deathmatch", DEATHMATCH, 1},
    {"Bomb Ball", "bombball", BOMBBALL, 4},
    {"Domination", "domination", DOMINATION, 3},
    {"Capture", "capture", CAPTURE, 2},
};
inline constexpr int BATTLE_TYPE_COUNT = (int)(sizeof BATTLE_TYPES / sizeof *BATTLE_TYPES);

// the mode with that name, or of the battle type the game numbers so; 0: there is none
inline u32 mode_of_key(const std::string& key) {
    for (const BattleType& type : BATTLE_TYPES) if (key == type.key) return type.mode;
    return 0;
}
inline u32 mode_of_record(u32 record) {
    for (const BattleType& type : BATTLE_TYPES) if (record == type.record) return type.mode;
    return 0;
}
// a mode's battle type; every mode has one
inline const BattleType& type_of_mode(u32 mode) {
    for (const BattleType& type : BATTLE_TYPES) if (mode == type.mode) return type;
    return BATTLE_TYPES[0];
}

struct Image { int w = 0, h = 0; std::vector<u32> rgba; };   // RGBA8 (r in the low byte), straight alpha

// format 2: one battle BATTLE SELECT offers on the level (a record of its map table, battle_list.cpp)
struct Battle {
    u32 mode = 0;              // one Mode
    int players = 4;           // the most players (2 to 6)
    int rules = -1;            // the game's map (0-45) whose battle of this type gives the rules (its mission script);
                               // -1: the base map's, else the first of the game's maps that has the type
};

// A weapon set (docs/TBWEAPONS_FORMAT.md) can have toys of its own, numbered after the game's 180: each is kept at the
// place of a toy no battle of the disc gives. The place of toy number `toy` of a level's lists.
const int NEW_TOYS = 4;
inline int toy_place(int toy) {
    static const int k_places[NEW_TOYS] = {36, 45, 49, 55};
    return toy >= 180 && toy < 180 + NEW_TOYS ? k_places[toy - 180] : toy;
}

struct Map {
    std::string file;          // where it was read from
    std::string id, version, name, author, description;
    int base = -1;             // BATTLE SELECT map the level stands in for
    int made_from = -1;        // the game's level it was made from (0-47; a story level, not base), -1 not said
    u32 modes = 0;             // Mode bits asked for (0: all the base map has); with battles, theirs
    int bases = 0;             // the level's bases (PLD block 0): the most teams of a battle on it
    std::vector<Battle> battles;   // format 2: the battles offered (empty: the base map's)
    // format 2: the 6 crates' toys (normal, mega), 0-179 (TOYS.BIN) or a new toy of the level's weapon set, here as its
    // place (toy_place); empty: the game's
    std::vector<std::pair<int, int>> crates;
    bool big_pads = false;     // "pad_size": 3: pads of 3 x 3 squares, and crates has 6 more pairs (big_pad.cpp)
    // format 2: the crate zones' settings, a row per zone in PLD block 3's order: [init0, init1, start0, start1, end0,
    // end1, rate0, rate1, max0, max1] (stream 0 normal crates, 1 mega; game ticks); has_zones false: the base map's
    std::vector<std::array<s32, 10>> zones;
    bool has_zones = false;
    // format 2: the timed power-ups, one per point of PLD block 12 in its order (seconds as LEVELS.BIN has them; items:
    // toys, one of them at random each time); has_powerups false: the base map's
    struct Powerup { u32 once, every, start, end; std::vector<u32> items; };
    std::vector<Powerup> powerups;
    bool has_powerups = false;
    // format 2: what is in the hidden crates, one per record of PLD block 8 in its order: a toy (0-179), or -1 what the
    // record says; empty: every one what its record says
    std::vector<int> hidden;
    bool fixed_starts = false; // format 2: "starts": "fixed": team n starts at the level's base n (PLD block 0) in every
                               // battle; false: the bases are drawn as on the game's maps
    int team_max = 0;          // format 2: "buddies": the most a team can have (FEWEST_MEMBERS to MOST_MEMBERS); 0 not said
    std::vector<std::pair<u32, std::vector<u8>>> rules;          // format 2: rules/<type>.bin, a mission script per Mode
    std::vector<std::pair<std::string, std::vector<u8>>> units;  // format 2: units/ST*.BIN, unit stats by file name
    std::shared_ptr<const Image> loading;   // format 2: loading.png, without what is seen through; nullptr none
    std::vector<u8> weapons;   // weapons.json: the level's own weapon set (docs/TBWEAPONS_FORMAT.md, read by weapon_set.cpp); empty none
    int music = -1;            // format 2: the battle music, one of the game's 8 tracks (TEAMBUDG.XA's channels); -1 the base map's
    std::vector<u8> song;      // music.mp3: the level's own battle music, in place of the track above; empty none
    std::vector<u8> level;     // the BIND
    std::vector<std::pair<u64, std::vector<u8>>> textures;   // textures/<16 hex digits>.png: texture pictures (texpack.h)
    std::vector<u64> blended;  // "ground_pictures" with "edges": "soft": those of them that blend with the ground beside (hd_blended_edge.h)
    std::vector<std::pair<std::string, std::vector<u8>>> hd;   // hd/: the level's own HD models and the list of where they stand (hd_scene.h)
    u64 hash = 0;              // FNV-1a of the whole .tbmap file: the same package on every machine
};

// The files of a zip archive (stored or deflated), by name. False with err set for a damaged or unsupported archive.
bool unzip(const std::vector<u8>& zip, std::vector<std::pair<std::string, std::vector<u8>>>& files, std::string& err);

// Every file of a zip archive in turn: fn(name, mode, bytes), mode the Unix mode its maker stored (0: none, a
// Windows zip), bytes the file's (fn may take them); false from fn stops (err is then fn's). At most max_files
// entries, each at most max_bytes. False with err set for a damaged or unsupported archive.
bool unzip_each(const std::vector<u8>& zip, u32 max_files, u64 max_bytes,
                const std::function<bool(const std::string& name, u32 mode, std::vector<u8>& bytes)>& fn, std::string& err);

// A package from its bytes (file: its name, for messages). False with err set when it is not a usable package.
bool parse(const std::vector<u8>& bytes, const std::string& file, Map& out, std::string& err);

// What is inside the level's seven files and in a mission script (tbmap_level.cpp): every count, offset and index the
// game would take from them. parse() refuses a package that fails them. False with err set to what is wrong.
// A level is w x h tiles (each a multiple of 8, 16 to 120; the game's own are 64 x 64): check_level gives them, and a
// script's places are checked against them.
bool check_level(const std::vector<u8>& level, std::string& err, int* w = nullptr, int* h = nullptr);
bool check_script(const std::vector<u8>& bytes, const std::string& what, std::string& err, int w = 64, int h = 64);
// The operations of a script's conditions that the port adds to the game's 21 (rule_operations.cpp): the first one's number
// and how many. Their value holds a team in its high half: a number, or the owner of sensor A's zone.
const u32 NEW_OPERATION = 32, NEW_OPERATIONS = 4, ZONE_OWNER = 0xFFFF;
// A list of a script's rule, sensor or ending longer than the game has room for goes on in more records, the record's
// parts, after all the others. Where the file says which goes on in which is in the header (+12, 0: nowhere): a count,
// then for each part its kind (0 a rule, 1 a sensor, 2 an ending), the record before it and its own number in its kind.
// Only for a script that passed check_script.
void split_script(std::vector<u8>& script);

// The .tbmap files in a folder, sorted by name.
std::vector<std::string> list(const std::string& dir);

// A BIND from its files, in the order given, laid out as the game's own: names upper case, the first file right
// after the table, each next one 4-byte aligned after a 4-byte gap, the same
// gap at the end.
std::vector<u8> make_bind(const std::vector<std::pair<std::string, std::vector<u8>>>& files);
// The files of one, by name, as they are there. False when it is not one.
bool read_bind(const std::vector<u8>& bind, std::vector<std::pair<std::string, std::vector<u8>>>& files);

// A JSON text (a manifest, what the maps server answers). False when it is not one.
struct Json {
    enum Kind { NUL, BOOL, NUM, STR, ARR, OBJ } kind = NUL;
    double num = 0;
    bool b = false;
    std::string str;
    std::vector<Json> arr;
    std::map<std::string, Json> obj;
    const Json* get(const char* k) const {
        auto it = obj.find(k);
        return kind == OBJ && it != obj.end() ? &it->second : nullptr;
    }
};
bool json_read(const std::string& text, Json& out);

u64 fnv(const u8* p, size_t n, u64 h = 1469598103934665603ull);

// Raw deflate data (RFC 1951) into out, at most limit bytes. False for damaged data or more than limit.
bool inflate(const u8* in, size_t n, std::vector<u8>& out, size_t limit);
u32 crc32(const u8* p, size_t n, u32 c = 0);

// PNG (8-bit gray, gray+alpha, RGB, RGBA; palette of 1-8 bits; not interlaced) into img. False for another kind.
bool png_read(const u8* data, size_t n, Image& img, u32 max_side = PNG_MAX_SIDE);
// a PNG's size from its header, without reading the picture; false: not a PNG
bool png_size(const u8* data, size_t n, u32& w, u32& h);
// img as a PNG (RGBA8, stored without compression)
std::vector<u8> png_write(const Image& img);

}  // namespace tbmap
