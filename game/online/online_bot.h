// online_bot.h - test harness: a player that nobody plays, to have someone against you in an online battle.
// It is only in a build made with BOT=1 (build.sh, build_mac.sh), never in what players get: in their game it would be
// a way to cheat. There it plays when TB_BOT is set in the environment (tools/online_bot.py does).
//
// It takes the place of the hands at the pad and of nothing else: it reads the battle in the game's memory and says
// which buttons are held. It must not write there nor call a routine of the game (these leave traces on the stack):
// the other machines of the match do neither, and one byte that differs is a desync.
#pragma once
#include "game/battle/weapons/shots.h"
#include <vector>

namespace bot {

using shots::Vector;     // y is up or down and mostly not looked at here

s32 distance(const Vector& one, const Vector& other);     // over the ground
s32 angle_to(const Vector& from, const Vector& to);       // 0 along z, 1024 along x, 4096 to a circle

// ---------------------------------------------------------------- how to get somewhere (online_bot_way.cpp)
// The map as a net of small cells: where a Buddy can walk, and how high it is there
class Ground {
public:
    void look();                                          // reads it as it is now; the rest goes by that
    bool straight(const Vector& from, const Vector& to) const;   // whether a Buddy can walk there without a turn
    // Where to walk first to come within `near` of a place. When no way leads there, the way to the nearest place to it
    Vector first_step(const Vector& from, const Vector& to, s32 near) const;

private:
    struct Cell { s32 column, row; };
    Cell cell_at(const Vector& place) const;
    s32 number(Cell of) const { return of.row * columns + of.column; }
    Vector middle(s32 cell) const;
    bool climbs(s32 from, s32 to) const;                  // it is not too steep from one cell to the one beside it
    void look_for_slopes();
    void block(const Vector& middle, s32 half_width, s32 half_depth);
    void block_body(u32 thing);

    s32 columns = 0, rows = 0;
    std::vector<u8> blocked, steep;
    std::vector<s16> height;                              // up is negative
};

}
