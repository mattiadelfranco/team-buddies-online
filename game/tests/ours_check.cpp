// ours_check.cpp - test harness of the rewrite, for the families whose hook is ours_run (rec.h): the calls a battle
// makes, one by one. tools/same_run.py says that a battle came out the same; this says which routine did not.
// tools/same_routines.py tries the cases that no battle at hand reaches.
//
// TB_OURS_CHECK=n: at the first n calls of each routine ours runs, everything is put back, the game's own runs, and what
// the two leave is compared: RAM, the registers a routine must give back as they were, the result. The battle goes on
// from what the game's own left. What differs goes to the log, and how much was checked when the game quits.
// What ours calls while it is compared is not compared by itself. TB_OURS_CHECK_ONLY=800F8190,800F8C48 leaves out all but
// those routines, so that one that others of ours call can be looked at alone.
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace {

// ---- everything a routine can change, kept and put back
constexpr u32 GAME_BYTES = 0x400000;           // the RAM the game uses in a battle on a map of its own
constexpr u32 STACK_BYTES = 0x10000;           // the stack ends where the port's RAM begins: a caller may wait for an answer there
constexpr u32 PORT_OFFSET = (PORT_RAM & RAM_MASK) - STACK_BYTES;
constexpr u32 DEAD_STACK = 0x10000;            // so much under the stack pointer is no one's, as in bench.cpp
constexpr u32 ARGUMENT_BYTES = 16;             // above it a routine may keep its arguments
// Some of the game's routines move their stack to the scratchpad, which is faster, and note here where it was
const u32 STACK_KEPT_AT = ra(0x80043D04u);
struct Memory {
    std::vector<u8> game, port;               // `port`: with the stack before it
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

// ---- the comparison
struct Count { u32 calls = 0, different = 0; };
std::map<u32, Count> s_counts;
bool s_checking = false;   // a routine of ours called by one that is being checked just runs

// Whether an address is under the stack pointer, where what a routine that is over kept is no one's
bool on_dead_stack(u32 address, u32 stack, u32 above = 0) {
    const u32 at = address & RAM_MASK;
    return at + DEAD_STACK >= stack && at < stack + above;
}

// the first word that differs between memory kept and memory at hand, as text; empty: none
std::string first_difference(const std::vector<u8>& kept, u32 offset, u32 stack) {
    if (memcmp(kept.data(), g_ram + offset, kept.size()) == 0) return "";
    for (u32 i = 0; i < kept.size(); i += 4) {
        const u32 at = offset + i;
        u32 ours_left, game_left;
        memcpy(&ours_left, &kept[i], 4);
        memcpy(&game_left, g_ram + at, 4);
        if (ours_left == game_left || on_dead_stack(at, stack, ARGUMENT_BYTES)) continue;
        if (at == (STACK_KEPT_AT & RAM_MASK)) continue;
        // the libraries keep where numbers were that their caller had on the stack: gone, wherever that was
        if (on_dead_stack(ours_left, stack) && on_dead_stack(game_left, stack)) continue;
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

// How much of the scratchpad is a stack no one uses any more: what is under the stack pointer when the stack is there; all of
// it when the routine moved it there and back.
bool in_scratchpad(u32 address) { return address >= 0x1F800000 && address < 0x1F800000 + sizeof g_scratch; }
u32 dead_scratchpad(u32 stack, bool stack_moved) {
    if (in_scratchpad(stack)) return std::min<u32>((stack & (sizeof g_scratch - 1)) + ARGUMENT_BYTES, sizeof g_scratch);
    return stack_moved ? sizeof g_scratch : 0;
}

// Runs ours and then the game's own from the memory at hand; what the game's own leaves stays.
void compare(CPU* c, u32 family, u32 routine, const std::function<void()>& run_ours, bool has_result) {
    static Memory start, ours_left;
    start.take();
    run_ours();
    ours_left.take();
    start.put_back();
    const u32 stack_kept = mem_read32(STACK_KEPT_AT);
    const u32 NOT_MOVED = 0;
    mem_write32(STACK_KEPT_AT, NOT_MOVED);
    const u32 families = g_ours;
    g_ours &= ~family; // the game's own, and none of its family in what it calls
    rt_call(c, routine);
    g_ours = families;
    const bool stack_moved = mem_read32(STACK_KEPT_AT) != NOT_MOVED;
    if (!stack_moved) mem_write32(STACK_KEPT_AT, stack_kept);
    const u32 dead = dead_scratchpad(start.cpu.r[29], stack_moved);

    std::string what = first_difference(ours_left.game, 0, start.cpu.r[29] & RAM_MASK);
    if (what.empty()) what = first_difference(ours_left.port, PORT_OFFSET, start.cpu.r[29] & RAM_MASK);
    if (what.empty() && memcmp(ours_left.scratchpad + dead, g_scratch + dead, sizeof g_scratch - dead) != 0) what = "in the scratchpad";
    if (what.empty()) what = register_difference(ours_left.cpu, *c);
    if (what.empty() && has_result && ours_left.cpu.r[2] != c->r[2]) what = "result";
    if (what.empty()) return;
    const u32 told = 5;
    if (s_counts[routine].different++ < told)
        plog("rewrite: %08X differs, %s; arguments %08X %08X %08X %08X, results %08X and %08X\n", routine, what.c_str(),
             start.cpu.r[4], start.cpu.r[5], start.cpu.r[6], start.cpu.r[7], ours_left.cpu.r[2], c->r[2]);
}

void check(CPU* c, u32 family, u32 routine, const std::function<void()>& run_ours, bool has_result) {
    s_counts[routine].calls++;
    s_checking = true;
    const u64 next_event = g_next_event;
    const u64 cycles = g_cycles;
    g_next_event = ~0ull; // no interrupt comes in between
    const auto ours_takes_no_time = [&] {
        run_ours();
        g_cycles = cycles;
    };
    compare(c, family, routine, ours_takes_no_time, has_result);
    g_next_event = next_event;
    s_checking = false;
}

const u32 s_calls_checked = getenv("TB_OURS_CHECK") ? (u32)atoi(getenv("TB_OURS_CHECK")) : 0;

// The routines TB_OURS_CHECK_ONLY names; with none named, all
bool is_to_be_checked(u32 routine) {
    static const std::string only = getenv("TB_OURS_CHECK_ONLY") ? getenv("TB_OURS_CHECK_ONLY") : "";
    char address[16];
    snprintf(address, sizeof address, "%08X", routine);
    return only.empty() || only.find(address) != std::string::npos;
}

void run(CPU* c, u32 family, u32 routine, const std::function<void()>& run_ours, bool has_result) {
    if (!s_checking && is_to_be_checked(routine) && s_counts[routine].calls < s_calls_checked) check(c, family, routine, run_ours, has_result);
    else run_ours();
}

}

void ours_run_checked(CPU* c, u32 family, u32 routine, u32 (*mine)(CPU*)) {
    if (s_calls_checked) run(c, family, routine, [&] { c->r[2] = mine(c); }, true);
    else c->r[2] = mine(c);
}
void ours_run_checked(CPU* c, u32 family, u32 routine, void (*mine)(CPU*)) {
    if (s_calls_checked) run(c, family, routine, [&] { mine(c); }, false);
    else mine(c);
}

// platform_common.cpp, as the game quits
void ours_report() {
    for (const auto& [routine, count] : s_counts)
        plog("rewrite: %08X checked at %u calls, %u different\n", routine, count.calls, count.different);
}
