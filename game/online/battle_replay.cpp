// battle_replay.cpp - playing steps of a battle a second time, unseen (battle_replay.h).
#include "battle_replay.h"
#include "game/battle/memory/machine_memory.h"
#include "game/console/psx.h"
#include "snapshot.h"
#include "game/battle/teams/teams.h"
#include "game/battle/camera/view_frame.h"
#include <algorithm>
#include <cstdlib>

namespace {

// the modules that hold the battle
void battle_modules(Snap& snap) {
    mem_snap(snap);
    buddy_pick_snap(snap);
}

// What routines that are over left behind is no one's: under the stack pointer, and in the scratchpad up to what it holds of
// the last view, which the rules read (physics_sight.cpp, effects_small.cpp). A step that is played again draws nothing and
// leaves something else there
void clear_leftovers() {
    const MemoryPart unused = memory_nobody_took();
    const u32 stack = unused.from + unused.bytes, in_use = g_cpu.r[29] & RAM_MASK;
    memset(g_ram + stack, 0, in_use - stack);
    memset(g_scratch, 0, view_ours::DISTANCE_TO_PICTURE % sizeof g_scratch);
}

// Nothing the console does by itself comes in between while this lives, and its clock does not move
class TimeStandsStill {
public:
    TimeStandsStill() : cycles_(g_cycles), next_event_(g_next_event) { g_next_event = ~0ull; }
    ~TimeStandsStill() {
        g_cycles = cycles_;
        g_next_event = next_event_;
    }
    TimeStandsStill(const TimeStandsStill&) = delete;
    TimeStandsStill& operator=(const TimeStandsStill&) = delete;

private:
    u64 cycles_, next_event_;
};

}  // namespace

void battle_save(std::vector<u8>& bytes) {
    clear_leftovers();
    bytes.clear();
    Snap snap(bytes, false, SNAP_RULES);
    battle_modules(snap);
}

void battle_load(std::vector<u8>& bytes) {
    Snap snap(bytes, true, SNAP_RULES);
    battle_modules(snap);
}

void BattleReplay::forget() {
    for (Kept& kept : kept_) kept.used = false;
}

void BattleReplay::keep(u32 step) {
    Kept& kept = kept_[step % PLACES];
    kept.used = true;
    kept.step = step;
    battle_save(kept.bytes);
    kept.coprocessor.clear();
    Snap snap(kept.coprocessor, false);
    gte_snap(snap);
}

bool BattleReplay::has(u32 step) const {
    const Kept& kept = kept_[step % PLACES];
    return kept.used && kept.step == step;
}

void BattleReplay::put_back(u32 step) {
    if (!has(step)) {
        plog("battle replay: step %u is not kept\n", step);
        return;
    }
    Kept& kept = kept_[step % PLACES];
    battle_load(kept.bytes);
    Snap snap(kept.coprocessor, true);
    gte_snap(snap);
}

void BattleReplay::play_again(CPU* c, const std::function<void()>& put_pads) {
    const TimeStandsStill no_time_passes;
    const CPU at_fixed_point = *c;
    put_pads();
    match_turn_rules(c);
    *c = at_fixed_point;
}

u64 BattleReplay::fingerprint(u32 step) const {
    if (!has(step)) return 0;
    constexpr u64 START = 1469598103934665603ull, FACTOR = 1099511628211ull;
    const std::vector<u8>& bytes = kept_[step % PLACES].bytes;
    u64 print = START;
    for (size_t at = 0; at + sizeof(u64) <= bytes.size(); at += sizeof(u64)) {
        u64 word;
        memcpy(&word, &bytes[at], sizeof word);
        print = (print ^ word) * FACTOR;
    }
    return print;
}

u32 BattleReplay::put_sounds_right(CPU* c) {
    const TimeStandsStill no_time_passes;
    const CPU at_fixed_point = *c;
    const InsideTheStep step(c, INSIDE_THE_TURN);
    const u32 changed = sounds_put_right(c, heard_);
    *c = at_fixed_point;
    return changed;
}

// ---------------------------------------------------------------- the test harness
namespace {

constexpr u32 TURNS_KEPT = ROLLBACK_MOST_STEPS + 1;

u32 steps_to_go_back() {
    static const char* const text = getenv("TB_ROLLBACK_TEST");
    static const u32 steps = text ? (u32)atoi(text) : 0;
    return steps <= ROLLBACK_MOST_STEPS ? steps : 0;
}

// Tells of pages that a step changed and that no kept battle holds: they would not go back
void tell_changes_not_kept() {
    constexpr u32 PAGE = 0x1000, TOLD_MOST = 20;
    static std::vector<u8> before;
    static u32 told = 0;
    const MemoryPart unused = memory_nobody_took();
    const u32 to = unused.from + unused.bytes;
    if (before.size() != unused.bytes) before.assign(g_ram + unused.from, g_ram + to);   // another battle, another size
    for (u32 page = unused.from; page < to; page += PAGE) {
        u8* const old = &before[page - unused.from];
        const u32 bytes = std::min(PAGE, to - page);
        if (memcmp(old, g_ram + page, bytes) == 0) continue;
        memcpy(old, g_ram + page, bytes);
        if (told++ < TOLD_MOST) plog("battle replay: %08X changed and is not kept\n", 0x80000000u + page);
    }
}

}  // namespace

void battle_replay_test_step() {
    const u32 back = steps_to_go_back();
    if (!back) return;
    static BattleReplay replay;
    static GamePads played_with[TURNS_KEPT];                    // by turn, as the kept battles
    static u32 last_turn = 0, corrections = 0, sounds_changed = 0;
    const u32 turn = turns_played();
    if (turn != last_turn + 1 || !match_is_played()) replay.forget();
    played_with[last_turn % TURNS_KEPT] = pads_of_turn();
    last_turn = turn;
    if (!match_is_played()) return;
    if (turn >= back && replay.has(turn - back)) {
        replay.remember_sounds();
        replay.put_back(turn - back);
        for (u32 again = turn - back; again != turn; again++) {
            if (again != turn - back) replay.keep(again);
            replay.play_again(&g_cpu, [&] { put_pads_of_turn(played_with[again % TURNS_KEPT]); });
        }
        sounds_changed += replay.put_sounds_right(&g_cpu);
        constexpr u32 BETWEEN_REPORTS = 500;
        if (++corrections % BETWEEN_REPORTS == 0)
            plog("battle replay: went back %u times, %u steps each; %u sounds were not the same\n", corrections, back, sounds_changed);
    }
    replay.keep(turn);
    tell_changes_not_kept();
}
