// messages.h - the lines a battle writes at the foot of the screen (messages.cpp), each known by its number. Their words, in the
// player's language, are what the screen shows of them: game/hud/battle_words.h.
#pragma once
#include "game/recompiled/rec.h"

namespace messages {

// The rules of a level name a message by these numbers, up to LAST_OF_LEVELS. Here have a name those that the battle tells by itself
enum Number : u32 {
    SHEEP_SUCKED = 5, TELEPORT_NODE_DESTROYED = 6, PROTOTYPE_FOUND = 7, GENERATOR_DESTROYED = 10, BADDIES_REFORMING = 12,
    GRAB_THE_SCIENTIST = 18, BASE_OF_FIRST_COLOUR = 21, HOME_BASE_DESTROYED = 30, STACKING_PAD_DEACTIVATED = 31,
    LAST_OF_LEVELS = 57,
    BASE_OF_FIRST_PORT_COLOUR = 58,                  // the colours that the disc does not have (team_colours::is_of_port)
};
constexpr u32 NONE = 0xFFFFFFFF;

void begin();                        // where they are written, and that there is none
void step();                         // one stays for three seconds, then the next one comes or none
void tell(u32 number);               // the next one
void tell_at_once(u32 number);       // in place of the one that is there
u32 shown();                         // its number, or NONE

// "BLUE BASE DESTROYED": the number of the message about a team's colour
u32 base_destroyed(u32 colour);

}  // namespace messages
