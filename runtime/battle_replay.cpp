// battle_replay.cpp - playing steps of a battle a second time, unseen (battle_replay.h).
#include "battle_replay.h"
#include "machine_memory.h"
#include "psx.h"
#include "snapshot.h"
#include "teams.h"
#include <cstdlib>

namespace {

// the modules whose state the rules read or change
void rules_modules(Snap& snap) {
    mem_snap(snap);
    gte_snap(snap);
    buddy_pick_snap(snap);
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

void BattleReplay::forget() {
    for (Kept& kept : kept_) kept.used = false;
}

void BattleReplay::keep(u32 step) {
    Kept& kept = kept_[step % PLACES];
    kept.used = true;
    kept.step = step;
    kept.bytes.clear();
    Snap snap(kept.bytes, false, SNAP_RULES);
    rules_modules(snap);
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
    Snap snap(kept_[step % PLACES].bytes, true, SNAP_RULES);
    rules_modules(snap);
}

void BattleReplay::play_again(CPU* c, const GamePads& pads) {
    const TimeStandsStill no_time_passes;
    const CPU at_fixed_point = *c;
    match_turn_rules(c, pads);
    *c = at_fixed_point;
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
    const std::vector<MemoryPart> parts = battle_memory();
    const MemoryPart &game = parts[parts.size() - 2], &stack = parts.back();
    const u32 from = game.from + game.bytes, to = stack.from;   // the space for levels
    if (before.empty()) before.assign(g_ram + from, g_ram + to);
    for (u32 page = from; page < to; page += PAGE) {
        u8* const old = &before[page - from];
        if (memcmp(old, g_ram + page, PAGE) == 0) continue;
        memcpy(old, g_ram + page, PAGE);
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
            replay.play_again(&g_cpu, played_with[again % TURNS_KEPT]);
        }
        sounds_changed += replay.put_sounds_right(&g_cpu);
        constexpr u32 BETWEEN_REPORTS = 500;
        if (++corrections % BETWEEN_REPORTS == 0)
            plog("battle replay: went back %u times, %u steps each; %u sounds were not the same\n", corrections, back, sounds_changed);
    }
    replay.keep(turn);
    tell_changes_not_kept();
}
