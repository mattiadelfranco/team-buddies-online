// stack_room.h - room on the game's stack for what its routines read or write there: arguments from the fifth on, 16 bytes
// up, vectors, lists.
#pragma once
#include "game/recompiled/rec.h"

// Taken for as long as this lives. It begins all zeros: the game copies whole positions, of which only three of the four
// half-words were ever filled, and what an earlier routine left on the stack must not get into the battle that way. It would
// be something else on a machine that went back and played some steps again (battle_replay.h).
class StackRoom {
public:
    StackRoom(CPU* c, u32 bytes) : cpu_(c), before_(c->r[29]), address_(before_ - bytes) {
        c->r[29] = address_;
        clear_frame(c, bytes);
    }
    ~StackRoom() { cpu_->r[29] = before_; }
    StackRoom(const StackRoom&) = delete;
    StackRoom& operator=(const StackRoom&) = delete;
    u32 address() const { return address_; }
    u32 at(u32 offset) const { return address() + offset; }

private:
    CPU* cpu_;
    u32 before_, address_;
};
