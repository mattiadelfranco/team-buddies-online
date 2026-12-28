// hd_left.cpp - test harness: what of the world the HD look still draws with the disc's own pictures or colours.
//
// TB_HD_LEFT=FILE: with the HD look on, everything of a view that comes to the renderer (gpu.cpp) as the disc has it is
// told in that file when the game quits, a line for each thing and not for each packet. A thing is known by the mesh its
// packets were written for or, when they are no model's, by the routine that wrote them and by the picture they show.
// Nothing of it changes the game's memory or what is drawn.
// Not together with TB_WATCH: both listen to what the game writes, and there is room for one.
#include "hd_left.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "game/battle/teams/teams.h"
#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <map>
#include <string>
#include <tuple>
#include <vector>

extern u64 g_dbg_frames;                    // sched.cpp: vblanks

namespace {
const u32 PACKET_BUFFER = ra(0x80042F50u);   // -> the frame buffer's record; its first word: where the next packet goes
constexpr u32 WORD = 4;

const char* report_path() {
    static const char* const path = getenv("TB_HD_LEFT");
    return path;
}

u32 next_packet() { return mem_read32(mem_read32(PACKET_BUFFER)) & RAM_MASK; }

// ---------------------------------------------------------------- what was written where
// Stretches of memory, each with what it is; a new one takes the place of those it was written over
template <class What> class Stretches {
public:
    void add(u32 first, u32 end, const What& what) {
        if (first >= end) return;
        auto next = all_.lower_bound(first);
        if (next != all_.begin() && std::prev(next)->second.end > first) next = std::prev(next);
        while (next != all_.end() && next->first < end) next = all_.erase(next);
        all_[first] = {end, what};
    }
    const What* at(u32 address) const {
        auto next = all_.upper_bound(address);
        if (next == all_.begin()) return nullptr;
        const Stretch& before = std::prev(next)->second;
        return address < before.end ? &before.what : nullptr;
    }
private:
    struct Stretch { u32 end; What what; };
    std::map<u32, Stretch> all_;
};

struct Mesh { u32 hash; std::string whose; };
struct View { int number; };
Stretches<Mesh> s_meshes;
Stretches<View> s_views;
u32 s_view_first;
bool s_in_view;
Mesh s_mesh;                                 // the one being written,
u32 s_mesh_first;                            // from here on; 0: none is
std::vector<u32> s_return_addresses;         // by word of RAM: r31 as it was when a view's drawing wrote the word

// ---------------------------------------------------------------- the pictures
constexpr u32 FNV_START = 2166136261u, FNV_STEP = 16777619u;
u32 hash_with(u32 hash, u32 value) { return (hash ^ value) * FNV_STEP; }

// Of the colours a part of a page shows, not of where the page and its palette lie
u32 hash_of_picture(const GpuDrawState& state, const int (&box)[4]) {
    constexpr u32 VRAM_WIDE = 1024, VRAM_HIGH = 512, PAGE_WIDE = 64, PAGE_HIGH = 256, CLUT_STEP = 16;
    enum { FOUR_BITS, EIGHT_BITS };
    const u16* const vram = gpu_vram();
    const u32 page_x = (state.texpage & 15) * PAGE_WIDE, page_y = (state.texpage >> 4 & 1) * PAGE_HIGH;
    const u32 clut_x = (state.clut & 63) * CLUT_STEP, clut_y = state.clut >> 6 & (VRAM_HIGH - 1);
    const u32 depth = state.texpage >> 7 & 3;
    const u32 bits = depth == FOUR_BITS ? 4 : depth == EIGHT_BITS ? 8 : 16, in_word = 16 / bits;
    u32 hash = FNV_START;
    for (int v = box[1]; v <= box[3]; v++) {
        for (int u = box[0]; u <= box[2]; u++) {
            const u16 word = vram[(page_y + (u32)v) * VRAM_WIDE + ((page_x + (u32)u / in_word) & (VRAM_WIDE - 1))];
            const u32 number = word >> ((u32)u % in_word * bits) & ((1u << bits) - 1);
            hash = hash_with(hash, bits == 16 ? word : vram[clut_y * VRAM_WIDE + ((clut_x + number) & (VRAM_WIDE - 1))]);
        }
    }
    return hash;
}

// ---------------------------------------------------------------- the routines
// The last routine that begins at or before a place in the code that is loaded now
const RecFunc* routine_around(u32 address) {
    static const std::vector<const RecFunc*> sorted = [] {
        std::vector<const RecFunc*> all;
        for (int i = 0; i < g_rec_func_count; i++) all.push_back(&g_rec_funcs[i]);
        std::sort(all.begin(), all.end(), [](const RecFunc* a, const RecFunc* b) { return a->addr < b->addr; });
        return all;
    }();
    auto next = std::upper_bound(sorted.begin(), sorted.end(), address, [](u32 a, const RecFunc* f) { return a < f->addr; });
    while (next != sorted.begin()) {
        const RecFunc* const one = *--next;
        const bool is_loaded = mem_read32(one->addr) == one->sig0 && mem_read32(one->addr + WORD) == one->sig1;
        if (is_loaded && address < g_rec_images[one->img].end) return one;
    }
    return nullptr;
}

// Where the instruction before the one in its shadow goes, if that is a call to a fixed place; 0: it is not
u32 called_before(u32 return_address) {
    constexpr u32 CALL = 3, OPCODE_AT = 26, TARGET_MASK = (1u << OPCODE_AT) - 1, REGION = 0xF0000000u;
    const u32 call = mem_read32(return_address - 2 * WORD);
    return call >> OPCODE_AT == CALL ? (return_address & REGION) | (call & TARGET_MASK) * WORD : 0;
}

// The routine a return address lies in and the one it had called: one that calls no other writes with its caller's
// return address, any other with one of its own, so the writer is the one or the other
std::string writer_name(u32 return_address) {
    const RecFunc* const routine = routine_around(return_address);
    if (!routine) return "routine not known";
    char text[64];
    snprintf(text, sizeof text, "%s %08X > %08X", g_rec_images[routine->img].name, routine->addr, called_before(return_address));
    return text;
}

// ---------------------------------------------------------------- the things
enum Kind { PAD, MODEL_PICTURE, MODEL_COLOUR, MODEL_SEE_THROUGH, MARK, LOOSE };
constexpr const char* KIND_NAMES[] = {"pad", "model, picture", "model, colour", "model, see-through", "mark over a unit", "no model"};
constexpr u32 NO_PICTURE = 0;
constexpr int PARK = -1;                     // in the place of a map: the story map

struct Thing {
    int map;
    u32 mission;
    Kind kind;
    bool in_world;
    std::string what;                        // the mesh with whose it is, or the routine
    u32 picture;                             // the hash of its picture, or NO_PICTURE
    bool operator<(const Thing& other) const {
        return std::tie(map, mission, kind, what, picture, in_world) <
               std::tie(other.map, other.mission, other.kind, other.what, other.picture, other.in_world);
    }
};
struct Told {
    u64 times = 0, first_frame = 0;
    u16 page = 0, clut = 0;
    int box[4] = {};
};
std::map<Thing, Told> s_told;

bool of_model(Kind kind) { return kind == MODEL_PICTURE || kind == MODEL_COLOUR || kind == MODEL_SEE_THROUGH; }

std::string what_it_is(u32 packet, Kind kind) {
    if (const Mesh* const mesh = of_model(kind) ? s_meshes.at(packet) : nullptr) {
        char text[16];
        snprintf(text, sizeof text, "%08X ", mesh->hash);
        return text + mesh->whose;
    }
    const u32 FIRST_COMMAND = packet + WORD;
    return writer_name(s_return_addresses[(FIRST_COMMAND & RAM_MASK) / WORD]);
}

// A model's faces show small parts of a picture: the square of it that they are in stands for them all
void widen_to_square(int (&box)[4]) {
    constexpr int SQUARE = 64;
    for (int side = 0; side < 2; side++) {
        box[side] &= -SQUARE;
        box[side + 2] = box[side + 2] | (SQUARE - 1);
    }
}

void tell(Kind kind, const std::string& what, const HdLeftPacket& packet, const GpuDrawState& state) {
    int box[4];
    std::copy(std::begin(packet.box), std::end(packet.box), box);
    if (of_model(kind)) widen_to_square(box);
    Thing thing;
    thing.map = hd_src_park_now() ? PARK : setup::map(MATCH_SETUP);
    thing.mission = setup::mission(MATCH_SETUP);
    thing.kind = kind;
    thing.in_world = packet.in_world;
    thing.what = what;
    thing.picture = packet.textured ? hash_of_picture(state, box) : NO_PICTURE;
    Told& told = s_told[thing];
    if (told.times++) return;
    told.first_frame = g_dbg_frames;
    told.page = state.texpage;
    told.clut = state.clut;
    std::copy(std::begin(box), std::end(box), told.box);
}

void tell_packet(Kind kind, const HdLeftPacket& packet, const GpuDrawState& state) {
    const u32 address = packet.address & RAM_MASK;
    if (s_views.at(address)) tell(kind, what_it_is(address, kind), packet, state);
}

} // namespace

bool hd_left_on() {
    const char* const path = report_path();
    return path && *path;
}

// ---------------------------------------------------------------- while the game writes
void hd_left_view_begins() {
    if (!hd_left_on()) return;
    s_return_addresses.resize(RAM_BYTES / WORD);
    s_view_first = next_packet();
    s_in_view = true;
    g_watch_lo = 0;
    g_watch_len = RAM_BYTES;
}

void hd_left_view_ends() {
    if (!s_in_view) return;
    s_views.add(s_view_first, next_packet(), {hd_src_views()});
    s_in_view = false;
    g_watch_len = 0;
}

void hd_left_mesh(u32 mesh, u32 object) {
    if (!s_in_view) return;
    s_mesh = {hd_mesh_hash(mesh), object ? hd_src_name(object) : "of no object"};
    s_mesh_first = next_packet();
}

void hd_left_mesh_ends() {
    if (s_mesh_first) s_meshes.add(s_mesh_first, next_packet(), s_mesh);
    s_mesh_first = 0;
}

bool hd_left_wrote(u32 address) {
    if (!s_in_view) return false;
    s_return_addresses[(address & RAM_MASK) / WORD] = g_cpu.r[31];
    return true;
}

// ---------------------------------------------------------------- while it is drawn
void hd_left_polygon(const HdPacket& is, const HdLeftPacket& packet, const GpuDrawState& state, bool anew) {
    if (anew) return;
    const bool is_model = is.obj != 0;
    if (g_hud_mark) tell_packet(MARK, packet, state);
    else if (!is_model) tell_packet(LOOSE, packet, state);
    else if (packet.see_through) tell_packet(MODEL_SEE_THROUGH, packet, state);
    else tell_packet(packet.textured ? MODEL_PICTURE : MODEL_COLOUR, packet, state);
}

void hd_left_square(const HdTexels& texels, const GpuDrawState& state) {
    constexpr u32 NO_PACKET = 0;
    const int (&box)[4] = texels.box;
    GpuDrawState with_picture = state;
    with_picture.texpage = texels.page;
    with_picture.clut = texels.palette;
    tell(PAD, "square of the scene", {NO_PACKET, true, false, true, {box[0], box[1], box[2], box[3]}}, with_picture);
}

void hd_left_other(const HdLeftPacket& packet, const GpuDrawState& state, bool anew) {
    if (!anew) tell_packet(g_hud_mark ? MARK : LOOSE, packet, state);
}

// ---------------------------------------------------------------- the report
void hd_left_report() {
    if (!hd_left_on()) return;
    FILE* const file = fopen(report_path(), "w");
    if (!file) { plog("hd left: can't write %s\n", report_path()); return; }
    fprintf(file, "# map (%d the story map) | mission | kind | mesh and whose, or the routine > the one it called last | picture | page, palette, part | where | times | first frame\n", PARK);
    for (const auto& [thing, told] : s_told) {
        fprintf(file, "%d|%u|%s|%s|", thing.map, thing.mission, KIND_NAMES[thing.kind], thing.what.c_str());
        if (thing.picture == NO_PICTURE) fprintf(file, "colour only||");
        else fprintf(file, "%08X|%03X %04X %d,%d-%d,%d|", thing.picture, told.page, told.clut, told.box[0], told.box[1], told.box[2], told.box[3]);
        fprintf(file, "%s|%llu|%llu\n", thing.in_world ? "world" : "screen", (unsigned long long)told.times, (unsigned long long)told.first_frame);
    }
    fclose(file);
}
