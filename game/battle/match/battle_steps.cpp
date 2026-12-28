// battle_steps.cpp - the rewrite's battle family: how all that a battle holds is made ready, and the round of all of it
// once for every step of the rules; and with them two things that belong to no one else, what the units say by
// themselves and the meeting that ends a mission.
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "game/battle/buddies/units.h"
#include <utility>

namespace {

const u32 ROUTINE_RANDOM = ra(0x800209DCu);
const u32 ROUTINE_LEVEL_PART = ra(0x800ABD04u);      // (part) -> what the level says there

// ---------------------------------------------------------------- what is made ready for a battle
const u32 MAKE_EFFECTS_READY = ra(0x80084214u);
const u32 MAKE_UNIT_COLOURS = ra(0x800E3458u);
const u32 MAKE_SKY_READY = ra(0x800E44C4u);          // what falls from it: crates
const u32 MAKE_WEAPONS_READY = ra(0x80102FFCu);
const u32 MAKE_SHOTS_READY = ra(0x80106DACu);
const u32 MAKE_PADS_READY = ra(0x800E53F0u);
const u32 MAKE_VEHICLES_READY = ra(0x800F2324u);
const u32 MAKE_GOALS_READY = ra(0x800CECBCu);        // of the computer's Buddies
const u32 READ_AREAS = ra(0x80082AB4u);              // of the ground that the level names
const u32 BELLS_HIDDEN = ra(0x800BE818u);            // how many bells the map hides (toy::BELL)
const u32 EMPTY_PICTURE_TABLES = ra(0x800960ECu);    // two, of 250 and of 45 places
constexpr u32 TEAMS_WITH_CHOSEN_COLOUR = 4;          // six.cpp gives the others theirs

// ---------------------------------------------------------------- the round of a step
const u32 BATTLE_WAITS = ra(0x800C0460u);            // not 0: while its only player looks about
const u32 BATTLE_CLOCK = ra(0x800C048Cu);            // in steps
const u32 MILLISECONDS = ra(0x800C0490u);            // how long the battle has lasted
constexpr u32 MILLISECONDS_A_STEP = 40, STEPS_A_SECOND = 25;
const u32 STEP_ENDINGS = ra(0x800F0038u);            // has someone won or lost?
const u32 STEP_RULES = ra(0x800ED5D8u);
const u32 STEP_SENSORS = ra(0x800EBEB0u);
const u32 STEP_UNITS = ra(0x800E399Cu);
const u32 STEP_CRATES = ra(0x800E47D8u);
const u32 STEP_ITEMS = ra(0x80072AC4u);              // what lies on the ground
const u32 STEP_WEAPONS = ra(0x801030CCu);
const u32 STEP_SHOTS = ra(0x80106F58u);
const u32 STEP_VEHICLES = ra(0x800F25ECu);
const u32 STEP_EFFECTS = ra(0x800844B8u);
const u32 STEP_SCENERY = ra(0x80091B0Cu);            // what of it falls or is falling to pieces
const u32 STEP_SOURCES = ra(0x80083C40u);            // the level's places that make an effect every so often

// Where a team may be left without units it gets one again, looked for once a second. Only the teams that play
void fill_empty_teams(CPU* c) {
    for (u32 i = 0; i < mem_read32(PLAYING_TEAMS); i++) {
        const u32 a_team = team_at(i);
        fill_team(c, a_team, 1, i < setup::players(MATCH_SETUP), team::steered(a_team) == 0);
    }
}

// ---------------------------------------------------------------- what the units say by themselves
const u32 RULES_ARE_DONE = ra(0x801197F8u);          // not 0: the battle is decided
const u32 BATTLE_SECONDS = ra(0x8004A65Cu);          // u16
const u32 SPOKEN_AT = ra(0x8004A668u);               // u16: the second in which a unit last said something
const u32 SILENCE = ra(0x8004788Cu);                 // u16: for so many seconds after that none does
const u32 LAST_SPEAKER = ra(0x8004A63Cu);            // u16: the type of the unit that spoke last
const u32 PHRASES = ra(0x800478ECu);                 // u16 each: the sounds
const u32 PHRASE_ORDER = ra(0x800489B4u);            // u8 each: the order in which they are said, drawn anew after the last
const u32 PHRASE_PLACE = ra(0x8004A660u);            // s16: where in that order they have come to
constexpr u32 PHRASE_COUNT = 7;

// The numbers below `count` in an order drawn at random, one byte each; the first is not the one that was last before
void shuffle(CPU* c, u32 row, u32 count) {
    constexpr u32 MOST = 24;                         // the game's own room for them
    const u8 last_before = mem_read8(row + count - 1);
    u8 left[MOST];
    for (u32 i = 0; i < count; i++) left[i] = (u8)i;
    for (u32 i = 0; i < count; i++) {
        const u32 still = count - i, drawn = (call_game(c, ROUTINE_RANDOM) & 0xFF) * still >> 8;
        mem_write8(row + i, left[drawn]);
        for (u32 k = drawn; k + 1 < still; k++) left[k] = left[k + 1];
    }
    if (mem_read8(row) != last_before) return;
    mem_write8(row, mem_read8(row + count - 1));
    mem_write8(row + count - 1, last_before);
}

u16 type_number_of(u32 one) { return (u16)unit_type::number(unit::type(one)); }

// The first of a team that is not of the type that spoke last; when all are, simply the first. 0: no one
u32 who_speaks(u32 a_team) {
    const u32 last = mem_read16(LAST_SPEAKER);
    const u32 place = place_where(a_team, MEMBERS, [last](u32 one) { return one && type_number_of(one) != last; });
    if (place != game_list::END) return MEMBERS.row(a_team, place);
    const u32 first = game_list::first(a_team + MEMBERS.places_in_use);
    return first == game_list::END ? 0 : MEMBERS.row(a_team, first);
}

u32 next_phrase(CPU* c) {
    u32 place = mem_read16(PHRASE_PLACE) + 1u;
    if ((s16)place >= (s16)PHRASE_COUNT) {
        place = 0;
        shuffle(c, PHRASE_ORDER, PHRASE_COUNT);
    }
    mem_write16(PHRASE_PLACE, (u16)place);
    return mem_read16(PHRASES + 2 * mem_read8(PHRASE_ORDER + (s16)place));
}

// ---------------------------------------------------------------- the meeting that ends a mission
constexpr u32 LEVEL_PLACES = 4;                      // a part of the level
const u32 MEETING_PLACE = ra(0x800B5804u);           // s16: where among the words of that part
const u32 APART = ra(0x80053470u);                   // a position: how far each of the two stands from there
constexpr s16 NEARER = 1280;                         // and both so much towards the lower edge of the map
constexpr s16 FACES_LEFT = 3072, FACES_RIGHT = 1024;
constexpr u32 EVERY_PLAYER = ~0u;
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);   // (-> a place)
const u32 ROUTINE_SET_CAMERA_MODE = ra(0x800A1F9Cu); // (a camera, camera::mode)
const u32 ROUTINE_CAMERA_OPTION = ra(0x80043A94u);   // (camera::mode, a player or -1 for all): as if chosen in the options

void stand_beside(CPU* c, u32 one, u32 middle, s32 side) {
    const u32 place = one + thing::POSITION;
    position::x.set(place, (s16)(position::x(middle) + side * position::x(APART)));
    position::z.set(place, (s16)(position::z(middle) + side * position::z(APART) - NEARER));
    position::y.set(place, (s16)call_game(c, ROUTINE_GROUND_HEIGHT, place));
}

void look_at_place(CPU* c, u32 a_camera, u32 place) {
    call_game(c, ROUTINE_SET_CAMERA_MODE, a_camera, camera::LOOKS_AT_PLACE);
    for (u32 i = 0; i < camera::angles_by_words.count; i++) camera::angles_by_words.set(a_camera, i, 0);
    camera::turn.set(a_camera, 0);
    camera::turn_wanted.set(a_camera, 0);
    call_game(c, ROUTINE_CAMERA_OPTION, camera::LOOKS_AT_PLACE, EVERY_PLAYER);
    camera::place.set(a_camera, place);
}

}  // namespace

// ---------------------------------------------------------------- the text in the middle of the screen
const u32 MESSAGE_SHOWN = ra(0x800C0498u), NEXT_MESSAGE = ra(0x800C049Cu);   // -> the texts, 0 none
const u32 MESSAGE_SINCE = ra(0x800C045Cu);           // the battle's clock when the first was put there
const u32 MESSAGE_BOX = ra(0x800C0454u), SCREEN = ra(0x8004905Cu);           // screen_box: where it is, and the whole screen

// ENG 800A71DC (): where it is on the screen, and that there is none
void message_begin(CPU*) {
    constexpr s32 FROM_SIDE = 48, FROM_TOP = 192, NARROWER = 112, HIGH = 32;
    mem_write32(MESSAGE_SHOWN, 0);
    mem_write32(NEXT_MESSAGE, 0);
    screen_box::left.set(MESSAGE_BOX, (s16)(screen_box::left(SCREEN) + FROM_SIDE));
    screen_box::top.set(MESSAGE_BOX, (s16)(screen_box::top(SCREEN) + FROM_TOP));
    screen_box::wide.set(MESSAGE_BOX, (s16)(screen_box::wide(SCREEN) - NARROWER));
    screen_box::high.set(MESSAGE_BOX, HIGH);
}

// ENG 800B0E0C (): one stays for three seconds, then the next one comes or none
void message_step(CPU*) {
    constexpr u32 STAYS = 3 * STEPS_A_SECOND;
    const u32 clock = mem_read32(BATTLE_CLOCK), next = mem_read32(NEXT_MESSAGE);
    const bool changes = mem_read32(MESSAGE_SHOWN) ? clock - mem_read32(MESSAGE_SINCE) > STAYS : next != 0;
    if (!changes) return;
    mem_write32(MESSAGE_SHOWN, next);
    mem_write32(NEXT_MESSAGE, 0);
    mem_write32(MESSAGE_SINCE, clock);
}

// ENG 800A69D0 (): the teams take the colours chosen in the menus, and all that a battle holds is made ready for it
bool battle_make_ready(CPU* c) {
    for (u32 i = 0; i < TEAMS_WITH_CHOSEN_COLOUR; i++) team::colour.set(team_at(i), setup::colours(MATCH_SETUP, i));
    for (const u32 routine : {MAKE_EFFECTS_READY, MAKE_UNIT_COLOURS, MAKE_SKY_READY, MAKE_WEAPONS_READY, MAKE_SHOTS_READY,
                              MAKE_PADS_READY, MAKE_VEHICLES_READY, MAKE_GOALS_READY, READ_AREAS})
        call_game(c, routine);
    mem_write32(BELLS_HIDDEN, 0);                    // ENG 80072ED8 hides them in the first of the story's missions only,
    setup::bells.set(MATCH_SETUP, 0);                // which the story's own game plays
    call_game(c, EMPTY_PICTURE_TABLES);
    message_begin(c);
    return true;
}

// ENG 800A6A8C (): a step of the battle. While it waits only the units and the effects go on
bool battle_step(CPU* c) {
    if (mem_read32(BATTLE_WAITS)) {
        call_game(c, STEP_UNITS);
        call_game(c, STEP_EFFECTS);
        return true;
    }
    mem_write32(BATTLE_CLOCK, mem_read32(BATTLE_CLOCK) + 1);
    mem_write32(MILLISECONDS, mem_read32(MILLISECONDS) + MILLISECONDS_A_STEP);
    if (!setup::tutorial(MATCH_SETUP)) call_game(c, STEP_ENDINGS);
    for (const u32 routine : {STEP_RULES, STEP_SENSORS, STEP_UNITS, STEP_CRATES, STEP_ITEMS, STEP_WEAPONS, STEP_SHOTS,
                              STEP_VEHICLES, STEP_EFFECTS, STEP_SCENERY, STEP_SOURCES})
        call_game(c, routine);
    if (plays_on_without_members() && mem_read32(BATTLE_CLOCK) % STEPS_A_SECOND == 0) fill_empty_teams(c);
    message_step(c);
    return true;
}

// SYS 8004054C (a row of bytes, how many)
bool battle_shuffle(CPU* c) {
    shuffle(c, c->r[4], c->r[5]);
    return true;
}

// SYS 800406AC (): when all have been silent for a while, one of player 1's team says something
bool battle_chatter(CPU* c) {
    if (mem_read32(RULES_ARE_DONE)) return true;
    if ((u16)(mem_read16(BATTLE_SECONDS) - mem_read16(SPOKEN_AT)) <= mem_read16(SILENCE)) return true;
    const u32 speaker = who_speaks(team_at(0));
    if (!speaker) return true;
    mem_write16(LAST_SPEAKER, type_number_of(speaker));
    say(c, speaker, next_phrase(c));
    return true;
}

// ENG 800722A4 (a unit): it is over for the one a mission was about. It and the first of player 1's team stand face to
// face at a place the level names, the camera looks there, and the unit dies
bool battle_last_meeting(CPU* c) {
    const u32 met = c->r[4], hero = MEMBERS.row(team_at(0), 0);
    const u32 place = call_game(c, ROUTINE_LEVEL_PART, LEVEL_PLACES) + 4 * (s16)mem_read16(MEETING_PLACE);
    stand_beside(c, met, place, 1);
    stand_beside(c, hero, place, -1);
    unit::body_flags.set(hero, unit::body_flags(hero) | unit::SPUN);
    look_at_place(c, view_link::camera(view_link_at(0)), place);
    call_own(c, met, own_routine::DIE);
    unit::body_flags.set(hero, unit::body_flags(hero) | unit::SPUN);
    unit::facing.set(met, FACES_LEFT);
    unit::facing.set(hero, FACES_RIGHT);
    unit::facing_wanted.set(met, FACES_RIGHT);       // the game's own mistake: it was meant for the other one
    return true;
}
