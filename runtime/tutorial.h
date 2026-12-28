// tutorial.h - shared by the files of the tutorial's family (tutorial_*.cpp): the lesson that is being taught.
//
// How a lesson works. Its script is a text on the disc: commands, one after the other, each with its numbers. In every step of
// the battle the game carries out commands until one has to wait: for the player to do something ("wait" and a condition),
// or for them to have read a text, while the battle stands still. The conditions are in tutorial_asks.cpp, the commands in
// tutorial_commands.cpp.
#pragma once
#include "game_records.h"
#include "psx.h"
#include "region.h"
#include "teams.h"
#include "units.h"
#include <initializer_list>

namespace tutorial {

const u32 LESSON = ra(0x8011E3D0u);                  // the lesson as it goes on (namespace lesson)
const u32 LESSON_NUMBER = ra(0x800BD86Cu);           // which lesson the player chose
const u32 BATTLE_STATE = ra(0x800BDF8Cu);            // RUNS and those after it,
const u32 STEPS_IN_STATE = ra(0x800C04ACu);          // and for how many steps it has been so
enum BattleState : u32 { RUNS = 1, STANDS_STILL = 2, IS_LEFT = 3 };
const u32 UNIT_LIST = ra(0x8010C230u);               // the teams' units, namespace game_list
const u32 FIRST_UNIT_PLACE = ra(0x80110058u);        // where they are, when the battle has no more than the game's own
const u32 SCENERY = ra(0x800BB40Cu);                 // -> the first thing of the scenery,
const u32 SCENERY_COUNT = ra(0x800BE000u);           // and how many there are, s16
const u32 OPEN_LEAST_X = ra(0x800BE008u), OPEN_LEAST_Z = ra(0x800BE010u);   // the part of the map that is in use now: only
const u32 OPEN_MOST_X = ra(0x800BE01Cu), OPEN_MOST_Z = ra(0x800BE024u);     // what is between these can be reached

// The words of the script, as the game keeps them: where each begins
const u32 WORDS = ra(0x8011A7E4u);
constexpr u32 WHOLE = ~0u;                           // of a word: all of it must be the same, not only its beginning

const u32 ROUTINE_NEXT_COMMAND = ra(0x8011AD58u);    // (): reads the script's next command and its numbers
const u32 ROUTINE_SAME_WORD = ra(0x8011AB10u);       // (-> a word, -> another, how many letters count) -> 1: they are, capitals or not
const u32 ROUTINE_SUPPLY = ra(0x8011ABECu);          // (how many red crates, how many blue): so many may fall in the open part
const u32 ROUTINE_CRATES_LEAVE = ra(0x800E490Cu);    // (whether at the next step, whether with explosions): every crate
const u32 ROUTINE_OPEN_PART = ra(0x800AB26Cu);       // (from which square along x and along z, to which): the open part is that
const u32 ROUTINE_TAKE_PAD = ra(0x80078AF8u);        // (a team, a pad's number)
const u32 ROUTINE_FIRST_ANIMAL = ra(0x800E392Cu);    // () -> the first animal of the battle, 0 none
const u32 ROUTINE_ON_SQUARE = ra(0x80075994u);       // (a thing, whether it leaves): which things are on a square of ground
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);   // (-> a place)

constexpr u32 FREE_ITS_PLACE = 3;                    // own_routine::END's argument: end it and free its place

inline u32 word() { return LESSON + lesson::WORD; }
inline s32 number(u32 which) { return lesson::numbers(LESSON, which); }
inline u32 number_count() { return lesson::number_count(LESSON); }
inline u32 lesson_number() { return mem_read32(LESSON_NUMBER); }
inline u32 player_buddy() { return view::unit(view_at(0)); }     // the one player 1 plays now, 0 none
inline u32 pad_of(u32 buddy) { return team::pad(unit::team(buddy)); }

inline void next_command(CPU* c) { call_game(c, ROUTINE_NEXT_COMMAND); }

inline bool same_word(CPU* c, u32 one, u32 other, u32 letters) {
    c->r[6] = letters;
    return call_game(c, ROUTINE_SAME_WORD, one, other) != 0;
}

// Calls a routine of the game's that takes more than two numbers
u32 call_with(CPU* c, u32 routine, std::initializer_list<u32> arguments);   // tutorial_step.cpp

// Does something with each unit of the teams. A unit may leave the battle meanwhile
template <class What> void for_each_unit(What what) {
    const u32 first_place = units_moved() ? units_at() : FIRST_UNIT_PLACE;
    for (u32 place = game_list::first(UNIT_LIST); place != game_list::END; place = game_list::next(UNIT_LIST, place))
        what(first_place + place * unit::SIZE);
}

// The scenery, thing after thing: for (const u32 one : AllScenery())
class AllScenery {
public:
    class Place {
    public:
        explicit Place(u32 address) : address_(address) {}
        u32 operator*() const { return address_; }
        Place& operator++() { address_ += scenery::SIZE; return *this; }
        bool operator!=(const Place& other) const { return address_ != other.address_; }

    private:
        u32 address_;
    };
    Place begin() const { return Place(first_); }
    Place end() const { return Place(first_ + count_ * scenery::SIZE); }

private:
    u32 first_ = mem_read32(SCENERY), count_ = mem_read16(SCENERY_COUNT);
};

inline bool is_open(s32 x, s32 z) {
    return (s16)mem_read16(OPEN_LEAST_X) < x && x < (s16)mem_read16(OPEN_MOST_X) && (s16)mem_read16(OPEN_LEAST_Z) < z && z < (s16)mem_read16(OPEN_MOST_Z);
}
inline bool is_open(u32 a_thing) { return is_open(thing::x(a_thing), thing::z(a_thing)); }

// A place the script gives in shares of the battlefield, of 4096
inline Flat place_on_field(s32 share_x, s32 share_z) {
    const s32 least_x = position::x(MAP_LEAST), least_z = position::z(MAP_LEAST);
    return {least_x + (product(share_x, position::x(MAP_MOST) - least_x) >> 12), least_z + (product(share_z, position::z(MAP_MOST) - least_z) >> 12)};
}

u32 answer(CPU* c, u32 question, u32 buddy);         // tutorial_asks.cpp: (-> a word) -> not 0: yes
bool show_text(CPU* c, bool stands_still);           // tutorial_text.cpp: -> the player has read it, the battle may go on
void draw_ring(CPU* c, u32 buddy);                   // tutorial_ring.cpp

// ---------------------------------------------------------------- carrying out the script (tutorial_commands.cpp)
struct Turn {
    u32 buddy;                                       // the one the player plays
    bool stands_still;                               // from now on the battle does, for the player to read
    bool waits = false;                              // the same command comes again in the next step
};
enum Outcome {
    DONE,
    NOT_THIS,                                        // these numbers do not belong to this command: the word may be another's
    ENOUGH,                                          // carried out, and no other command in this step
    LESSON_OVER
};
Outcome carry_out(CPU* c, Turn& turn);

}  // namespace tutorial
