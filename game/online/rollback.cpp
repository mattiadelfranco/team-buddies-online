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

// Puts what `from` says of these players in `to`
static void take_over(StepPads& to, const StepPads& from, uint8_t who) {
    to.gone = (uint8_t)((to.gone & ~who) | (from.gone & who));
    for (int p = 0; p < ROLLBACK_PLAYERS; p++)
        if (who >> p & 1) to.pad[p] = from.pad[p];
}

void Rollback::known(uint32_t step, uint8_t who, const StepPads& pads) {
    if (step - settled_ >= SLOTS) return;   // settled already, or too far ahead to hold: it is said again
    Word& word = words_[step % SLOTS];
    if (word.step != step) word = Word();
    word.step = step;
    word.who |= who;
    take_over(word.pads, pads, who);
}

Rollback::Word Rollback::word_on(uint32_t step) const {
    const Word& word = words_[step % SLOTS];
    return word.step == step ? word : Word();
}

// The pads that are known. Else a guess: the own pad is certain unless it reaches the server too late, the others go on as
// each was in the newest step it is known for.
StepPads Rollback::pads_for(uint32_t step) const {
    StepPads pads = last_settled_;
    for (uint32_t s = settled_; s != step; s++) {
        const Word word = word_on(s);
        take_over(pads, word.pads, word.who);
    }
    const bool own_is_out = (pads.gone >> own_player_) & 1;
    if (!own_is_out) pads.pad[own_player_] = played_[step % SLOTS].own;
    const Word word = word_on(step);
    take_over(pads, word.pads, word.who);
    return pads;
}

uint32_t Rollback::first_wrong_step() const {
    for (uint32_t step = settled_; step != next_; step++) {
        const Word word = word_on(step);
        StepPads right = played_[step % SLOTS].pads;
        take_over(right, word.pads, word.who);
        if (right != played_[step % SLOTS].pads) return step;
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
    while (settled_ != next_ && is_decided(settled_)) {
        last_settled_ = word_on(settled_).pads;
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
