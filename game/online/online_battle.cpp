// online_battle.cpp - an online battle played without waiting for the others' pads, the game's side (online_battle.h).
#include "online_battle.h"
#include "match_pads.h"
#include "game/battle/match/match_turn.h"
#include "snapshot.h"

void OnlineBattle::begin(u32 frame, int players, int own_player) {
    on_ = true;
    first_step_ = turns_played();
    first_frame_ = frame;
    snapshot_save(console_);
    replay_.forget();
    rollback_.start(first_step_, players, own_player);
}

// ---------------------------------------------------------------- the console as it was when the battle began

// Puts it back around the battle, which stays as it is now
void OnlineBattle::put_console_back() {
    std::vector<u8> battle;
    battle_save(battle);
    snapshot_load(console_);
    battle_load(battle);
}

void OnlineBattle::end() {
    put_console_back();
    on_ = false;
}

void OnlineBattle::with_settled_battle(const std::function<void()>& use) {
    std::vector<u8> now;
    snapshot_save(now);
    if (!all_settled()) replay_.put_back(rollback_.settled());
    put_console_back();
    use();
    snapshot_load(now);
}

// ---------------------------------------------------------------- the steps

void OnlineBattle::decided(u32 frame, const StepPads& pads) {
    const bool is_last_of_step = (frame - first_frame_) % FRAMES_A_STEP == FRAMES_A_STEP - 1;
    if (is_last_of_step) rollback_.decided(step_of(frame), pads);
}

void OnlineBattle::settle() {
    went_back_ = false;
    replay_.remember_sounds();
    rollback_.settle(*this);
    if (went_back_) replay_.put_sounds_right(&g_cpu);
}

// The first step waits for its pads, so that the battle begins on every machine at the same time and not on each as soon as
// it has loaded. So do the steps after the battle is decided: it must not be left, nor its music be heard, on a guess.
bool OnlineBattle::must_wait() const {
    const u32 next = rollback_.next();
    const bool may_guess = next != first_step_ && !match_is_decided();
    return rollback_.must_wait() || (!may_guess && !(all_settled() && rollback_.is_decided(next)));
}

void OnlineBattle::play(const RollbackPad& own) { put_match_pads(rollback_.play(*this, own)); }

void OnlineBattle::keep(u32 step) { replay_.keep(step); }

void OnlineBattle::put_back(u32 step) {
    went_back_ = true;
    replay_.put_back(step);
}

void OnlineBattle::play_again(u32, const StepPads& pads) {
    replay_.play_again(&g_cpu, [&pads] { put_match_pads(pads); });
}

u64 OnlineBattle::fingerprint(u32 frame) const { return replay_.fingerprint(step_of(frame)); }
