// online_battle.h - an online battle played without waiting for the others' pads (rollback.h), as the game's side of it.
//
// It begins at the battle's first fixed point (snapshot.h), when every machine still has the same memory, and ends at the
// last one, where every step has been settled. In between each machine has shown another number of corrections, drawn
// other pictures and made other sounds, so nothing of its console but the battle itself is alike any more. For that the
// whole console is kept as the battle begins: it is put back at the end, with the battle's own memory as the last step
// left it. From there on all machines are the same again, to the last byte, and go through the menus in lockstep.
//
// The match server and the players' packets count in frames, two for each step. A step is played with the pads of its
// second frame.
//
// Who hears the server, or the other players, and waits for them is netplay.cpp.
#pragma once
#include "battle_replay.h"
#include "rollback.h"
#include <functional>

class OnlineBattle : private RollbackGame {
public:
    static const u32 FRAMES_A_STEP = 2;

    // All of these at the fixed point.
    void begin(u32 frame, int players, int own_player); // the battle stands before a settled step, whose first frame that is
    bool is_on() const { return on_; }
    void drop() { on_ = false; }                        // the session is over: the battle goes on from where it is
    void end();                                         // the battle is being left, on every machine at this step

    // Gives `use` the battle as it was before the first step that is not settled, the same bytes on every machine but for
    // what each does by itself; then the battle stands again where it stood
    void with_settled_battle(const std::function<void()>& use);

    // The word on a frame's pads: the server's, on everyone's, or that of the players in `who` (bits), each on its own. Those of
    // a step's first frame do not count.
    void decided(u32 frame, const StepPads& pads) { if (is_last_of_step(frame)) rollback_.decided(step_of(frame), pads); }
    void known(u32 frame, u8 who, const StepPads& pads) { if (is_last_of_step(frame)) rollback_.known(step_of(frame), who, pads); }
    void settle();                                      // plays again what went another way than was guessed
    bool must_wait() const;                             // for the others' pads, before the next step can be played
    void play(const RollbackPad& own);                  // the next turn (match_turn.h) is to be played with these

    // Another player's match takes this one's place, and is played on to where this one stood, unseen: around all of it
    void remember_sounds() { replay_.remember_sounds(); }
    void put_sounds_right() { replay_.put_sounds_right(); }
    void play_unseen(const RollbackPad& own);           // the next turn, at once

    u32 next_frame() const { return frame_of(rollback_.next()); }
    u32 settled_frame() const { return frame_of(rollback_.settled()); }
    bool all_settled() const { return rollback_.next() == rollback_.settled(); }
    u64 fingerprint(u32 frame) const;                   // of the battle before that settled step, 0 when it is not kept
    const Rollback::Counts& counts() const { return rollback_.counts(); }

private:
    void keep(u32 step) override;
    void put_back(u32 step) override;
    void play_again(u32 step, const StepPads& pads) override;

    u32 frame_of(u32 step) const { return first_frame_ + (step - first_step_) * FRAMES_A_STEP; }
    u32 step_of(u32 frame) const { return first_step_ + (frame - first_frame_) / FRAMES_A_STEP; }
    bool is_last_of_step(u32 frame) const { return (frame - first_frame_) % FRAMES_A_STEP == FRAMES_A_STEP - 1; }
    void put_console_back();

    bool on_ = false;
    bool went_back_ = false;                            // since settle() began
    u32 first_step_ = 0, first_frame_ = 0;
    Rollback rollback_;
    BattleReplay replay_;
    std::vector<u8> console_;                           // the whole of it, as it was when the battle began
};
