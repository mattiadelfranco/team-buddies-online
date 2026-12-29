// tbmap_level.cpp - what is inside a custom level's files, checked before the game reads them (tbmap.h check_level).
// The game's code trusts its own disc: it takes counts, offsets and indices from these files without a look at them. A
// level can come from a stranger (the host of an online room), so every one of them is checked here, once, for the game
// and the launcher alike. The layouts: the level editor's docs/FORMATS.md; the limits are the engine's own where they are
// known, else well above what the disc's 45 levels use. All of those pass (tools/tests/level_check.cpp runs it on files).
#include "tbmap.h"

#include <algorithm>
#include <cstring>

namespace tbmap {

namespace {

typedef uint16_t u16;
typedef int16_t s16;

// A level is W x H tiles, each a multiple of 8 from 16 to 120 (the game's own: 64 x 64); half-tiles are twice that.
// The map is centred on the world's 0, 512 units a tile: 120 is the most the game's 16-bit places hold.
const int GRID_MIN = 16, GRID_MAX = 120;
bool grid_side(int v) { return v >= GRID_MIN && v <= GRID_MAX && v % 8 == 0; }
const u32 UNIT_TYPES = 62, STATICS = 188, TOYS = 180;
const u32 VEHICLES = 84 + 64;   // the game's, then the most new ones of the level's weapon set (vehicle_set.h)
const int MAX_TEAMS = 6;
// The marks of a model and of a picture that are their measures alone, and the words of such a picture (game/data/measures.h)
const u32 MODEL_OF_DISC = 0x8000, MEASURED_MODEL = 0x8001, MEASURED_PICTURE = 0x53414D50, PICTURE_WORDS = 8, ROWS_OF_COLOURS = 6;

// a part of a file: reads outside it give 0 and set bad, so a walk can check once at its end
struct Span {
    const u8* p = nullptr;
    size_t n = 0;
    mutable bool bad = false;
    bool has(size_t at, size_t len) const { return at <= n && len <= n - at; }
    u32 r8(size_t at) const { if (!has(at, 1)) { bad = true; return 0; } return p[at]; }
    u32 r16(size_t at) const { return r8(at) | r8(at + 1) << 8; }
    u32 r32(size_t at) const { return r16(at) | r16(at + 2) << 16; }
    s32 i16(size_t at) const { return (s16)r16(at); }
    s32 i32(size_t at) const { return (s32)r32(at); }
    Span sub(size_t at, size_t len) const { return has(at, len) ? Span{p + at, len} : Span{}; }
};

struct Named { std::string name; Span data; };

// ---------------------------------------------------------------- a mission script's lists
// Rules, sensors and endings hold lists, one after the other behind the record's head. The game has room for a few items of
// each; a longer list goes on in more records of the same kind, the record's parts, which split_script writes.
struct ScriptList {
    u32 count_at, count_bytes;     // where the record has the list's length
    u32 item_bytes;
    u32 room, room_in_part;        // items the game has room for, in the record and in each of its parts
    u32 most;                      // items a script may ask for
};
const u32 LONG = 120;              // the most items of a list that can go on in parts: its length is one byte in the file
const u32 RULE_HEAD = 0x1C, RULE_POINTS = 0x14, RULE_CONDITIONS = 3;
const std::vector<ScriptList> RULE_LISTS = {
    {8, 1, 8, 2, 2, LONG},         // crate zones
    {11, 1, 8, 2, 2, LONG},        // units, anywhere
    {10, 1, 16, 2, 2, LONG},       // units, at a place
    {12, 1, 4, 6, 5, LONG},        // conditions: a part keeps one place for the zone that its objects are about
    {13, 1, 8, 2, 2, LONG},        // objects
    {14, 1, 8, 2, 2, LONG},        // vehicles
    {15, 1, 16, 2, 2, LONG},       // black crates
    {16, 1, 4, 4, 4, LONG},        // animations of the ground
    {17, 1, 4, 4, 4, LONG},        // rules it makes ready
    {18, 1, 8, 4, 4, LONG},        // strengths of sensors
    {19, 1, 4, 0, 0, 0},           // not known, and in no script of the disc
    {0x18, 4, 16, 2, 2, LONG},     // vehicles it brings
};
const u32 SENSOR_HEAD = 0x30, SENSOR_NUMBER = 4, SENSOR_TEAMS = 1;
const std::vector<ScriptList> SENSOR_LISTS = {
    {0x10, 4, 8, 4, 4, LONG},      // types of unit
    {0x14, 4, 8, 6, 4, 16},        // teams: two more than there is room for, while nothing comes after them (sensor_room)
    {0x24, 4, 8, 2, 2, LONG},      // vehicles
    {0x2C, 4, 4, 2, 2, LONG},      // items
    {0x18, 4, 16, 4, 4, LONG},     // zones
};
const u32 ENDING_HEAD = 0x10;
const std::vector<ScriptList> ENDING_LISTS = {
    {4, 1, 4, 10, 10, LONG},       // conditions
    {5, 1, 4, 8, 8, 8},            // teams: a script numbers them from 0 to 7
    {6, 1, 4, 4, 4, 4},            // what it unlocks
    {12, 4, 4, 7, 7, 7},           // missions
};

bool is_ending(u32 type) { return type == 5 || type == 6 || (type >= 13 && type <= 15); }

// the lists of a record of this type, null for one that has none that can go on
const std::vector<ScriptList>* lists_of(u32 type) {
    return type == 1 ? &RULE_LISTS : type == 3 ? &SENSOR_LISTS : is_ending(type) ? &ENDING_LISTS : nullptr;
}
u32 head_size(u32 type) { return type == 1 ? RULE_HEAD : type == 3 ? SENSOR_HEAD : ENDING_HEAD; }

// how many items a list has; -1 where that means any team
s32 list_length(const Span& record, const ScriptList& list) {
    return list.count_bytes == 1 ? (int8_t)record.r8(list.count_at) : record.i32(list.count_at);
}

// how many of the list's items stay in the record itself
u32 room_of(const Span& record, const ScriptList& list) {
    const bool teams_of_sensor = &list == &SENSOR_LISTS[SENSOR_TEAMS];
    if (!teams_of_sensor) return list.room;
    const bool followed = list_length(record, SENSOR_LISTS[2]) > 0 || list_length(record, SENSOR_LISTS[3]) > 0;
    return followed ? list.room_in_part : list.room;
}

// how many more records it takes to hold all the record's lists
u32 parts_needed(const Span& record) {
    const std::vector<ScriptList>* lists = lists_of(record.r32(0));
    u32 parts = 0;
    if (!lists) return 0;
    for (const ScriptList& list : *lists) {
        const s32 left = list_length(record, list) - (s32)room_of(record, list);
        if (left > 0) parts = std::max(parts, ((u32)left + list.room_in_part - 1) / list.room_in_part);
    }
    return parts;
}

std::string num(s64 v) { return std::to_string(v); }

// a name field: its text up to the NUL, which must be there
bool name_of(const Span& s, size_t at, size_t len, std::string& out) {
    out.clear();
    for (size_t i = 0; i < len; i++) {
        const u32 c = s.r8(at + i);
        if (!c) return !s.bad;
        if (c < 0x20 || c > 0x7E) return false;
        out += (char)(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c);
    }
    return false;
}

bool ends(const std::string& s, const char* e) {
    const size_t n = strlen(e);
    return s.size() >= n && !s.compare(s.size() - n, n, e);
}

struct Check {
    std::string& err;
    int W = 64, H = 64;                              // the level's tiles (pnd_size)
    explicit Check(std::string& e) : err(e) {}
    Check(std::string& e, int w, int h) : err(e), W(w), H(h) {}
    u32 half_tiles() const { return (u32)(4 * W * H); }
    u32 sectors() const { return (u32)((W / 8) * (H / 8)); }   // squares of 8 x 8 tiles: the collision lines' lists
    bool no(const std::string& why) { err = why; return false; }

    bool bind(const Span& s, const std::string& what, u32 most, std::vector<Named>& out) {
        out.clear();
        if (s.n < 8 || memcmp(s.p, "BIND", 4)) return no(what + " is not a BIND");
        const u32 count = s.r32(4);
        if (count > most || !s.has(8, (size_t)count * 40)) return no(what + ": bad file count");
        const size_t first = 8 + (size_t)count * 40;
        for (u32 i = 0; i < count; i++) {
            Named f;
            const size_t at = s.r32(8 + 40 * i + 32), size = s.r32(8 + 40 * i + 36);
            if (!name_of(s, 8 + 40 * i, 32, f.name) || f.name.empty()) return no(what + ": a file has no proper name");
            if (at < first || at & 3 || !s.has(at, size)) return no(what + ": " + f.name + " is outside it");
            f.data = s.sub(at, size);
            out.push_back(f);
        }
        return true;
    }

    // a PlayStation picture: its palette and its pixels, each as long as its rectangle says and inside video memory; or what it measures
    // alone (game/data/measures.h), as a level made without a disc has it
    bool tim(const Span& s, const std::string& what, u32& cluts, u32& width) {
        if (s.r32(0) == MEASURED_PICTURE) {
            const u32 rows = s.r32(4 * ROWS_OF_COLOURS);
            if (s.n != 4 * PICTURE_WORDS || rows > 512) return no(what + ": the damaged measures of a picture");
            cluts = rows;
            width = 0;
            return true;
        }
        const u32 flags = s.r32(4);
        if (s.r32(0) != 0x10 || flags & ~0xFu || (flags & 7) > 3) return no(what + " is not a TIM");
        size_t at = 8;
        cluts = 0;
        for (int block = flags & 8 ? 0 : 1; block < 2; block++) {
            const u32 len = s.r32(at), x = s.r16(at + 4), y = s.r16(at + 6), w = s.r16(at + 8), h = s.r16(at + 10);
            if (s.bad || !w || !h || x + w > 1024 || y + h > 512 || len < 12 + w * h * 2 || len & 3 || !s.has(at, len))
                return no(what + ": a damaged picture");
            if (!block) cluts = w / 16 * h;
            else width = w;
            at += len;
        }
        return true;
    }

    // a 3D model: its parts, and the stream that draws each (vertices loaded into 64 places, polygons on those), or its measures. The
    // lowest bit of a length is a mark
    bool lod(const Span& s, const std::string& what, std::string& nm) {
        if (!name_of(s, 0, 32, nm)) return no(what + ": no name");
        const u32 head = s.r32(0x20), lods = head & 0xFFFF;
        const bool is_measured = head >> 16 == MEASURED_MODEL;
        if (s.bad || (head >> 16 != MODEL_OF_DISC && !is_measured) || !lods || lods > 8) return no(what + ": bad levels of detail");
        size_t at = 0x24;
        for (u32 l = 0; l < lods; l++) {
            while (s.has(at, 4) && !s.r32(at)) at += 4;
            const u32 parts = s.r16(at + 6);
            if ((s.r32(at) & ~1u) != 0x28 || s.bad || !parts || parts > 64) return no(what + ": a damaged model");
            at += 40;
            for (u32 k = 0; k < parts; k++) {
                const u32 size = is_measured ? 0 : s.r32(at + 4 + 68);      // the measures have the shape's number there, and no shape
                if ((s.r32(at) & ~1u) != 0x48 || s.bad || size & 3 || !s.has(at + 76, size)) return no(what + ": a damaged part");
                if (is_measured) { at += 76; continue; }
                const Span g = s.sub(at + 76, size);
                bool set[64] = {}, end = false;
                for (size_t o = 0; !end;) {
                    const u32 w = g.r32(o);
                    if (g.bad) return no(what + ": a drawing with no end");
                    o += 4;
                    if (!w) { end = true; break; }
                    const u32 f[4] = {w & 63, w >> 6 & 63, w >> 12 & 63, w >> 18 & 63};
                    const bool draw = w >> 31;
                    for (int i = 0; i < (draw && f[3] ? 4 : 3); i++) {
                        if (!f[i] || (draw && !set[f[i]])) return no(what + ": a polygon on a missing corner");
                        set[f[i]] = true;
                    }
                    o += draw ? (w & 0x40000000 ? 8 : 0) : 36;
                }
                at += 76 + size;
            }
        }
        return true;
    }

    // a point of the PLD: world units from the middle of the map, 512 a tile
    bool on_map(s32 x, s32 z) const { return x >= -256 * W && x <= 256 * W && z >= -256 * H && z <= 256 * H; }
    // a point of the PND: 8 a tile from the corner. The level generator's fences stand a little over the edge
    bool near_map(s32 x, s32 z) const { return x >= -16 && x <= 8 * W + 16 && z >= -16 && z <= 8 * H + 16; }

    std::vector<u32> outlines;   // PLD block 7: the points of each

    bool pld(const Span& s) {
        const std::string what = "the placements (.PLD)";
        size_t at[18];
        for (int i = 0; i < 17; i++) at[i] = 8 + (size_t)s.r32(8 + 4 * i);
        at[17] = s.n;
        if (s.bad || at[0] < 76) return no(what + ": damaged");
        for (int i = 0; i < 17; i++)
            if (at[i] & 3 || at[i] > at[i + 1] || at[i + 1] - at[i] < 4) return no(what + ": block " + num(i) + " is out of place");
        // the lists of records of one size: the block, the bytes of a record, the fewest and the most of them
        static const struct { int block; u32 size, least, most; } k_list[] = {{0, 8, 1, 16}, {1, 8, 0, 64}, {2, 8, 0, 64},
            {4, 8, 0, 256}, {5, 4, 0, 0}, {8, 4, 0, 0}, {9, 4, 0, 0}, {10, 12, 0, 64}, {11, 4, 0, 0}, {12, 4, 0, 32}, {13, 2, 0, 64},
            {14, 8, 0, 128}, {15, 8, 0, 128}};
        for (const auto& l : k_list) {
            const u32 n = s.r32(at[l.block]);
            if (n < l.least || n > l.most || (u64)n * l.size + 4 > at[l.block + 1] - at[l.block])
                return no(what + ": block " + num(l.block) + " has a bad count (" + num(n) + ")");
            for (u32 i = 0; i < n; i++) {
                const size_t r = at[l.block] + 4 + (size_t)i * l.size;
                bool ok = true;
                switch (l.block) {
                case 0: ok = on_map(s.i16(r), s.i16(r + 2)); break;
                case 12: ok = on_map(s.i16(r), s.i16(r + 2)); break;
                case 10:   // a rectangle of half-tiles: x, z, x, z
                    ok = s.r16(r) < n;
                    for (int k = 4; k < 12; k += 2) ok = ok && s.r16(r + k) <= (u32)(k & 2 ? 2 * H : 2 * W);
                    break;
                case 13: ok = s.r16(r) < half_tiles(); break;
                case 2: ok = s.r16(r + 6) <= 9; [[fallthrough]];
                default: ok = ok && on_map(s.i16(r), s.i16(r + 4));
                }
                if (!ok) return no(what + ": block " + num(l.block) + ", record " + num(i) + " is off the map or points nowhere");
            }
        }
        // block 3, the crate zones: each a list of half-tiles
        size_t o = at[3] + 4;
        const u32 zones = s.r32(at[3]);
        if (zones > 64) return no(what + ": too many crate zones");
        for (u32 i = 0; i < zones; i++) {
            const u32 n = s.r32(o);
            o += 4;
            if (!n || n > half_tiles() || o + (size_t)n * 2 > at[4]) return no(what + ": crate zone " + num(i + 1) + " is damaged");
            for (u32 k = 0; k < n; k++)
                if (s.r16(o + 2 * k) >= half_tiles()) return no(what + ": crate zone " + num(i + 1) + " is off the map");
            o = (o + (size_t)n * 2 + 3) & ~(size_t)3;
        }
        // blocks 7 and 16, the outlines of the obstacles and the units' routes: each a list of points
        u32 routes = 0;
        for (int b = 7; b <= 16; b += 9) {
            const u32 n = s.r32(at[b]);
            if (n > (b == 7 ? 256u : 10u)) return no(what + ": block " + num(b) + " has a bad count (" + num(n) + ")");
            if (b == 16) routes = n;
            o = at[b] + 4;
            for (u32 i = 0; i < n; i++) {
                if (b == 16) o += 4;
                const u32 m = s.r16(o);
                o += 4;
                if (!m || m > 255 || o + (size_t)m * 12 > at[b + 1]) return no(what + ": block " + num(b) + ", line " + num(i) + " is damaged");
                if (b == 7) outlines.push_back(m);
                o += (size_t)m * 12;
            }
        }
        // block 6, the placed units
        const u32 units = s.r16(at[6]), groups = s.r16(at[6] + 2);
        if (units > 64 || 4 + (size_t)units * 8 > at[7] - at[6] || groups > MOST_GROUPS) return no(what + ": block 6 has a bad count");
        for (u32 i = 0; i < units; i++) {
            const size_t r = at[6] + 4 + 8 * (size_t)i;
            if (s.r16(r) >= UNIT_TYPES || s.r8(r + 2) >= std::max(groups, 1u) || s.r8(r + 3) > routes || !on_map(s.i16(r + 4), s.i16(r + 6)))
                return no(what + ": unit " + num(i + 1) + " is not one of the game's, or off the map");
        }
        return s.bad ? no(what + ": damaged") : true;
    }

    // the collision lines: shapes of vertices, and per sector of the map (8 x 8 tiles, W / 8 of them a row) the edges
    // that are near it
    bool cl2(const Span& s) {
        const std::string what = "the collision lines (.CL2)";
        const u32 n = s.r32(0);
        if (s.bad || n > 256) return no(what + ": bad count");
        size_t o = 4;
        for (u32 i = 0; i < n; i++) {
            const u32 verts = s.r16(o), lists = s.r8(o + 2), outline = s.r8(o + 3);
            o += 4 + (size_t)verts * 16;
            if (s.bad || verts < 2 || verts > 256 || lists > sectors() || outline >= outlines.size() || o > s.n) return no(what + ": shape " + num(i) + " is damaged");
            for (u32 l = 0; l < lists; l++) {
                const u32 sector = s.r8(o + 4), edges = s.r16(o + 6);
                if (s.bad || sector >= sectors() || s.r8(o + 5) != outline || !s.has(o + 8, (size_t)edges * 4)) return no(what + ": shape " + num(i) + " is damaged");
                o += 8;
                for (u32 k = 0; k < edges; k++, o += 4)
                    if (s.r8(o) >= verts || s.r8(o + 1) >= verts || s.r8(o + 2) >= outlines[outline] || s.r8(o + 3) >= outlines[outline])
                        return no(what + ": shape " + num(i) + " has an edge on a missing corner");
            }
        }
        return true;
    }

    // the level's size, from the terrain's header: the corners of a row and the rows of them, one more than the tiles
    bool pnd_size(const Span& s) {
        const std::string what = "the terrain (.PND)";
        if (s.n < 12 || memcmp(s.p, "PSM0", 4)) return no(what + ": not a map");
        W = (int)s.r16(8) - 1, H = (int)s.r16(10) - 1;
        if (!grid_side(W) || !grid_side(H))
            return no(what + ": not a map of " + num(GRID_MIN) + " to " + num(GRID_MAX) + " tiles a side in eights (64 x 64 the game's)");
        if (W != H) return no(what + ": not a square map, " + num(W) + " x " + num(H) + " tiles");
        return true;
    }

    bool pnd(const Span& s, const std::vector<std::string>& models, u32 cluts, u32 atlas) {
        const std::string what = "the terrain (.PND)";
        const u32 names = s.r16(4), things = s.r16(6);
        if (names > 256 || things > 2048) return no(what + ": too many objects");
        size_t o = 12;
        for (u32 i = 0; i < names; i++, o += 32) {
            std::string nm;
            if (!name_of(s, o, 32, nm)) return no(what + ": an object has no proper name");
            if (std::find(models.begin(), models.end(), nm) == models.end()) return no(what + ": the model " + nm + " is not in the level");
        }
        for (u32 i = 0; i < things; i++, o += 20)
            if (s.r32(o) >= names || !near_map(s.i16(o + 4), s.i16(o + 8)) || s.r16(o + 10) >= STATICS || s.i16(o + 6) < -511 || s.i16(o + 6) > 511)
                return no(what + ": object " + num(i) + " is off the map or not one of the game's");
        const u32 placed = s.r16(o);
        o += 2;
        if (placed > 64) return no(what + ": too many vehicles and turrets");
        for (u32 i = 0; i < placed; i++, o += 20) {
            const u32 which = s.r16(o + 18);
            if (!near_map(s.i16(o + 4), s.i16(o + 8)) || s.r16(o + 10) >= STATICS || s.r16(o + 16) > (u32)MAX_TEAMS ||
                !(which <= 1 || (which >= 256 && which < 256 + VEHICLES)))
                return no(what + ": vehicle or turret " + num(i) + " is off the map or not one of the game's");
        }
        for (int i = 0; i < (W + 1) * (H + 1); i++, o += 2)   // -64 times it must fit the game's 16 bits
            if (s.i16(o) < -511 || s.i16(o) > 511) return no(what + ": too high or too deep");
        for (int i = 0; i < W * H; i++, o += 28) {
            bool ok = s.r16(o) + 64 <= atlas * 4 + 63 && s.r8(o + 7) < cluts;
            for (int k = 3; k < 7; k++) ok = ok && (s.r8(o + k) == 0 || s.r8(o + k) == 63 || s.r8(o + k) == 193);
            if (!ok) return no(what + ": tile " + num(i) + " has a picture outside the level's");
        }
        o += half_tiles();   // the ground's kind, half-tile by half-tile
        const s32 frames = s.i16(o);
        o += 2;
        if (s.bad || frames < 0 || !s.has(o, (size_t)frames * 12)) return no(what + ": damaged animations");
        o += (size_t)frames * 12;
        const u32 moves = s.r16(o);
        o += 2;
        if (s.bad || moves > 8192 || !s.has(o, (size_t)moves * 16)) return no(what + ": damaged animations");
        for (u32 i = 0; i < moves; i++, o += 16)
            if (s.r16(o) >= (u32)(W * H) || !s.r16(o + 8) || s.r16(o + 12) + s.r16(o + 8) > (u32)frames)
                return no(what + ": animation " + num(i) + " is on a missing tile or picture");
        return s.bad ? no(what + ": damaged") : true;
    }

    // a condition with an operation of the port's own (rule_operations.cpp): it may do without a sensor, but not one that asks
    // for the owner of its zone
    static bool new_operation(s32 operation, s32 sensor_a, s32 value, u32 sensors) {
        const u32 team = (u32)value >> 16;
        const bool no_sensor = sensor_a == -1;
        if ((u32)operation >= NEW_OPERATION + NEW_OPERATIONS) return false;
        if (!no_sensor && (u32)sensor_a >= sensors) return false;
        return team == ZONE_OWNER ? !no_sensor : team < (u32)MAX_TEAMS;
    }

    static constexpr s32 SCRIPT_RECORDS = 2048;   // the most of a script, and the most of its records done at the start
    // a mission script: records of known kinds, one after the other, that name each other by number
    bool script(const Span& s, const std::string& what) {
        const s32 count = s.i16(0x28), starts = s.i16(0x2A);
        if (s.bad || count < 0 || count > SCRIPT_RECORDS || starts < 0 || starts > SCRIPT_RECORDS) return no(what + ": bad counts");
        std::vector<std::pair<u32, Span>> recs;
        u32 of[16] = {}, parts = 0;
        size_t o = 0x38 + (size_t)starts * 4;
        for (s32 i = 0; i < count; i++) {
            const Span r = s.has(o, 0) ? s.sub(o, s.n - o) : Span{};
            const u32 t = r.r32(0);
            u64 n = 0;
            auto list = [&](s64 k, u32 bytes, s64 most) {   // a list of k items: its bytes, or a length no file has
                n += k >= 0 && k <= most ? (u64)k * bytes : (u64)1 << 40;
            };
            switch (t) {
            case 1: case 3: case 5: case 6: case 13: case 14: case 15: {
                const bool any_team = t == 3 ? r.i32(0x14) == -1 : t != 1 && (int8_t)r.r8(5) == -1;
                n = head_size(t);
                for (const ScriptList& l : *lists_of(t)) {
                    const bool teams = t != 1 && &l == &(*lists_of(t))[1];
                    list(teams && any_team ? 0 : list_length(r, l), l.item_bytes, l.most);
                }
                break;
            }
            case 2: case 9: n = 0x10; break;
            case 4: case 11: n = 0x14; break;
            case 7: n = 8; list(r.r32(4), 16, 256); break;
            case 8: n = 0x1C; list(r.r32(4), 4, 8); list(r.r32(8), 4, 8); break;
            case 10: n = 0x24; break;
            case 12: n = 0xC; list(r.i16(6), 8, 64); list(r.i32(8), 4, 64); break;
            default: return no(what + ": a record of an unknown kind (" + num(t) + ")");
            }
            if (r.bad || !r.has(0, n)) return no(what + ": record " + num(i) + " is damaged or has more than the game has room for");
            recs.push_back({t, r.sub(0, (size_t)n)});
            of[t]++;
            parts += parts_needed(recs.back().second);
            o += (size_t)n;
        }
        if (count + parts > (u32)SCRIPT_RECORDS) return no(what + ": more records than the game has room for");
        // the header's counters: the game makes room for that many
        const u32 want[12] = {of[1], of[2], of[3], of[4], of[5] + of[13] + of[14] + of[15], of[6], of[7], of[8], of[9], of[10], of[11], of[12]};
        for (int i = 0; i < 12; i++)
            if (s.r16(0x10 + 2 * i) != want[i]) return no(what + ": its header does not count its records");
        auto index = [](s32 v, u32 n) { return v >= 0 && (u32)v < n; };
        for (s32 i = 0; i < starts; i++)
            if (!index(s.i32(0x38 + 4 * i), of[4])) return no(what + ": a start action that is not there");
        if (s.i16(0x30) != -1 && !index(s.i16(0x30), of[3])) return no(what + ": the sensor on screen is not there");
        // a place of a script: half-tiles x, z, 0 to 127 on a map of 64 x 64 (a zone's size, after its place: to 128)
        auto place = [&](const Span& r, size_t at, int numbers) {
            for (int k = 0; k < numbers; k++) if (!index(r.i32(at + 4 * k), (u32)(k & 1 ? 2 * H : 2 * W) + 1)) return false;
            return true;
        };
        for (size_t i = 0; i < recs.size(); i++) {
            const Span& r = recs[i].second;
            bool ok = true;
            size_t at;
            // a list: each item's numbers looked at by fn(where it is)
            auto each = [&](u32 n, u32 bytes, auto fn) {
                for (u32 k = 0; k < n; k++, at += bytes) ok = ok && fn(at);
            };
            switch (recs[i].first) {
            case 1:
                at = 0x1C;
                each(r.r8(8), 8, [&](size_t p) { return place(r, p, 2); });
                each(r.r8(11), 8, [&](size_t p) { return index(r.i32(p), UNIT_TYPES); });
                each(r.r8(10), 16, [&](size_t p) { return index(r.i32(p), UNIT_TYPES) && place(r, p + 8, 2); });
                each(r.r8(12), 4, [&](size_t p) { return index(r.i32(p), of[4]); });
                each(r.r8(13) + r.r8(14), 8, [&](size_t p) { return place(r, p, 2); });
                each(r.r8(15), 16, [&](size_t p) { return place(r, p, 2) && index(r.i32(p + 12), 10); });
                each(r.r8(16), 4, [&](size_t p) { return index(r.i32(p), of[10]); });
                each(r.r8(17), 4, [&](size_t p) { return index(r.i32(p), of[1]); });
                each(r.r8(18), 8, [&](size_t p) { return index(r.i32(p), of[3]); });
                each(r.r32(0x18), 16, [&](size_t p) { return index(r.i32(p), STATICS) && place(r, p + 8, 2); });
                break;
            case 2: ok = index(r.i32(4), UNIT_TYPES); break;
            case 3:
                at = 0x30;
                ok = index(r.i32(8), 9) && index(r.i32(12), 4) && r.i32(0x28) >= -1 && r.i32(0x28) < 8;
                each(r.r32(0x10), 8, [&](size_t p) { return index(r.i32(p), UNIT_TYPES); });
                each((u32)std::max(r.i32(0x14), 0), 8, [&](size_t p) { return index(r.i32(p), 8) && index(r.i32(p + 4), 2); });
                each(r.r32(0x24), 8, [&](size_t p) { return index(r.i32(p), STATICS); });
                each(r.r32(0x2C), 4, [&](size_t p) { return index(r.i32(p), TOYS); });
                each(r.r32(0x18), 16, [&](size_t p) { return place(r, p, 4); });
                break;
            case 4: {   // sensor A: none for a number or a message (19, 20), and in two of the disc's scripts for 0 and 17
                const s32 op = r.i32(8), a = r.i32(4), b = r.i32(16);
                if (op >= (s32)NEW_OPERATION) {
                    ok = new_operation(op, a, r.i32(12), of[3]) && b == -1;
                    break;
                }
                ok = index(op, 21) && (index(a, of[3]) || (a == -1 && (op == 0 || op == 17 || op >= 19))) &&
                     (index(b, of[3]) || (b == -1 && (op < 7 || op > 12)));
                break;
            }
            case 5: case 6: case 13: case 14: case 15:
                at = 0x10;
                each(r.r8(4), 4, [&](size_t p) { return index(r.i32(p), of[4]); });
                each((u32)std::max((s32)(int8_t)r.r8(5), 0), 4, [&](size_t p) { return index(r.i32(p), 8); });
                each(r.r8(6), 4, [&](size_t p) { return index(r.i32(p), 64); });
                each(r.r32(12), 4, [&](size_t p) { return index(r.i32(p), 46); });
                break;
            case 7:
                at = 8;
                each(r.r32(4), 16, [&](size_t p) { return place(r, p, 2); });
                break;
            case 8:
                at = 0x1C;
                ok = index(r.i32(12), 8);
                each(r.r32(4) + r.r32(8), 4, [&](size_t p) { return index(r.i32(p), 8); });
                break;
            case 9: ok = place(r, 8, 2); break;
            case 10:   // tiles
                ok = place(r, 4, 4) && r.i32(4) + r.i32(12) <= W && r.i32(8) + r.i32(16) <= H;
                break;
            case 11: ok = r.i32(4) >= -1 && r.i32(4) <= 9 && place(r, 12, 2); break;
            }
            if (!ok) return no(what + ": record " + num((s64)i) + " points at something that is not there");
        }
        return s.bad ? no(what + ": damaged") : true;
    }
};

// ---------------------------------------------------------------- split_script

typedef std::vector<u8> Bytes;

void put16(Bytes& to, size_t at, u32 v) {
    to[at] = (u8)v;
    to[at + 1] = (u8)(v >> 8);
}
void put32(Bytes& to, size_t at, u32 v) {
    put16(to, at, v);
    put16(to, at + 2, v >> 16);
}
void add32(Bytes& to, u32 v) {
    to.resize(to.size() + 4);
    put32(to, to.size() - 4, v);
}

const u32 HEADER = 0x38, COUNTERS = 0x10, RECORD_COUNT = 0x28, START_COUNT = 0x2A, PARTS_AT = 0x0C;
const u32 ZONE_JUST_TAKEN = 13;    // the operation of a condition that names the zone whose team a rule's objects are painted for

size_t record_size(const Span& record) {
    const u32 type = record.r32(0);
    switch (type) {
    case 2: case 9: return 0x10;
    case 4: case 11: return 0x14;
    case 7: return 8 + record.r32(4) * 16;
    case 8: return 0x1C + (record.r32(4) + record.r32(8)) * 4;
    case 10: return 0x24;
    case 12: return 0xC + (size_t)record.i16(6) * 8 + (size_t)record.i32(8) * 4;
    }
    size_t size = head_size(type);
    for (const ScriptList& list : *lists_of(type)) size += (size_t)std::max(list_length(record, list), 0) * list.item_bytes;
    return size;
}

// a script that was checked, being given the records its long lists need
struct Splitter {
    std::vector<Span> records;
    std::vector<Span> conditions;

    explicit Splitter(const Bytes& script) {
        const Span all{script.data(), script.size()};
        size_t at = HEADER + (size_t)all.i16(START_COUNT) * 4;
        for (s32 i = 0; i < all.i16(RECORD_COUNT); i++) {
            const size_t size = record_size(all.sub(at, all.n - at));
            records.push_back(all.sub(at, size));
            if (records.back().r32(0) == 4) conditions.push_back(records.back());
            at += size;
        }
    }

    bool names_zone(const u8* item) const { return conditions[Span{item, 4}.r32(0)].r32(8) == ZONE_JUST_TAKEN; }

    // The items of a list. The condition that names a zone comes first, so that the record itself always has it.
    std::vector<const u8*> items(const Span& record, const ScriptList& list, size_t at) const {
        std::vector<const u8*> found;
        for (s32 i = 0; i < list_length(record, list); i++) found.push_back(record.p + at + (size_t)i * list.item_bytes);
        if (&list == &RULE_LISTS[RULE_CONDITIONS])
            std::stable_partition(found.begin(), found.end(), [&](const u8* item) { return names_zone(item); });
        return found;
    }

    // Part 0 is the record itself with what there is room for; the others go on from there. In each, objects come with the
    // condition that names their zone: the game looks for it in the record that has them.
    Bytes part(const Span& record, u32 number) const {
        const u32 type = record.r32(0);
        Bytes made(record.p, record.p + head_size(type));
        size_t at = head_size(type);
        for (const ScriptList& list : *lists_of(type)) {
            const std::vector<const u8*> all = items(record, list, at);
            const u32 room = room_of(record, list);
            const size_t from = std::min(all.size(), (size_t)(number ? room + (number - 1) * list.room_in_part : 0));
            const size_t to = std::min(all.size(), from + (number ? list.room_in_part : room));
            std::vector<const u8*> here(all.begin() + (long)from, all.begin() + (long)to);
            const bool any_team = list_length(record, list) < 0;
            const bool needs_zone = number && &list == &RULE_LISTS[RULE_CONDITIONS] && !all.empty() && names_zone(all[0]);
            if (needs_zone) here.push_back(all[0]);
            const u32 length = any_team && !number ? ~0u : (u32)here.size();
            if (list.count_bytes == 1) made[list.count_at] = (u8)length;
            else put32(made, list.count_at, length);
            for (const u8* item : here) made.insert(made.end(), item, item + list.item_bytes);
            at += all.size() * list.item_bytes;
        }
        if (type == 1 && number) put32(made, RULE_POINTS, 0);     // they are given once
        return made;
    }
};

}  // namespace

void split_script(std::vector<u8>& script) {
    enum { RULES, SENSORS, ENDINGS, KINDS };
    static const u32 COUNTER[KINDS] = {COUNTERS, COUNTERS + 4, COUNTERS + 8};
    const Splitter old(script);
    const Span header{script.data(), script.size()};
    Bytes made(script.begin(), script.begin() + HEADER + header.i16(START_COUNT) * 4);
    Bytes parts, links;
    u32 records = (u32)old.records.size(), number[KINDS] = {}, next[KINDS], link_count = 0;
    for (int kind = 0; kind < KINDS; kind++) next[kind] = header.r16(COUNTER[kind]);
    for (const Span& record : old.records) {
        const u32 type = record.r32(0), needed = parts_needed(record);
        const int kind = type == 1 ? RULES : type == 3 ? SENSORS : ENDINGS;
        const Bytes itself = needed ? old.part(record, 0) : Bytes(record.p, record.p + record.n);
        made.insert(made.end(), itself.begin(), itself.end());
        u32 before = lists_of(type) ? number[kind]++ : 0;
        for (u32 i = 1; i <= needed; i++) {
            Bytes more = old.part(record, i);
            if (kind == SENSORS) put32(more, SENSOR_NUMBER, next[kind]);
            if (kind == ENDINGS) put32(more, 0, 5);               // the one kind that the game counts nowhere else
            parts.insert(parts.end(), more.begin(), more.end());
            for (const u32 word : {(u32)kind, before, next[kind]}) add32(links, word);
            before = next[kind]++;
            link_count++;
            records++;
        }
    }
    put32(made, PARTS_AT, 0);
    if (link_count) {
        made.insert(made.end(), parts.begin(), parts.end());
        put32(made, PARTS_AT, (u32)made.size());
        add32(made, link_count);
        made.insert(made.end(), links.begin(), links.end());
        put16(made, RECORD_COUNT, records);
        for (int kind = 0; kind < KINDS; kind++) put16(made, COUNTER[kind], next[kind]);
        script = made;
    } else {
        put32(script, PARTS_AT, 0);
    }
}

bool check_script(const std::vector<u8>& bytes, const std::string& what, std::string& err, int w, int h) {
    if (!grid_side(w) || !grid_side(h)) { err = what + ": no map of that size"; return false; }
    return Check(err, w, h).script({bytes.data(), bytes.size()}, what);
}

bool check_level(const std::vector<u8>& level, std::string& err, int* map_w, int* map_h) {
    Check c(err);
    std::vector<Named> f, pics, models;
    if (!c.bind({level.data(), level.size()}, "the level", 7, f)) return false;
    static const char* const k_end[7] = {".TIM", "TIM.BND", "MDL.BND", ".PLD", ".PND", ".CL2", ".PTH"};
    if (f.size() != 7) return c.no("the level is not a BIND of 7 files");
    for (int i = 0; i < 7; i++)
        if (!ends(f[i].name, k_end[i])) return c.no("the level's file " + num(i + 1) + " is not its " + k_end[i]);
    u32 cluts = 0, width = 0, n, w;
    if (!c.tim(f[0].data, f[0].name, cluts, width)) return false;
    if (!c.bind(f[1].data, f[1].name, 256, pics) || !c.bind(f[2].data, f[2].name, 256, models)) return false;
    for (const Named& p : pics) if (!c.tim(p.data, p.name, n, w)) return false;
    std::vector<std::string> names;   // the name inside each model: the terrain's objects go by it, not by the file's
    for (const Named& m : models) {
        std::string nm;
        if (!c.lod(m.data, m.name, nm)) return false;
        names.push_back(nm);
    }
    // the terrain's size first: the other files' places are checked against it
    if (!c.pnd_size(f[4].data) || !c.pld(f[3].data) || !c.pnd(f[4].data, names, cluts, width) || !c.cl2(f[5].data)) return false;
    // a cell for each half-tile, then the eight lists of the ways between the teleport zones
    if (f[6].data.n < c.half_tiles() + 32) return c.no("the paths (.PTH) are too short");
    if (map_w) *map_w = c.W;
    if (map_h) *map_h = c.H;
    return true;
}

}  // namespace tbmap
