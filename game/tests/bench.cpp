// bench.cpp - test harness: what a battle's memory holds at every step of its rules, written to a file that
// tools/same_run.py compares between two builds of the game. A vblank comes at another moment of the game's work as
// soon as a build runs a different number of instructions, so two builds are compared step by step, not vblank by
// vblank. Nothing here runs unless TB_BENCH is set.
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include <string>
#include <vector>

extern u64 g_dbg_frames;
void numbers_test();   // numbers_test.cpp
void thing_pictures_test(u32 step);   // thing_pictures_test.cpp

namespace {
const u32 BLOCK = 0x10000, BLOCKS = RAM_BYTES / BLOCK, DEAD_STACK = 0x10000;
struct Skip { u32 from, to; }; // RAM offsets, to excluded

// TB_BENCH_SKIP="80012000-80038F80,80043D0C-80043D10": RAM left out of the fingerprints (read as zeros), for the few
// places that hold when something happened and not what the rules worked out
std::vector<Skip> skips() {
    std::vector<Skip> v;
    for (const char* p = getenv("TB_BENCH_SKIP"); p && *p;) {
        unsigned a = 0, b = 0;
        if (sscanf(p, "%x-%x", &a, &b) == 2 && (a & RAM_MASK) < (b & RAM_MASK)) v.push_back({a & RAM_MASK, b & RAM_MASK});
        p = strchr(p, ',');
        if (p) p++;
    }
    return v;
}

u64 fingerprint(const u8* p) {
    u64 h = 1469598103934665603ull;
    for (u32 i = 0; i < BLOCK; i += 8) { u64 w; memcpy(&w, p + i, 8); h = (h ^ w) * 1099511628211ull; }
    return h;
}

// The place of an effect is three numbers of 16 bits in two words. What the game copies with the third lay beside it on
// the stack of whoever made the effect: nothing reads it, and a routine of ours leaves 0 there.
const u32 EFFECTS_AT = ra(0x800BFF00u);   // -> the record of the first
const u32 BESIDE_PLACE = seen_effect::z.at(0) + 2;
}

bool bench_is_beside_effect(u32 where) {
    const u32 first = mem_read32(EFFECTS_AT) & RAM_MASK;
    return first && where >= first && where < first + effects_most() * seen_effect::SIZE && (where - first) % seen_effect::SIZE == BESIDE_PLACE;
}

bool bench_leaves_out(u32 where) {
    static const std::vector<Skip> skip = skips();
    for (const Skip& s : skip)
        if (where >= s.from && where < s.to) return true;
    return false;
}

// online_view.cpp, view_match_step: the match is about to run its next step
void bench_step() {
    static const char* const path = getenv("TB_BENCH");
    if (!path || !*path) return;
    static FILE* file = nullptr;
    static u32 step = 0;
    static const std::vector<Skip> skip = skips();
    if (!file) {
        numbers_test();
        file = fopen(path, "wb");
        if (!file) { plog("bench: can't write %s\n", path); return; }
        const u32 head[2] = {BLOCK, BLOCKS};
        fwrite("TBBENCH1", 1, 8, file);
        fwrite(head, 4, 2, file);
        plog("bench: fingerprints of every step to %s, %d ranges left out\n", path, (int)skip.size());
    }
    thing_pictures_test(step);
    // TB_BENCH_DUMP=step: main RAM as that step finds it (step.bin in the shot folder)
    static const long dump_at = getenv("TB_BENCH_DUMP") ? atol(getenv("TB_BENCH_DUMP")) : -1;
    if ((long)step == dump_at) {
        const std::string dir = getenv("TB_SHOT_DIR") ? getenv("TB_SHOT_DIR") : g_base_dir;
        if (FILE* f = fopen((dir + PATH_SEP "step.bin").c_str(), "wb")) { fwrite(g_ram, 1, RAM_BYTES, f); fclose(f); }
    }
    // what lies under the stack pointer is no one's: what calls and interrupts left there, at whatever depth the game
    // was when they came
    const u32 sp = g_cpu.r[29] & RAM_MASK;
    std::vector<Skip> out = skip;
    out.push_back({sp > DEAD_STACK ? sp - DEAD_STACK : 0, sp});
    if (const u32 effects = mem_read32(EFFECTS_AT) & RAM_MASK)
        for (u32 i = 0; i < effects_most(); i++) {
            const u32 beside = effects + i * seen_effect::SIZE + BESIDE_PLACE;
            out.push_back({beside, beside + 2});
        }
    static u8 copy[BLOCK];
    u64 prints[BLOCKS];
    for (u32 b = 0; b < BLOCKS; b++) {
        const u32 at = b * BLOCK;
        const u8* p = g_ram + at;
        for (const Skip& s : out) {
            if (s.to <= at || s.from >= at + BLOCK) continue;
            if (p != copy) { memcpy(copy, p, BLOCK); p = copy; }
            const u32 from = s.from > at ? s.from - at : 0, to = s.to < at + BLOCK ? s.to - at : BLOCK;
            memset(copy + from, 0, to - from);
        }
        prints[b] = fingerprint(p);
    }
    const u32 head[4] = {step++, (u32)g_dbg_frames, g_cpu.r[29], 0};
    fwrite(head, 4, 4, file);
    fwrite(prints, 8, BLOCKS, file);
    fflush(file);
}
