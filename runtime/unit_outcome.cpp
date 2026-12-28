// unit_outcome.cpp - the rewrite's units family: the battle is over, and each unit shows what it thinks of that. First it
// lets go of everything and its mind takes it back to where it can be seen; there the winners are glad and the others sad,
// each in a move of its own that goes on and on.
#include "game_records.h"
#include "physics.h"
#include "teams.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_DROP_CRATES = ra(0x800F5808u);     // (a vehicle): it lets go of the crates it has picked up
const u32 ROUTINE_GET_OUT = ra(0x80057D94u);         // (a unit): of its vehicle
const u32 ROUTINE_LET_WEAPON_GO = ra(0x80077EC8u);   // (a unit, 1: it dies)
const u32 ROUTINE_SHOW_AGAIN = ra(0x800779A8u);      // (a thing): it was invisible and comes in sight in a ring of puffs
const u32 ROUTINE_CLEAR_MIND = ra(0x800CCED8u);      // (a mind, 1: its paths too)
const u32 ROUTINE_SET_ATTITUDE = ra(0x800CCD58u);    // (a mind, an attitude, for how many steps)
const u32 ROUTINE_MEMBER_OF_PLAYER = ra(0x80079DECu); // (a team) -> its unit that its player steers, 0 none
const u32 ROUTINE_ROUND = ra(0x80055600u);           // (a unit): unit_round
const u32 ROUTINE_IS_IN_VIEW = ra(0x8008E7E8u);      // (-> a place) -> whether a player sees it
const u32 ROUTINE_LEVEL_PART = ra(0x800ABD04u);      // (part) -> what the level says there
const u32 ROUTINE_SET_CAMERA_MODE = ra(0x800A1F9Cu); // (a camera, camera::mode)
const u32 ROUTINE_CAMERA_OPTION = ra(0x80043A94u);   // (camera::mode, a player or -1 for all): as if chosen in the options
const u32 ROUTINE_FIRST_IN_LINE = ra(0x8006E238u);   // (kinds, from, to, a thing to ignore; how high) -> the first thing between
const u32 ROUTINE_NEW_MARK = ra(0x80084314u);        // () -> a free place for a mark on the screen, 0 none
const u32 ROUTINE_SHOW_PAIN = ra(0x8008D1DCu);       // (a mark, a unit, which of the four round its head, how much of it)
const u32 ROUTINE_RANDOM = ra(0x80020984u);
const u32 LAST_PLACE = ra(0x800B5804u);              // s16: which of the places in LEVEL_PLACES the end is seen at
constexpr u32 LEVEL_PLACES = 4;                      // a part of the level: how many, then a position each

// ---------------------------------------------------------------- the game's numbers
constexpr u32 EVERYONE = ~0u;                        // of ROUTINE_CAMERA_OPTION
constexpr u32 GOES_INTO_SIGHT = 4, IS_IN_SIGHT = 1;  // of mind::attitude_given, once the battle is over
constexpr u32 ATTITUDE_STEPS = 75;

struct Outcome { u32 category; u16 kind; };          // of its move: moveset, and the same in clip::flags
constexpr Outcome GLAD = {moveset::VICTORY, clip::VICTORY}, SAD = {moveset::DEFEAT, clip::DEFEAT};
bool has_won(u32 a_team) { return is_shown_as_winner(mem_read32(team::number.at(a_team))); }

void set_camera_mode(CPU* c, u32 its_camera, u32 mode) {
    call_game(c, ROUTINE_SET_CAMERA_MODE, its_camera, mode);
    call_game(c, ROUTINE_CAMERA_OPTION, mode, EVERYONE);
}

// ---------------------------------------------------------------- it lets go of everything
void empty_its_hands(CPU* c, u32 buddy) {
    constexpr u32 PACE = 256;
    constexpr s32 UPWARDS = -256;
    if (unit::in_hand(buddy)) call_game(c, ROUTINE_LET_WEAPON_GO, buddy, 0);
    grab(c, buddy, 0);
    if (!unit::carries(buddy)) return;
    fling_carried(c, buddy, PACE, UPWARDS);
    unit::carries.set(buddy, 0);
}

// None of its type hides any more
void stop_sneaking(CPU* c, u32 buddy) {
    if (!unit_type::sneaks(unit::type(buddy))) return;
    call_game(c, ROUTINE_SHOW_AGAIN, buddy);
    unit_type::sneaks.set(unit::type(buddy), 0);
}

u32 place_of_the_end(CPU* c) {
    const u32 places = call_game(c, ROUTINE_LEVEL_PART, LEVEL_PLACES);
    return mem_read32(places) ? places + 4 + (u32)(s16)mem_read16(LAST_PLACE) * position::SIZE : 0;
}

void look_at_the_end(CPU* c, u32 its_camera) {
    if (camera::mode(its_camera) == camera::LOOKS_AT_PLACE) return;
    set_camera_mode(c, its_camera, camera::LOOKS_AT_PLACE);
    camera::place.set(its_camera, place_of_the_end(c));
}

void let_player_only_watch(CPU* c, u32 a_team) {
    const u32 number = mem_read32(team::number.at(a_team));
    const u32 steered = call_game(c, ROUTINE_MEMBER_OF_PLAYER, a_team);
    const u32 its_camera = number < setup::players(MATCH_SETUP) ? view::camera(view_link::view(view_link_at(number))) : 0;
    if (steered) set_control(c, steered, unit::BY_COMPUTER);
    if (its_camera) look_at_the_end(c, its_camera);
}

// Its face is not for its player to see: whatever the camera was sent to, it goes back to the level's place for the end.
// Not on the maps of the story, which have a type of battle of their own also when a battle is played there
void keep_loser_watching(CPU* c, u32 a_team) {
    if (setup::battle_type(MATCH_SETUP) == setup::STORY || !team::steered(a_team) || !place_of_the_end(c)) return;
    if (const u32 its_camera = view_link::camera(view_link_at(mem_read32(team::number.at(a_team))))) look_at_the_end(c, its_camera);
}

void stop_fighting(CPU* c, u32 buddy) {
    unit::body_flags.set(buddy, unit::body_flags(buddy) | unit::SHOWN);
    if (const u32 its_vehicle = unit::vehicle(buddy)) {
        call_game(c, ROUTINE_DROP_CRATES, its_vehicle);
        call_game(c, ROUTINE_GET_OUT, buddy);
    }
    empty_its_hands(c, buddy);
    stop_sneaking(c, buddy);
    const u32 its_mind = buddy + unit::MIND;
    call_game(c, ROUTINE_CLEAR_MIND, its_mind, 1);
    c->r[6] = ATTITUDE_STEPS;
    call_game(c, ROUTINE_SET_ATTITUDE, its_mind, GOES_INTO_SIGHT);
    mind::attitude_given.set(its_mind, GOES_INTO_SIGHT);
    let_player_only_watch(c, unit::team(buddy));
}

// ---------------------------------------------------------------- it goes where it can be seen
bool is_in_view(CPU* c, u32 place) { return call_game(c, ROUTINE_IS_IN_VIEW, place) != 0; }

// As long as nobody sees it, it goes from one place of its path to the next in no time
void skip_to_where_it_is_seen(CPU* c, u32 buddy) {
    const u32 its_mind = buddy + unit::MIND;
    while (mind::path_top(its_mind) >= 0) {
        const u32 next = its_mind + mind::PATH + (u32)mind::path_top(its_mind) * position::SIZE;
        if (is_in_view(c, next)) break;
        position::first_half.set(buddy + unit::POSITION, position::first_half(next));
        position::second_half.set(buddy + unit::POSITION, position::second_half(next));
        call_game(c, ROUTINE_ROUND, buddy);          // on the way it takes that place off its path
    }
    mind::attitude_given.set(its_mind, IS_IN_SIGHT);
}

// ---------------------------------------------------------------- what it shows
// It sobs once and then cries, over and over, with tears round its head from the second time on
u32 sad_move(CPU* c, u32 buddy) {
    constexpr u32 TEARS = 4, HOW_MUCH = 20;
    const u32 moves = unit_type::moves(unit::type(buddy));
    const u32 sob = find_clip(moves, 0, moveset::DEFEAT), cry = find_clip(moves, 1, moveset::DEFEAT);
    if (cry != unit::clip(buddy, unit::UPPER) && cry != unit::clip(buddy, unit::LEGS))
        return unit::state_flags(buddy) & unit::HELPLESS ? cry : sob;
    for (u32 which = 0; which < TEARS; which++) {
        const u32 mark = call_game(c, ROUTINE_NEW_MARK);
        c->r[6] = which;
        c->r[7] = HOW_MUCH;
        call_game(c, ROUTINE_SHOW_PAIN, mark, buddy);
    }
    return cry;
}

// -> 0: it has none
u32 glad_move(CPU* c, u32 buddy) {
    const u32 moves = unit_type::moves(unit::type(buddy)), how_many = moveset::clips(moves, moveset::VICTORY);
    return how_many ? find_clip(moves, call_game(c, ROUTINE_RANDOM) % how_many, moveset::VICTORY) : 0;
}

// Whom the camera shows: the unit its team's player had; when the computer plays alone, whoever has a view
bool is_the_star(u32 buddy) {
    return setup::players(MATCH_SETUP) == 0 ? unit::view(buddy) != 0 : team::steered(unit::team(buddy)) == buddy;
}

void show_face(CPU* c, u32 buddy) {
    const u32 its_view = unit::view(buddy);
    if (!view::camera(its_view)) return;
    set_camera_mode(c, view::camera(its_view), camera::LOOKS_AT_FACE);
    follow_in_view(c, its_view, buddy);
}

// The move it is in goes on to its end, if that is what the end is about
bool is_in_the_middle(u32 buddy, u16 kind) {
    if (!(unit::state_flags(buddy) & unit::HELPLESS)) return false;
    const u32 its_clip = unit::clip(buddy, unit::UPPER);
    return unit::frame(buddy, unit::UPPER) != unit::frame_last(buddy, unit::UPPER) || !its_clip || !(clip::flags(its_clip) & kind);
}

void show_feelings(CPU* c, u32 buddy, const Outcome& outcome) {
    if (is_in_the_middle(buddy, outcome.kind)) return;
    const u32 its_move = outcome.category == moveset::DEFEAT ? sad_move(c, buddy) : glad_move(c, buddy);
    if (!its_move) return;
    play_whole_body(buddy, its_move);
    if (unit::state_flags(buddy) & unit::HELPLESS) return;
    unit::state_flags.set(buddy, unit::state_flags(buddy) | unit::HELPLESS);
    call_game(c, ROUTINE_CLEAR_MIND, buddy + unit::MIND, 1);
    if (is_the_star(buddy)) show_face(c, buddy);
}

// What stands between it and the camera in front of it is taken away
void clear_line_of_sight(CPU* c, u32 buddy) {
    constexpr u32 FIFTH = 16;                        // where a routine finds what does not fit in the registers
    const u32 its_view = unit::view(buddy), its_camera = its_view ? view::camera(its_view) : 0;
    if (!its_camera || camera::mode(its_camera) != camera::LOOKS_AT_FACE) return;
    mem_write32(c->r[29] - STACK_FOR_CALL + FIFTH, 0);          // a height, of no use here
    c->r[6] = its_camera + camera::POSITION;
    c->r[7] = buddy;
    if (const u32 between = call_game(c, ROUTINE_FIRST_IN_LINE, 1u << KIND_SCENERY | physics::AS_HIGH_AS_IT_IS, buddy + unit::POSITION))
        call_own(c, between, own_routine::END, FREE_ITS_PLACE);
}

// On this map the second team shows nothing. It is a mission where that team is a vehicle; the game asks for the map alone
bool shows_nothing(u32 buddy) {
    constexpr u32 MAP_OF_VEHICLE = 4;
    return setup::map(MATCH_SETUP) == MAP_OF_VEHICLE && mem_read32(team::number.at(unit::team(buddy))) == 1;
}

}  // namespace

// ENG 80063E3C (unit), once a step after the battle's end
bool unit_show_outcome(CPU* c) {
    const u32 buddy = c->r[4], attitude = mind::attitude_given(buddy + unit::MIND);
    const bool is_glad = has_won(unit::team(buddy));
    if (!is_glad) keep_loser_watching(c, unit::team(buddy));
    if (attitude != GOES_INTO_SIGHT && attitude != IS_IN_SIGHT) {
        unit::state_flags.set(buddy, unit::state_flags(buddy) | unit::UNHARMED);
        if (!shows_nothing(buddy)) stop_fighting(c, buddy);
        return true;
    }
    if (is_in_view(c, buddy + unit::POSITION)) show_feelings(c, buddy, is_glad ? GLAD : SAD);
    else skip_to_where_it_is_seen(c, buddy);
    clear_line_of_sight(c, buddy);
    return true;
}
