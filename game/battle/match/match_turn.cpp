// match_turn.cpp - a turn of the match: what the game does again and again from the moment a battle is loaded until it is
// left. ENG 800A512C, hooked in recomp/mode_rules.inc. The loop around it is at the end of this file: SYS 8003A89C, hooked in
// recomp/battle_start.inc, loads the battle, takes a turn or waits (MATCH_STATE) until it is left, and clears up.
//
// In a turn the pads are read, the rules of the battle run one step, the picture is drawn, the sounds get their step, and
// it is seen whether the battle is over.
#include "match_turn.h"
#include "game/battle/sounds/end_music.h"
#include "game/online/match_pads.h"
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include "game/battle/teams/teams.h"

namespace {

// ---- what the turn keeps
const u32 TURNS = ra(0x800C0464u);                   // how many there have been in this battle
const u32 MATCH_STATE = ra(0x800C0480u);             // what the match loop does next (State)
enum State : u32 { LOADING, PLAYING, PAUSED, LEAVING };
const u32 PAUSED_BY_PLAYER = ra(0x800C047Cu);        // 0: a pad is missing
const u32 PAUSING_VIEW = ra(0x800C0494u);            // -> the view of who paused, 0 no one
const u32 TURNS_PAUSED = ra(0x800C04ACu);            // the pause counts its own (wait_while_paused)
const u32 BATTLE_END = ra(0x800C0468u);              // namespace battle_end
const u32 RULES_ARE_DONE = ra(0x801197F8u);          // not 0: the level's rules decide nothing any more

// ---- the pads, as SYS 80041614 leaves them (match_pads.h)
const u32 PAD_KINDS = ra(0x8004A98Cu);               // what kind each is, u8
constexpr u32 PAD_IS_USED = 0x5;      // both bits: it is there and someone plays with it
constexpr u16 START_BUTTON = 0x0008, CROSS_BUTTON = 0x4000;

// ---- the routines a turn is made of
const u32 ROUTINE_READ_PADS = ra(0x80041614u);       // () -> 1: one that is played with is gone
const u32 ROUTINE_COUNT_PADS = ra(0x80041B3Cu);      // (how many are needed, 0) -> how many there are
const u32 ROUTINE_TUTORIAL = ra(0x8011C468u);        // (0)
const u32 ROUTINE_MOVE_GROUND = ra(0x800A921Cu);     // (): the pictures of the ground that move, water and the like
const u32 ROUTINE_MAKE_BUBBLES = ra(0x800A9034u);    // (): over the lava, on a block that some view sees
const u32 ROUTINE_RULES = ra(0x800A6A8Cu);           // (): one step of them
const u32 ROUTINE_PICTURE = ra(0x800A2EF0u);         // (): draws every view and waits for the screen
const u32 ROUTINE_SOUNDS = ra(0x8003DEC4u);          // (): their step, sound_steps.cpp
const u32 ROUTINE_MUTE_SOUNDS = ra(0x8003F35Cu);     // ()

// ---- the music, from the disc
const u32 ROUTINE_STOP_MUSIC = ra(0x8003E9CCu);      // ()
const u32 ROUTINE_LOAD_MUSIC = ra(0x8003E7C0u);      // (its file's name, which of the lists of songs' lengths is this file's)
const u32 ROUTINE_PLAY_MUSIC = ra(0x8003E838u);      // (which song of the file, 0)

bool is_tutorial() { return setup::tutorial(MATCH_SETUP) != 0; }
bool has_ended() { return mem_read32(RULES_ARE_DONE) != 0; }

void go_to(State state) {
    mem_write32(MATCH_STATE, state);
    mem_write32(TURNS_PAUSED, 0);
}

// ---------------------------------------------------------------- pausing

// a_view: of the player who asked for it, 0: a pad is missing
void pause(CPU* c, u32 a_view) {
    go_to(PAUSED);
    mem_write32(PAUSED_BY_PLAYER, a_view != 0);
    mem_write32(PAUSING_VIEW, a_view);
    if (!is_tutorial()) call_game(c, ROUTINE_STOP_MUSIC);
    call_game(c, ROUTINE_MUTE_SOUNDS);
}

void read_pads(CPU* c) {
    if (netplay_plays_by_steps()) return;            // they were put there at the fixed point (match_pads.cpp)
    const u32 players = setup::players(MATCH_SETUP);
    const bool one_is_gone = call_game(c, ROUTINE_READ_PADS) != 0;
    if (one_is_gone || call_game(c, ROUTINE_COUNT_PADS, players) < players) pause(c, 0);
}

u16 pressed_on(u32 a_pad) { return controller::pressed(PAD_ROWS + a_pad * controller::SIZE); }

void pause_if_asked(CPU* c) {
    for (u32 i = 0; i < setup::views(MATCH_SETUP); i++) {
        const u32 a_view = view_at(i);
        if (view::unit(a_view) && pressed_on(view::pad(a_view)) & START_BUTTON && !has_ended()) pause(c, a_view);
    }
}

// ---------------------------------------------------------------- the rules

bool is_map_with_lava() {
    constexpr u32 FIRST = 29, LAST = 32;
    const u32 map = setup::map(MATCH_SETUP);
    return map >= FIRST && map <= LAST;
}

void run_rules(CPU* c) {
    if (is_tutorial()) {
        mem_write32(PAUSED_BY_PLAYER, 0);
        call_game(c, ROUTINE_TUTORIAL);
    }
    call_game(c, ROUTINE_MOVE_GROUND);
    if (is_map_with_lava()) call_game(c, ROUTINE_MAKE_BUBBLES);
    if (mem_read32(MATCH_STATE) != PAUSED) call_game(c, ROUTINE_RULES);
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
void hurry_music(CPU* c) {
    constexpr s16 TURNS_IT_LASTS = 400;
    const u32 SONGS_OF_BATTLES = ra(0x8003A390u);    // the file's name
    constexpr u32 LENGTHS_OF_BATTLES = 1, HURRIED_SONG = 3;
    if (is_tutorial() || setup::steps_left(MATCH_SETUP) != TURNS_IT_LASTS) return;
    call_game(c, ROUTINE_STOP_MUSIC);
    call_game(c, ROUTINE_LOAD_MUSIC, SONGS_OF_BATTLES, LENGTHS_OF_BATTLES);
    call_game(c, ROUTINE_PLAY_MUSIC, HURRIED_SONG);
}

// ---------------------------------------------------------------- leaving the battle

void set_end(u32 flags) { battle_end::state.set(BATTLE_END, battle_end::state(BATTLE_END) | flags); }
bool is_over() { return (battle_end::state(BATTLE_END) & battle_end::OVER) != 0; }

bool a_player_goes_on() {
    for (u32 i = 0; i < PAD_COUNT; i++)
        if ((mem_read8(PAD_KINDS + i) & PAD_IS_USED) == PAD_IS_USED && pressed_on(i) & CROSS_BUTTON) return true;
    return false;
}

// The results stay on the screen for a while; after the first seconds a player can go on
bool results_were_seen(u32 turns) {
    constexpr u32 MISSION_TURNS = 200, RESULTS_LEAST_TURNS = 175, RESULTS_MOST_TURNS = 625;
    if (setup::has(MATCH_SETUP, battle_trait::IS_MISSION)) return turns > MISSION_TURNS;
    return turns > RESULTS_MOST_TURNS || (turns > RESULTS_LEAST_TURNS && a_player_goes_on());
}

void leave_when_over() {
    if (is_tutorial()) {
        if (battle_end::state(BATTLE_END) & battle_end::TUTORIAL_IS_DONE) go_to(LEAVING);
        return;
    }
    const bool time_is_up = count_time();
    if (time_is_up && !is_over()) set_end(battle_end::OVER | battle_end::TIME_IS_UP);
    if (!is_over()) return;
    const u16 turns = battle_end::turns(BATTLE_END) + 1;
    battle_end::turns.set(BATTLE_END, turns);
    if (results_were_seen(turns)) go_to(LEAVING);
}

void count_turn() { mem_write32(TURNS, mem_read32(TURNS) + 1); }

}  // namespace

// ENG 800A512C (): one turn -> 0
void match_turn(CPU* c) {
    const InsideTheStep step(c, INSIDE_THE_TURN);
    count_turn();
    end_music_play(c);
    read_pads(c);
    run_rules(c);
    call_game(c, ROUTINE_PICTURE);
    pause_if_asked(c);
    end_music_step(c);
    call_game(c, ROUTINE_SOUNDS);
    leave_when_over();
    hurry_music(c);
    c->r[2] = 0;
}

// ---------------------------------------------------------------- the loop: a battle from its loading until it is left

namespace {

const u32 ROUTINE_LOAD = ra(0x800A4568u);            // (): battle_load.cpp; the match is PLAYING then
const u32 ROUTINE_TURN = ra(0x800A512Cu);            // (): match_turn
const u32 ROUTINE_WAIT_DRAWN = ra(0x8001BC08u), ROUTINE_WAIT_VBLANK = ra(0x800205ACu);   // (0)
const u32 VBLANKS_OF_PICTURE = ra(0x8004906Cu);      // u8: how many there have been since the last picture
const u32 ROUTINE_END_SOUNDS = ra(0x8003E454u);      // (): every one that is heard
const u32 ROUTINE_FREE_SOUNDS = ra(0x8003DB44u);     // (): the sound chip's memory of those the battle had
const u32 ROUTINE_LET_GO_AGAIN = ra(0x8003D89Cu);    // (which end of the memory): what is there need not stay
const u32 ROUTINE_GIVE_MEMORY = ra(0x8003D7B4u);     // (which end of the memory): all that was taken since it was marked
constexpr u32 FIRST_END = 0, LAST_END = 1;

// ENG 800A5800 (): one picture of a battle that is paused, with the game's menu or its word that a pad is missing
void wait_while_paused(CPU* c) {
    constexpr u32 COUNT_FROM = 512, COUNT_TO = 1024;
    const bool one_is_gone = call_game(c, ROUTINE_READ_PADS) != 0;
    if (one_is_gone) mem_write32(PAUSING_VIEW, 0);
    call_game(c, ROUTINE_PICTURE);
    call_game(c, ROUTINE_SOUNDS);
    const u32 turns = mem_read32(TURNS_PAUSED) + 1;
    mem_write32(TURNS_PAUSED, turns == COUNT_TO ? COUNT_FROM : turns);
}

// ENG 800A4F88 (): the battle's sounds, music and memory go. What that routine kept for the story, a battle has not
void clear_up(CPU* c) {
    motors_off();
    call_game(c, ROUTINE_WAIT_DRAWN);
    call_game(c, ROUTINE_WAIT_VBLANK);
    mem_write8(VBLANKS_OF_PICTURE, 0);
    call_game(c, ROUTINE_END_SOUNDS);
    call_game(c, ROUTINE_STOP_MUSIC);
    call_game(c, ROUTINE_FREE_SOUNDS);
    setup::cheats.set(MATCH_SETUP, 0);
    for (u32 end : {LAST_END, FIRST_END}) call_game(c, ROUTINE_LET_GO_AGAIN, end);
    for (u32 end : {LAST_END, FIRST_END}) call_game(c, ROUTINE_GIVE_MEMORY, end);
}

}  // namespace

// SYS 8003A89C () -> what comes after the battle: the menus. The story's missions and the tutorial keep the game's own code
bool match_play(CPU* c) {
    constexpr u32 MENUS_FOLLOW = 3;
    if (is_tutorial() || !setup::versus(MATCH_SETUP)) return false;
    setup::screens.set(MATCH_SETUP, setup::views(MATCH_SETUP) - 1);
    go_to(LOADING);
    for (;;) {
        view_match_step();                           // a snapshot can be put back in there: the state is read after it
        switch (mem_read32(MATCH_STATE)) {
        case LOADING: call_game(c, ROUTINE_LOAD); break;
        case PLAYING: call_game(c, ROUTINE_TURN); break;
        case PAUSED: wait_while_paused(c); break;
        default:
            launcher_solo_over();
            clear_up(c);
            c->r[2] = MENUS_FOLLOW;
            return true;
        }
    }
}

// ---------------------------------------------------------------- a turn played again (match_turn.h)

GamePads pads_of_turn() {
    GamePads pads;
    memcpy(pads.bytes, g_ram + (PAD_ROWS & RAM_MASK), sizeof pads.bytes);
    return pads;
}

void put_pads_of_turn(const GamePads& pads) { memcpy(g_ram + (PAD_ROWS & RAM_MASK), pads.bytes, sizeof pads.bytes); }

u32 turns_played() { return mem_read32(TURNS); }
bool match_is_played() { return mem_read32(MATCH_STATE) == PLAYING; }
bool match_is_on() { return match_is_played() || mem_read32(MATCH_STATE) == PAUSED; }
bool match_is_left() { return mem_read32(MATCH_STATE) == LEAVING; }
bool match_is_decided() { return has_ended() || is_over(); }

void match_turn_rules(CPU* c) {
    const InsideTheStep step(c, INSIDE_THE_TURN);
    count_turn();
    run_rules(c);
    picture_for_rules(c);
    if (has_ended()) sounds_mute(c);                 // as the picture does (ENG 800A33A4)
    end_music_step(c);
    sounds_count();
    leave_when_over();
}
