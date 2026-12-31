// rollback.h - playing a battle online without waiting for the others' inputs.
//
// The unit is a step of the battle's rules. Which pads each step is played with is decided elsewhere: by the match server
// for everyone at once, or, without it, by each player for its own pad. A machine does not wait for that: it plays the step
// at once with its own player's pad and a guess of everyone else's (they go on doing what they last did). When the word on a
// pad comes and the guess was right, nothing happens. When it was wrong, the battle is put back as it was before the first
// wrong step, and the steps since are played again with the right pads, unseen, before the next one is shown.
//
//      settled               shown
//   ------|--------------------|---------> steps
//         | played on a guess  | not played yet
//
// This class decides which steps to play again and with which pads. It knows neither the network nor the game: the
// decided pads are given to it, and the game is behind RollbackGame.
#pragma once
#include <cstdint>

const int ROLLBACK_PLAYERS = 6;
// A machine is at most this many steps past the last one whose pads it knows for sure: past that it waits, and the picture
// halts. It is the way to the match server and back, and what comes on top of it (netplay.cpp, STEPS_LEAD), or the way from
// the farthest player: 643 ms.
const uint32_t ROLLBACK_MOST_STEPS = 16;

struct RollbackPad {
    uint16_t buttons = 0;
    uint8_t left_x = 0x80, left_y = 0x80, right_x = 0x80, right_y = 0x80;   // 0x80: the stick is at rest
};

// What a step is played with.
struct StepPads {
    uint8_t gone = 0;                       // bit k: player k is out of the match (its pad is at rest)
    RollbackPad pad[ROLLBACK_PLAYERS];
};
bool operator==(const StepPads& a, const StepPads& b);
inline bool operator!=(const StepPads& a, const StepPads& b) { return !(a == b); }

// The battle, as the rollback needs it. Step numbers only grow; a kept battle is asked for again only while it is one of
// the last ROLLBACK_MOST_STEPS + 1.
struct RollbackGame {
    virtual ~RollbackGame() = default;
    virtual void keep(uint32_t step) = 0;                               // the battle as it is now, before that step
    virtual void put_back(uint32_t step) = 0;                           // the battle as it was kept before that step
    virtual void play_again(uint32_t step, const StepPads& pads) = 0;   // the rules alone: nothing is shown or heard twice
};

class Rollback {
public:
    // A battle begins, or goes on from another player's: `step` is the next one, and all before it are settled.
    void start(uint32_t step, int players, int own_player);

    // The word on a step: of the players in `who` (bits), or of everyone. They can come in any order and more than once.
    void known(uint32_t step, uint8_t who, const StepPads& pads);
    void decided(uint32_t step, const StepPads& pads) { known(step, everyone(), pads); }

    // Puts right what was played on a wrong guess. Call it when the battle stands before step next().
    void settle(RollbackGame& game);

    bool is_decided(uint32_t step) const { return word_on(step).who == everyone(); }

    // Must the machine wait for the others' pads before it plays on?
    bool must_wait() const { return next_ - settled_ >= ROLLBACK_MOST_STEPS && !is_decided(next_); }

    // The pads for step next(), which the game plays (and shows) now. own: what this machine's player does in it.
    StepPads play(RollbackGame& game, const RollbackPad& own);

    uint32_t next() const { return next_; }         // the step to play now
    uint32_t settled() const { return settled_; }   // every step before this one was played with its decided pads

    struct Counts {
        uint32_t steps = 0;         // played
        uint32_t corrections = 0;   // times the battle was put back
        uint32_t replayed = 0;      // steps played again
        uint32_t deepest = 0;       // the most steps played again at once
    };
    const Counts& counts() const { return counts_; }

private:
    // Decided steps can come this far ahead of the shown one (a machine that is behind has many in hand).
    static const uint32_t SLOTS = 128;

    struct Word { uint8_t who = 0; uint32_t step = 0; StepPads pads; };     // who: the players (bits) it is about
    struct Played { RollbackPad own; StepPads pads; };  // pads: what the step was last played with

    uint8_t everyone() const { return (uint8_t)((1 << players_) - 1); }
    Word word_on(uint32_t step) const;
    StepPads pads_for(uint32_t step) const;
    uint32_t first_wrong_step() const;      // next_ when there is none

    Word words_[SLOTS];                     // by step % SLOTS
    Played played_[SLOTS];
    StepPads last_settled_;                 // the decided pads of step settled_ - 1: what the guesses go on from
    uint32_t next_ = 0, settled_ = 0;
    int players_ = 0, own_player_ = 0;
    Counts counts_;
};
