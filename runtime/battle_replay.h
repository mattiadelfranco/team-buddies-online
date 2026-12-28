// battle_replay.h - playing steps of a battle a second time, unseen: what the rollback of an online battle (rollback.h) asks
// of the game.
//
// Before each step the battle is kept: the memory its rules read and write (machine_memory.h), about 5 MB, and not the whole
// console as snapshot.h does. It can then be put back as it was before one of the last steps, and the rules of the steps
// since be played again (match_turn.h), with other pads. No time passes on the console meanwhile.
//
// Not for the tutorial, which is never played online: its picture (ENG 8009725C) takes from the rules' random numbers.
//
// All of it works at the fixed point alone (snapshot.h): the match is about to run a step.
#pragma once
#include "match_turn.h"
#include "rollback.h"
#include "sound_steps.h"
#include <vector>

class BattleReplay {
public:
    void forget();                              // no battle is kept any more: another one begins
    void keep(u32 step);                        // the battle as it is now, before that step
    bool has(u32 step) const;                   // is it still kept?
    void put_back(u32 step);                    // the battle as it was before that step
    void play_again(CPU* c, const GamePads& pads);

    // Around all that: before the battle is put back, and once it stands again where it stood
    void remember_sounds() { heard_ = sounds_heard(); }
    u32 put_sounds_right(CPU* c);               // -> how many had to change

private:
    static const u32 PLACES = ROLLBACK_MOST_STEPS + 1;
    struct Kept { bool used = false; u32 step = 0; std::vector<u8> bytes; };
    Kept kept_[PLACES];                         // by step % PLACES
    HeardSounds heard_ = {};
};

// online_view.cpp, view_match_step, before anything looks at the battle. Test harness: TB_ROLLBACK_TEST=n goes back n steps
// before every step and plays them again with the pads they had. tools/same_run.py --rollback n tells whether the battle is
// still the same as one that never went back.
void battle_replay_test_step();
