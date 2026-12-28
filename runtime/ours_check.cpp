// ours_check.cpp - the rewrite's second proof, beside tools/same_run.py: each call of a routine of ours is compared with
// the game's own (test harness; rec.h, ours_run). same_run.py says that a battle came out the same; this says which
// routine did not, and tries the cases a battle seldom reaches.
//
// TB_OURS_CHECK=n: at the first n calls of each routine ours runs, everything is put back, the game's own runs, and what
// the two leave is compared: RAM, the registers a routine must give back as they were, the result. The battle goes on
// from what the game's own left. What differs goes to the log, and how much was checked when the game quits.
//
// TB_OURS_FUZZ="8010A050:4+52-70,4@184+5-24;80109938:5,6": at each of those calls both also run TB_OURS_FUZZ_N times (20)
// from numbers changed at random, and then all is put back. What changes, by the number of a register:
//   5           the register itself
//   4+52-70     bytes 52 to 69 of what the register points at
//   4@184+5-24  bytes 5 to 23 of what the word at the register's address + 184 points at
// "8010A1D4>8010A8CC:..." changes the numbers at the calls of the first routine and runs the second one from them, for a
// routine no battle at hand calls. It must take the same arguments; its result is not compared.
//
// TB_OURS_CLEAN=1, for both sides of same_run.py: after each of these routines, ours or the game's own, the stack it used
// is set to zero. The game copies places and directions as two words with two bytes that mean nothing, and what an
// earlier routine left on the stack ends up in them; ours leave something else there. With the stack clean on both
// sides only what the rules worked out can differ.
#include "psx.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace {

// ---- everything a routine can change, kept and put back
constexpr u32 GAME_BYTES = 0x400000;           // the RAM the game uses in a battle on a map of its own
constexpr u32 PORT_OFFSET = PORT_RAM & RAM_MASK;
constexpr u32 DEAD_STACK = 0x10000;            // so much under the stack pointer is no one's, as in bench.cpp
constexpr u32 ARGUMENT_BYTES = 16;             // above it a routine may keep its arguments
struct Memory {
    std::vector<u8> game, port;
    u8 scratchpad[sizeof g_scratch];
    CPU cpu;
    void take() {
        game.assign(g_ram, g_ram + GAME_BYTES);
        port.assign(g_ram + PORT_OFFSET, g_ram + RAM_BYTES);
        memcpy(scratchpad, g_scratch, sizeof scratchpad);
        cpu = g_cpu;
    }
    void put_back() const {
        memcpy(g_ram, game.data(), game.size());
        memcpy(g_ram + PORT_OFFSET, port.data(), port.size());
        memcpy(g_scratch, scratchpad, sizeof scratchpad);
        g_cpu = cpu;
    }
};

// ---- numbers changed at random
struct Change {
    u32 reg;
    long pointer_at;   // -1: the register itself points at the bytes
    u32 from, to;      // both 0: the register's value changes, not what it points at
};
struct Fuzz {
    u32 routine;       // the one that runs
    std::vector<Change> changes;
};
typedef std::multimap<u32, Fuzz> FuzzList;   // by the routine at whose calls it runs

FuzzList read_fuzz_list(const char* text) {
    FuzzList list;
    while (text && *text) {
        char* end;
        const u32 at_calls_of = (u32)strtoul(text, &end, 16);
        Fuzz fuzz = {at_calls_of, {}};
        if (*end == '>') fuzz.routine = (u32)strtoul(end + 1, &end, 16);
        while (*end == ':' || *end == ',') {
            Change change = {(u32)strtoul(end + 1, &end, 10) & 31, -1, 0, 0};
            if (*end == '@') change.pointer_at = strtol(end + 1, &end, 10);
            if (*end == '+') change.from = (u32)strtoul(end + 1, &end, 10);
            if (*end == '-') change.to = (u32)strtoul(end + 1, &end, 10);
            fuzz.changes.push_back(change);
        }
        list.insert({at_calls_of, fuzz});
        text = *end == ';' ? end + 1 : nullptr;
    }
    return list;
}

u32 random_number() {
    static u32 seed = 12345;
    seed = seed * 1664525 + 1013904223;
    return seed >> 12;
}
// often one of those that code decides by: nothing, next to nothing, a direction's; or left as it was
u16 changed(u16 number) {
    const u32 r = random_number();
    switch (random_number() % 8) {
    case 0: return 0;
    case 1: return (u16)(r % 41 - 20);
    case 2: return (u16)(r % 8193 - 4096);
    case 3: case 4: return (u16)r;
    default: return number;
    }
}
void apply(CPU* c, const Change& change) {
    u32& reg = c->r[change.reg];
    if (change.from == change.to) {
        const u32 low = changed((u16)reg), high = changed((u16)(reg >> 16));
        reg = low | high << 16;
        return;
    }
    const u32 record = change.pointer_at < 0 ? reg : mem_read32(reg + (u32)change.pointer_at);
    for (u32 i = change.from; i < change.to;) {
        const bool one_byte = (i & 1) || i + 1 == change.to;
        if (one_byte) mem_write8(record + i, (u8)changed(mem_read8(record + i)));
        else mem_write16(record + i, changed(mem_read16(record + i)));
        i += one_byte ? 1 : 2;
    }
}

// ---- the comparison
struct Count { u32 calls = 0, changed = 0, different = 0; };
std::map<u32, Count> s_counts;
bool s_checking = false;   // a routine of ours called by one that is being checked just runs

// the first word that differs between memory kept and memory at hand, as text; empty: none
std::string first_difference(const std::vector<u8>& kept, u32 offset, u32 stack) {
    if (memcmp(kept.data(), g_ram + offset, kept.size()) == 0) return "";
    for (u32 i = 0; i < kept.size(); i += 4) {
        const u32 at = offset + i;
        const bool on_dead_stack = at + DEAD_STACK >= stack && at < stack + ARGUMENT_BYTES;
        u32 ours_left, game_left;
        memcpy(&ours_left, &kept[i], 4);
        memcpy(&game_left, g_ram + at, 4);
        if (ours_left == game_left || on_dead_stack) continue;
        char text[80];
        snprintf(text, sizeof text, "at %08X ours %08X, the game's %08X", 0x80000000u + at, ours_left, game_left);
        return text;
    }
    return "";
}
std::string register_difference(const CPU& ours_left, const CPU& game_left) {
    for (u32 r = 16; r < 31; r++) {
        const bool kept_by_routines = r != 24 && r != 25 && r != 26 && r != 27;
        if (kept_by_routines && ours_left.r[r] != game_left.r[r]) return "register " + std::to_string(r);
    }
    return "";
}

u32 s_own_wanted = 0;   // the routine whose hook lets the game's own code run, once
void run_the_games_own(CPU* c, u32 routine) {
    s_own_wanted = routine;
    rt_call(c, routine);
}

// Runs ours and then the game's own from the memory at hand; what the game's own leaves stays.
void compare(CPU* c, u32 routine, const std::function<void()>& run_ours, bool has_result) {
    static Memory start, ours_left;
    start.take();
    run_ours();
    ours_left.take();
    start.put_back();
    const u32 families = g_ours;
    g_ours = 0; // nor any of ours that it calls
    run_the_games_own(c, routine);
    g_ours = families;

    std::string what = first_difference(ours_left.game, 0, start.cpu.r[29] & RAM_MASK);
    if (what.empty()) what = first_difference(ours_left.port, PORT_OFFSET, start.cpu.r[29] & RAM_MASK);
    if (what.empty() && memcmp(ours_left.scratchpad, g_scratch, sizeof g_scratch) != 0) what = "in the scratchpad";
    if (what.empty()) what = register_difference(ours_left.cpu, *c);
    if (what.empty() && has_result && ours_left.cpu.r[2] != c->r[2]) what = "result";
    if (what.empty()) return;
    const u32 told = 5;
    if (s_counts[routine].different++ < told)
        plog("rewrite: %08X differs, %s; arguments %08X %08X %08X %08X, results %08X and %08X\n", routine, what.c_str(),
             start.cpu.r[4], start.cpu.r[5], start.cpu.r[6], start.cpu.r[7], ours_left.cpu.r[2], c->r[2]);
}

void compare_with_changes(CPU* c, const Fuzz& fuzz, const std::function<void()>& run_ours, bool has_result) {
    static const u32 times = getenv("TB_OURS_FUZZ_N") ? (u32)atoi(getenv("TB_OURS_FUZZ_N")) : 20;
    static Memory before;
    before.take();
    for (u32 i = 0; i < times; i++) {
        for (const Change& change : fuzz.changes) apply(c, change);
        compare(c, fuzz.routine, run_ours, has_result);
        before.put_back();
    }
    s_counts[fuzz.routine].changed += times;
}

void check(CPU* c, u32 routine, const std::function<void()>& run_ours, bool has_result) {
    static const FuzzList fuzz_list = read_fuzz_list(getenv("TB_OURS_FUZZ"));
    s_counts[routine].calls++;
    s_checking = true;
    const u64 next_event = g_next_event;
    const u64 cycles = g_cycles;
    g_next_event = ~0ull; // no interrupt comes in between
    const auto mine = fuzz_list.equal_range(routine);
    for (auto it = mine.first; it != mine.second; ++it) {
        const Fuzz& fuzz = it->second;
        if (fuzz.routine == routine) compare_with_changes(c, fuzz, run_ours, has_result);
        else compare_with_changes(c, fuzz, [&] { rt_call(c, fuzz.routine); }, false);
    }
    g_cycles = cycles; // only the last run counts as time that went by
    compare(c, routine, run_ours, has_result);
    g_next_event = next_event;
    s_checking = false;
}

void clean_stack(const CPU* c) {
    const u32 used_at_most = 2048;
    const u32 stack = c->r[29] & RAM_MASK;
    memset(g_ram + stack - used_at_most, 0, used_at_most);
}

const u32 s_calls_checked = getenv("TB_OURS_CHECK") ? (u32)atoi(getenv("TB_OURS_CHECK")) : 0;
const bool s_clean = getenv("TB_OURS_CLEAN") != nullptr;

// false: the game's own code is to run, as if there were no hook
bool run(CPU* c, u32 family, u32 routine, const std::function<void()>& run_ours, bool has_result) {
    if (s_own_wanted == routine) {
        s_own_wanted = 0;
        return false;
    }
    if (!ours(family)) run_the_games_own(c, routine);
    else if (!s_checking && s_counts[routine].calls < s_calls_checked) check(c, routine, run_ours, has_result);
    else run_ours();
    if (s_clean) clean_stack(c);
    return true;
}

}

bool g_ours_tests = s_clean || s_calls_checked > 0;

bool ours_run_or_test(CPU* c, u32 family, u32 routine, u32 (*mine)(CPU*)) {
    if (g_ours_tests) return run(c, family, routine, [&] { c->r[2] = mine(c); }, true);
    c->r[2] = mine(c);
    return true;
}
bool ours_run_or_test(CPU* c, u32 family, u32 routine, void (*mine)(CPU*)) {
    if (g_ours_tests) return run(c, family, routine, [&] { mine(c); }, false);
    mine(c);
    return true;
}

// platform_common.cpp, as the game quits
void ours_report() {
    for (const auto& [routine, count] : s_counts)
        plog("rewrite: %08X checked at %u calls and %u times with changed numbers, %u different\n", routine, count.calls,
             count.changed, count.different);
}
