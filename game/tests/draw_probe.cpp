// draw_probe.cpp - test harness for the HD look that draws by itself (from the battle's state, without the game's own
// drawing). Before the port may leave out a routine that draws, two things must be known: what else that routine writes,
// and whether the rules of the battle ever read it. On a PC with the original look the routine still runs, and online
// both must hold the same battle. The two routines of a view: "camera" (ENG 800A5898) moves the view's camera and makes
// ready what the scene is measured by; the rules read where the camera is. "scene" (ENG 800A59B8) then draws all that is
// seen, the panels over it too. Nothing here runs unless one of these is set:
//
//   TB_DRAW_WRITES=FILE  which places of RAM each of the two routines changes, and how many bytes of packets it
//                        makes (a table, written anew every 100 steps)
//   TB_DRAW_SKIP=WHAT[,STEP]  leaves a routine out from that step of the rules on: "scene", "scene-bare", "camera",
//                        "both" or "marks". With tools/same_run.py GAME GAME DISC --env-b TB_DRAW_SKIP=scene the rules say
//                        themselves whether they miss it. "scene" still finds the blocks in view, which the rules need
//                        (view_blocks.cpp); "scene-bare" and "both" leave out that too. "marks" leaves out only what the
//                        camera draws, which it does in one of its modes (camera::LOOKS_AT_FACE).
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include "game/battle/camera/view_camera.h"
#include <map>
#include <string>
#include <vector>

namespace {
// The match loop builds a view in two calls (cpu.cpp, rt_call)
constexpr u32 SCENE = ra(0x800A3480u), CAMERA = ra(0x800A3360u);
constexpr u32 PACKET_BUFFER = ra(0x80042F50u);   // -> the frame buffer's record; its first word: where the next packet goes
constexpr u32 PAGE = 0x1000;                     // RAM is compared page by page, then word by word where a page differs
constexpr u32 LARGEST_GAP = 16;                  // changed words this near to each other are told as one place
constexpr u32 STEPS_BETWEEN_REPORTS = 100;
constexpr u32 STACK_BELOW = 0x10000;             // so much under the stack pointer is no one's (bench.cpp)

enum Routine { ROUTINE_SCENE, ROUTINE_CAMERA, ROUTINE_COUNT };
constexpr const char* NAMES[ROUTINE_COUNT] = {"scene", "camera"};

struct Changed { u32 calls = 0, first_step = 0, last_step = 0; };

u32 s_step;                                          // of the rules, the one running now
std::map<u32, Changed> s_changed[ROUTINE_COUNT];     // by the word's place in RAM
std::map<u32, Changed> s_changed_scratch[ROUTINE_COUNT];
u32 s_calls[ROUTINE_COUNT];
u64 s_packet_bytes[ROUTINE_COUNT];

u32 next_packet() { return mem_read32(mem_read32(PACKET_BUFFER)) & RAM_MASK; }

void note(std::map<u32, Changed>& places, u32 at) {
    Changed& place = places[at];
    if (!place.calls) place.first_step = s_step;
    place.calls++;
    place.last_step = s_step;
}

// ---------------------------------------------------------------- what a routine writes
struct Before {
    std::vector<u8> ram, scratch;
    u32 first_packet = 0;
};

void remember(Before& before) {
    before.ram.assign(g_ram, g_ram + RAM_BYTES);
    before.scratch.assign(g_scratch, g_scratch + sizeof g_scratch);
    before.first_packet = next_packet();
}

void note_changes(Routine routine, const Before& before, u32 stack) {
    const u32 end_of_packets = next_packet();
    s_packet_bytes[routine] += end_of_packets - before.first_packet;
    for (u32 page = 0; page < RAM_BYTES; page += PAGE) {
        if (memcmp(&before.ram[page], g_ram + page, PAGE) == 0) continue;
        for (u32 at = page; at < page + PAGE; at += 4) {
            if (memcmp(&before.ram[at], g_ram + at, 4) == 0) continue;
            const bool packet = at >= before.first_packet && at < end_of_packets;
            const bool dead_stack = at < stack && at + STACK_BELOW >= stack;
            if (packet || dead_stack || bench_leaves_out(at)) continue;
            note(s_changed[routine], at);
        }
    }
    for (u32 at = 0; at < sizeof g_scratch; at += 4)
        if (memcmp(&before.scratch[at], g_scratch + at, 4) != 0) note(s_changed_scratch[routine], at);
}

void write_places(FILE* file, Routine routine, const std::map<u32, Changed>& places, u32 base) {
    for (auto place = places.begin(); place != places.end();) {
        const u32 from = place->first;
        u32 to = from, words = 0;
        Changed all;
        all.first_step = place->second.first_step;
        for (; place != places.end() && place->first <= to + LARGEST_GAP; ++place) {
            to = place->first + 4;
            words++;
            all.calls = std::max(all.calls, place->second.calls);
            all.first_step = std::min(all.first_step, place->second.first_step);
            all.last_step = std::max(all.last_step, place->second.last_step);
        }
        fprintf(file, "%-5s  %08X-%08X  %6u  %6u  %6u  %6u\n", NAMES[routine], base + from, base + to, words, all.calls, all.first_step, all.last_step);
    }
}

void write_report(const char* path) {
    FILE* file = fopen(path, "w");
    if (!file) { plog("draw probe: can't write %s\n", path); return; }
    fprintf(file, "# step %u; calls: scene %u, camera %u. The packets themselves and the dead stack are left out.\n", s_step, s_calls[ROUTINE_SCENE], s_calls[ROUTINE_CAMERA]);
    fprintf(file, "# bytes of packets: scene %llu, camera %llu\n", (unsigned long long)s_packet_bytes[ROUTINE_SCENE], (unsigned long long)s_packet_bytes[ROUTINE_CAMERA]);
    fprintf(file, "# routine, place, words changed in it, calls that changed it at most, first and last step\n");
    for (int routine = 0; routine < ROUTINE_COUNT; routine++) {
        write_places(file, (Routine)routine, s_changed[routine], 0x80000000u);
        write_places(file, (Routine)routine, s_changed_scratch[routine], 0x1F800000u);
    }
    fclose(file);
}

// ---------------------------------------------------------------- a routine left out
struct Skip {
    bool left_out[ROUTINE_COUNT] = {};
    bool finds_blocks = false;   // in place of the scene
    bool draws_no_marks = false; // in the camera's
    u32 from_step = 0;
};

Skip read_skip() {
    Skip skip;
    const char* text = getenv("TB_DRAW_SKIP");
    if (!text || !*text) return skip;
    const std::string all = text;
    const size_t comma = all.find(',');
    const std::string what = all.substr(0, comma);
    if (comma != std::string::npos) skip.from_step = (u32)strtoul(all.c_str() + comma + 1, nullptr, 10);
    skip.finds_blocks = what == "scene";
    skip.draws_no_marks = what == "marks";
    skip.left_out[ROUTINE_SCENE] = skip.finds_blocks || what == "scene-bare" || what == "both";
    skip.left_out[ROUTINE_CAMERA] = what == "camera" || what == "both";
    plog("draw probe: scene %s, camera %s from step %u on\n", skip.finds_blocks ? "left out but for the blocks in view" : skip.left_out[ROUTINE_SCENE] ? "left out" : "drawn", skip.left_out[ROUTINE_CAMERA] ? "left out" : skip.draws_no_marks ? "without its marks" : "drawn", skip.from_step);
    return skip;
}

// In place of the camera's routine (a part of the screen, its camera, its view)
void go_on_without_marks(CPU* c) { view_ours::go_on(c, c->r[4], c->r[5], c->r[6], view_ours::NOT_DRAWN); }

const char* writes_path() {
    static const char* const path = getenv("TB_DRAW_WRITES");
    return path && *path ? path : nullptr;
}
}

// online_view.cpp, view_match_step: the match is about to run its next step
void draw_probe_step() {
    s_step++;
    if (writes_path() && s_step % STEPS_BETWEEN_REPORTS == 0) write_report(writes_path());
}

// cpu.cpp, rt_call: runs the routine at `address`, unless it is one that draws and this harness leaves it out
void draw_probe_call(CPU* c, u32 address, void (*routine)(CPU*)) {
    static const Skip skip = read_skip();
    if (address != SCENE && address != CAMERA) { routine(c); return; }
    const Routine which = address == SCENE ? ROUTINE_SCENE : ROUTINE_CAMERA;
    if (skip.left_out[which] && s_step >= skip.from_step) {
        if (which == ROUTINE_SCENE && skip.finds_blocks) view_blocks_only(c);
        return;
    }
    if (which == ROUTINE_CAMERA && skip.draws_no_marks && s_step >= skip.from_step) routine = go_on_without_marks;
    if (!writes_path()) { routine(c); return; }
    static Before before;
    remember(before);
    const u32 stack = c->r[29] & RAM_MASK;
    routine(c);
    s_calls[which]++;
    note_changes(which, before, stack);
}
