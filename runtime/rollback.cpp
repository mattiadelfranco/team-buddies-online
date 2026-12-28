// rollback.cpp - which steps of a battle to play again, and with which pads (rollback.h).
#include "rollback.h"
#include <algorithm>

static bool same_pad(const RollbackPad& a, const RollbackPad& b) {
    return a.buttons == b.buttons && a.left_x == b.left_x && a.left_y == b.left_y && a.right_x == b.right_x &&
           a.right_y == b.right_y;
}

bool operator==(const StepPads& a, const StepPads& b) {
    return a.gone == b.gone && std::equal(a.pad, a.pad + ROLLBACK_PLAYERS, b.pad, same_pad);
}

void Rollback::start(uint32_t step, int players, int own_player) {
    *this = Rollback();
    next_ = settled_ = step;
    players_ = players;
    own_player_ = own_player;
}

void Rollback::decided(uint32_t step, const StepPads& pads) {
    if (step - settled_ >= SLOTS) return;   // settled already, or too far ahead to hold: the server sends it again
    Decided& slot = decided_[step % SLOTS];
    slot.known = true;
    slot.step = step;
    slot.pads = pads;
}

Rollback::Decided Rollback::decided_slot(uint32_t step) const {
    const Decided& slot = decided_[step % SLOTS];
    return slot.known && slot.step == step ? slot : Decided();
}

// The decided pads where they are known. Else a guess: the own pad is certain unless it reaches the server too late, the
// others go on as they were in the newest step that is known.
StepPads Rollback::pads_for(uint32_t step) const {
    const Decided word = decided_slot(step);
    if (word.known) return word.pads;
    StepPads guess = last_settled_;
    for (uint32_t s = settled_; s != step; s++) {
        const Decided newer = decided_slot(s);
        if (newer.known) guess = newer.pads;
    }
    const bool own_is_out = (guess.gone >> own_player_) & 1;
    if (!own_is_out) guess.pad[own_player_] = played_[step % SLOTS].own;
    return guess;
}

uint32_t Rollback::first_wrong_step() const {
    for (uint32_t step = settled_; step != next_; step++) {
        const Decided word = decided_slot(step);
        if (word.known && word.pads != played_[step % SLOTS].pads) return step;
    }
    return next_;
}

void Rollback::settle(RollbackGame& game) {
    const uint32_t wrong = first_wrong_step();
    if (wrong != next_) {
        game.put_back(wrong);
        for (uint32_t step = wrong; step != next_; step++) {
            if (step != wrong) game.keep(step);     // the one kept before the first wrong step is right
            const StepPads pads = pads_for(step);
            played_[step % SLOTS].pads = pads;
            game.play_again(step, pads);
        }
        const uint32_t again = next_ - wrong;
        counts_.corrections++;
        counts_.replayed += again;
        counts_.deepest = std::max(counts_.deepest, again);
    }
    while (settled_ != next_) {
        const Decided word = decided_slot(settled_);
        if (!word.known) break;
        last_settled_ = word.pads;
        settled_++;
    }
}

StepPads Rollback::play(RollbackGame& game, const RollbackPad& own) {
    game.keep(next_);
    Played& now = played_[next_ % SLOTS];
    now.own = own;
    now.pads = pads_for(next_);
    next_++;
    counts_.steps++;
    return now.pads;
}
