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
#include "game/battle/match/battle_routines.h"
#include "game/battle/match/match_turn.h"
#include "rollback.h"
#include "game/audio/battle_voices.h"
#include <functional>
#include <vector>

class BattleReplay {
public:
    void forget();                              // no battle is kept any more: another one begins
    void keep(u32 step);                        // the battle as it is now, before that step
    bool has(u32 step) const;                   // is it still kept?
    void put_back(u32 step);                    // the battle as it was before that step
    void play_again(CPU* c, const std::function<void()>& put_pads);   // put_pads: gives the game the step's pads
    u64 fingerprint(u32 step) const;            // of the battle as it was before that step, 0 when it is not kept

    // Around all that: before the battle is put back, and once it stands again where it stood
    void remember_sounds() { heard_ = sounds_heard(); }
    u32 put_sounds_right() { return sounds_put_right(heard_); }   // -> how many had to change

private:
    static const u32 PLACES = ROLLBACK_MOST_STEPS + 1;
    struct Kept { bool used = false; u32 step = 0; std::vector<u8> bytes, coprocessor; };
    Kept kept_[PLACES];                         // by step % PLACES
    HeardSounds heard_ = {};
};

// The battle as it is now, without the rest of the console, and back. The part of the stack that no routine has is all zeros
// in it, so that the bytes are the same on every machine that has the same battle.
void battle_save(std::vector<u8>& bytes);
void battle_load(std::vector<u8>& bytes);

// online_view.cpp, view_match_step, before anything looks at the battle. Test harness: TB_ROLLBACK_TEST=n goes back n steps
// before every step and plays them again with the pads they had. tools/same_run.py --rollback n tells whether the battle is
// still the same as one that never went back.
void battle_replay_test_step();
