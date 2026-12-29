// battle_words.cpp - the words of a battle, in English and by their number; notice_words.inc has them in the other languages.
#include "battle_words.h"
#include "game/battle/match/messages.h"
#include "game/console/psx.h"
#include "game/data/disc_texts.h"
#include "game/platform/platform_common.h"
#include "shared/team_colours.h"
#include <iterator>

namespace {

// By the number that a level's rules give a message (messages.h), and after them the bases of the port's own colours
constexpr const char* MESSAGES[] = {
    "BIKE RELEASED",
    "PIG RESCUED",
    "GENERAL SAVED",
    "CAMEL DESTROYED",
    "POP BUILDING DESTROYED",
    "SHEEP SUCKED",
    "TELEPORT NODE DESTROYED",
    "PROTOTYPE VEHICLE FOUND",
    "HOSTAGE RESCUED",
    "FORCE FIELD DOWN",
    "GENERATOR DESTROYED",
    "ALIEN RESCUED",
    "BADDIES REFORMING",
    "RECHARGE POINT DESTROYED",
    "CAMEL SAVED",
    "SHEEP SAVED",
    "PENGUIN RESCUED",
    "DATA DISC RETRIEVED",
    "GRAB THE SCIENTIST",
    "DROPZONE ACTIVATED",
    "MEGACRATE DROPPED",
    "BLUE BASE DESTROYED",
    "BROWN BASE DESTROYED",
    "GREEN BASE DESTROYED",
    "GREY BASE DESTROYED",
    "ORANGE BASE DESTROYED",
    "PINK BASE DESTROYED",
    "PURPLE BASE DESTROYED",
    "RED BASE DESTROYED",
    "YELLOW BASE DESTROYED",
    "HOME BASE DESTROYED",
    "STACKING PAD DEACTIVATED",
    "YOUR SKILLS ARE PANTS.",
    "EXCELLENT!",
    "OUTSTANDING!",
    "OUT OF TIME BUDDIE!",
    "THE BIKE WAS DESTROYED.",
    "YOUR BASE WAS DESTROYED.",
    "THE TRACTOR WAS DESTROYED.",
    "THE FARMER BOUGHT THE FARM.",
    "A GENERAL HAS BEEN KILLED.",
    "THE BUS GOT BUSTED.",
    "ONLY THE HIGHEST SCORE WILL WIN.",
    "A HUMP IS MISSING.",
    "YOU LOST THE POP FACTORIES.",
    "LITTLE RED WAS MASHED UP.",
    "MADASALORRIE HAS BEEN TWATTED.",
    "A POOR PENGUIN GOT BUGGERED.",
    "THE SPECIAL VEHICLE WAS DESTROYED.",
    "YOU LOST A HOSTAGE.",
    "AN ALIEN GOT TOASTED.",
    "PORK CHOPPED",
    "ALL BUDDIES BUSTED!",
    "TELEPORT ACTIVE",
    "TELEPORT DEACTIVATED",
    "EXEMPLARY PERFORMANCE!",
    "ALL OBJECTIVES MET!",
    nullptr,   // of the disc: words_of_message()
    "TURQUOISE BASE DESTROYED",
    "MAGENTA BASE DESTROYED",
    "BURGUNDY BASE DESTROYED",
    "DARK GREEN BASE DESTROYED",
};
static_assert(std::size(MESSAGES) == messages::BASE_OF_FIRST_PORT_COLOUR + team_colours::COLOURS - team_colours::FIRST_OF_PORT);

// By the number of an award in a team's count of what it did (team_count::awards)
constexpr const char* AWARDS[] = {
    "FRIENDLY FIRE!",
    "SELF PRESERVATION!",
    "UBER NINJA!",
    "CRATE HOG!",
    "KAMIKAZE!",
    "SAFARI!",
    "CHICKEN!",
    "WHO DARES WINS!",
    "DEMOLITION EXPERT!",
    "PANZER GENERAL!",
    "BIGGLES!",
};

// The one message that is a whole sentence of the story's. A lesson says it, and the rules of a player's own level can: it is
// read from the player's disc, which has it in English only
const std::string& message_of_disc() {
    constexpr size_t ITS_LINE = 280;
    static const std::vector<std::string> lines = disc_texts::lines();
    static const std::string message = ITS_LINE < lines.size() ? lines[ITS_LINE] : "";
    return message;
}

}  // namespace

std::string words_of_message(u32 number) {
    if (number == messages::LAST_OF_LEVELS) return message_of_disc();
    return number < std::size(MESSAGES) ? in_players_language(MESSAGES[number]) : "";
}

std::string words_of_award(u32 number) { return number < std::size(AWARDS) ? in_players_language(AWARDS[number]) : ""; }
