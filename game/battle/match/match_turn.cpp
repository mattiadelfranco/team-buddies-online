// match_turn.cpp - a turn of the match: what the game does again and again from the moment a battle is loaded until it is
// left. ENG 800A512C. The loop around it is at the end of this file: it loads the battle, takes
// turns (MATCH_STATE) until it is left, and clears up.
//
// In a turn the pads are read, the rules of the battle run one step, the picture is drawn, the sounds get their step, and
// it is seen whether the battle is over.
#include "game/battle/memory/battle_storage.h"
#include "battle.h"
#include "battle_routines.h"
#include "match_turn.h"
#include "next_frame.h"
#include "game/battle/sounds/end_music.h"
#include "game/battle/map/ground.h"
#include "game/battle/sounds/heard.h"
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/sounds/sound_steps.h"
#include "game/battle/input/battle_pads.h"
#include "game/console/psx.h"
#include "game/recompiled/game_call.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include "game/battle/teams/teams.h"

namespace {

// ---- what the turn keeps
const u32 TURNS = ra(0x800C0464u);                   // how many there have been in this battle
const u32 MATCH_STATE = ra(0x800C0480u);             // what the match loop does next (State)
enum State : u32 { LOADING, PLAYING, LEAVING = 3 };
const u32 BATTLE_END = ra(0x800C0468u);              // namespace battle_end
const u32 RULES_ARE_DONE = ra(0x801197F8u);          // not 0: the level's rules decide nothing any more

// ---- the pads (battle_pads.h)
constexpr u16 CROSS_BUTTON = 0x4000;

void go_to(State state) { mem_write32(MATCH_STATE, state); }

void read_pads() {
    if (netplay_plays_by_steps()) return;            // they were put there at the fixed point (match_pads.cpp)
    read_battle_pads();
}

u32 pad_row(u32 number) { return PAD_ROWS + number * controller::SIZE; }
u16 pressed_on(u32 number) { return controller::pressed(pad_row(number)); }

// ---------------------------------------------------------------- the rules

bool is_map_with_lava() {
    constexpr u32 FIRST = 29, LAST = 32;
    const u32 map = setup::map(MATCH_SETUP);
    return map >= FIRST && map <= LAST;
}

void run_rules(CPU* c) {
    terrain::step_moving_squares();
    if (is_map_with_lava()) terrain::step_lava(c);
    battle::step(c);
}

// ---------------------------------------------------------------- the time limit
// SYS 80043608 did both at once. They are two here, for a turn that is played again counts and starts no music.

// -> whether the time is up with this turn
bool count_time() {
    const s16 left = setup::steps_left(MATCH_SETUP);
    if (left <= 0) return false;
    setup::steps_left.set(MATCH_SETUP, (s16)(left - 1));
    return left == 1;
}

// Shortly before the time is up the music is another one, which hurries
void hurry_music() {
    constexpr s16 TURNS_IT_LASTS = 400;
    constexpr u32 HURRIED_SONG = 3;
    if (setup::steps_left(MATCH_SETUP) != TURNS_IT_LASTS) return;
    music::play("TEAMBUDM", HURRIED_SONG, music::ONCE);
}

// ---------------------------------------------------------------- leaving the battle

void set_end(u32 flags) { battle_end::state.set(BATTLE_END, battle_end::state(BATTLE_END) | flags); }
bool is_over() { return (battle_end::state(BATTLE_END) & battle_end::OVER) != 0; }

bool a_player_goes_on() {
    const u32 players = setup::players(MATCH_SETUP);
    for (u32 player = 0; player < players; player++)
        if (pressed_on(pad_of_player(player)) & CROSS_BUTTON) return true;
    return false;
}

// The results stay on the screen for a while; after the first seconds a player can go on
bool results_were_seen(u32 turns) {
    constexpr u32 MISSION_TURNS = 200, RESULTS_LEAST_TURNS = 175, RESULTS_MOST_TURNS = 625;
    if (setup::has(MATCH_SETUP, battle_trait::IS_MISSION)) return turns > MISSION_TURNS;
    return turns > RESULTS_MOST_TURNS || (turns > RESULTS_LEAST_TURNS && a_player_goes_on());
}

void leave_when_over() {
    const bool time_is_up = count_time();
    if (time_is_up && !is_over()) set_end(battle_end::OVER | battle_end::TIME_IS_UP);
    if (!is_over()) return;
    const u16 turns = battle_end::turns(BATTLE_END) + 1;
    battle_end::turns.set(BATTLE_END, turns);
    if (results_were_seen(turns)) go_to(LEAVING);
}

void count_turn() { mem_write32(TURNS, mem_read32(TURNS) + 1); }

}  // namespace

bool battle::is_decided_by_rules() { return mem_read32(RULES_ARE_DONE) != 0; }

void battle::take_turn(CPU* c) {
    const InsideTheStep step(c, INSIDE_THE_TURN);
    count_turn();
    end_music_play();
    read_pads();
    run_rules(c);
    make_picture(c);
    end_music_step();
    sounds::step();
    leave_when_over();
    hurry_music();
}

// ---------------------------------------------------------------- the loop: a battle from its loading until it is left

namespace {

// ENG 800A4F88 (): the battle's sounds, music and memory go. What that routine kept for the story, a battle has not
void clear_up() {
    motors_off();
    next_frame();
    sounds::end();
    music::stop();
    sounds::unload();
    setup::cheats.set(MATCH_SETUP, 0);
    battle_storage::back_to_mark(battle_storage::ABOVE);
    battle_storage::back_to_mark(battle_storage::BELOW);
}

}  // namespace

void battle::play(CPU* c) {
    setup::screens.set(MATCH_SETUP, setup::views(MATCH_SETUP) - 1);
    go_to(LOADING);
    for (;;) {
        view_match_step();                           // a snapshot can be put back in there: the state is read after it
        switch (mem_read32(MATCH_STATE)) {
        case LOADING: load(c); break;
        case PLAYING: take_turn(c); break;
        default:
            launcher_solo_over();
            clear_up();
            return;
        }
    }
}

// ---------------------------------------------------------------- a turn played again (match_turn.h)

GamePads pads_of_turn() {
    GamePads turn;
    for (u32 i = 0; i < PAD_COUNT; i++) {
        const u32 row = pad_row(i);
        turn.pads[i] = {controller::buttons(row), controller::stick_x(row), controller::stick_y(row)};
    }
    return turn;
}

void put_pads_of_turn(const GamePads& turn) {
    for (u32 i = 0; i < PAD_COUNT; i++) {
        const u32 row = pad_row(i);
        controller::buttons.set(row, turn.pads[i].buttons);
        controller::stick_x.set(row, turn.pads[i].stick_x);
        controller::stick_y.set(row, turn.pads[i].stick_y);
    }
}

u32 turns_played() { return mem_read32(TURNS); }
bool match_is_played() { return mem_read32(MATCH_STATE) == PLAYING; }
bool match_is_left() { return mem_read32(MATCH_STATE) == LEAVING; }
bool match_is_decided() { return battle::is_decided_by_rules() || is_over(); }

void match_turn_rules(CPU* c) {
    const InsideTheStep step(c, INSIDE_THE_TURN);
    count_turn();
    run_rules(c);
    picture_for_rules(c);
    if (battle::is_decided_by_rules()) sounds::mute();   // as the picture does (battle_picture.cpp)
    end_music_step();
    sounds_count();
    leave_when_over();
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
u32 match_turn(CPU* c) { battle::take_turn(c); return 0; }                                    // ENG 800A512C
