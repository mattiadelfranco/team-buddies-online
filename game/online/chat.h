// chat.h - the conversation of a room and of its battles: who said what, whom this player does not want to hear, and how a line
// gets to everybody (netplay.cpp sends and receives). It is no part of the battle: no rule reads it, and it is not in what the
// machines compare. Any thread.
#pragma once
#include "game/console/psx.h"
#include "shared/chat_text.h"
#include <deque>
#include <string>
#include <vector>

namespace chat {

enum Kind { TYPED, QUICK }; // QUICK: one of the fixed phrases, which each machine shows in its own language

struct Line {
    int player = 0;         // of the room, from 0
    bool mine = false;
    Kind kind = TYPED;
    std::string who, text;  // UTF-8; who: as the others see the name (name_shown), "" for one that chose none
    long long at = 0;       // plat_ticks()
};

inline constexpr int PHRASES = 4;
extern const char* const PHRASE[PHRASES]; // in English, netplay_emote's 1 to 4

void forget();                  // another room: nothing was said, everybody is heard
void hear(Line line);           // somebody said it, this machine's player too
std::vector<Line> said();       // oldest first, the last ones
bool next_for_launcher(std::string& line); // "PLAYER KIND HEX", each line once; false: none new

// By name, because players change place when somebody leaves a room
bool is_muted(const std::string& who);
void mute(const std::string& who, bool is_on);

// So many lines at once, then one every so often
class Pace {
public:
    Pace(int at_once, u32 ms_each) : most(at_once), each(ms_each), left(at_once) {}
    bool allows(u32 now);       // and counts it
private:
    int most;
    u32 each;
    int left;
    u32 since = 0;
};

// A datagram can get lost, so each line goes out more than once, and whoever gets it again knows it by its number
u32 new_number();
class Seen {
public:
    bool is_new(u32 number);    // and remembers it
private:
    std::deque<u32> numbers;
};

} // namespace chat
