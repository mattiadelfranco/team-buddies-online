// match_turn.cpp - a turn of the match: what the game does again and again from the moment a battle is loaded until it is
// left. ENG 800A512C, hooked in recomp/mode_rules.inc. SYS 8003A89C calls it, or another routine for a battle that is
// paused or left (MATCH_STATE).
//
// In a turn the pads are read, the rules of the battle run one step, the picture is drawn, the sounds get their step, and
// it is seen whether the battle is over.
#include "match_turn.h"
#include "psx.h"
#include "region.h"
#include "shots.h"
#include "teams.h"
#include <iterator>

namespace {

using shots::random_number;

// ---- what the turn keeps
const u32 TURNS = ra(0x800C0464u);                   // how many there have been in this battle
const u32 MATCH_STATE = ra(0x800C0480u);             // what the match loop does next (State)
enum State : u32 { LOADING, PLAYING, PAUSED, LEAVING };
const u32 PAUSED_BY_PLAYER = ra(0x800C047Cu);        // 0: a pad is missing
const u32 PAUSING_VIEW = ra(0x800C0494u);            // -> the view of who paused, 0 no one
const u32 TURNS_PAUSED = ra(0x800C04ACu);            // the pause counts its own (ENG 800A5800), from 1024 back to 512
const u32 TURNS_SINCE_END = ra(0x800C047Au);         // u16
const u32 BATTLE_END = ra(0x800C0468u);              // namespace battle_end
const u32 RULES_ARE_DONE = ra(0x801197F8u);          // not 0: the level's rules decide nothing any more

// ---- the pads, as SYS 80041614 leaves them: a row each, and what kind it is
const u32 PAD_ROWS = ra(0x8004A904u), PAD_ROW_BYTES = 16, PAD_PRESSED = 2;   // u16: the buttons that were not held before
const u32 PAD_KINDS = ra(0x8004A98Cu);               // u8 each
constexpr u32 PAD_COUNT = 8, PAD_IS_USED = 0x5;      // both bits: it is there and someone plays with it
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
    const u32 players = setup::players(MATCH_SETUP);
    const bool one_is_gone = call_game(c, ROUTINE_READ_PADS) != 0;
    if (one_is_gone || call_game(c, ROUTINE_COUNT_PADS, players) < players) pause(c, 0);
}

u16 pressed_on(u32 a_pad) { return mem_read16(PAD_ROWS + a_pad * PAD_ROW_BYTES + PAD_PRESSED); }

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
    const s16 left = setup::turns_left(MATCH_SETUP);
    if (left <= 0) return false;
    setup::turns_left.set(MATCH_SETUP, (s16)(left - 1));
    return left == 1;
}

// Shortly before the time is up the music is another one, which hurries
void hurry_music(CPU* c) {
    constexpr s16 TURNS_IT_LASTS = 400;
    const u32 SONGS_OF_BATTLES = ra(0x8003A390u);    // the file's name
    constexpr u32 LENGTHS_OF_BATTLES = 1, HURRIED_SONG = 3;
    if (is_tutorial() || setup::turns_left(MATCH_SETUP) != TURNS_IT_LASTS) return;
    call_game(c, ROUTINE_STOP_MUSIC);
    call_game(c, ROUTINE_LOAD_MUSIC, SONGS_OF_BATTLES, LENGTHS_OF_BATTLES);
    call_game(c, ROUTINE_PLAY_MUSIC, HURRIED_SONG);
}

// ---------------------------------------------------------------- the song after the end
// The jingle of the end (team_end.cpp) comes first. After it the winner's kind of Buddy sings, one of four songs.

const u32 VBLANKS = ra(0x80049080u);                 // since the console was switched on
const u32 MUSIC_BEGAN = ra(0x800BD8D4u);             // the vblank it did, of the music that plays now
const u32 SONG_IS_CHOSEN = ra(0x800C04A8u);
const u32 SECTORS_OF_MUSIC = ra(0x8004A658u);        // s16: how many of the disc a song has, -1: its file's own table says
constexpr u32 JINGLE_VBLANKS = 200, SONG_VBLANKS = 250;

struct SongFile { u32 name; u16 sectors; };
const SongFile PLAYER_WON = {ra(0x8005409Cu), 202};
const SongFile PLAYER_LOST = {ra(0x800540A4u), 242};
const SongFile TEAM_WON = {ra(0x800540ACu), 170};

constexpr u32 SONGS_OF_A_KIND = 4, NO_SONG = ~0u;

// The songs of a unit's type: a Buddy of each people and its ghost have the same
u32 first_song_of_type(u32 type) {
    struct Singer { u32 one, other; };
    constexpr Singer SINGERS[] = {{0, 36}, {1, 42}, {3, 41}, {4, 40}, {5, 39}, {31, 38}, {33, 37}};
    u32 song = 0;
    for (const Singer& singer : SINGERS) {
        if (type == singer.one || type == singer.other) return song;
        song += SONGS_OF_A_KIND;
    }
    return NO_SONG;
}

u32 first_song_of_player() {
    const u32 its_team = team_at(0);
    const u32 place = game_list::first(its_team + MEMBERS.places_in_use);
    if (place == game_list::END) return NO_SONG;
    return first_song_of_type(unit_type::number(unit::type(MEMBERS.row(its_team, place))));
}

// (a colour) -> the people that has it, 0 to 7, in the order of their voices and songs
const u32 ROUTINE_PEOPLE_OF_COLOUR = ra(0x8003EBF0u);

// Port change: the setup has colours for four teams, and the game would take the fifth's from what follows them, the first
// one's stars. A team the menus did not set up has its colour in its own record (six.cpp)
u32 colour_of(u32 number) {
    return number < TEAMS_BY_GAME ? setup::colours(MATCH_SETUP, number) : team::colour(team_at(number));
}

u32 first_song_of_team(CPU* c, u32 number) {
    return call_game(c, ROUTINE_PEOPLE_OF_COLOUR, colour_of(number)) * SONGS_OF_A_KIND;
}

struct Song { const SongFile* file; u32 number; };

Song choose_song(CPU* c) {
    if (!setup::versus(MATCH_SETUP)) return {is_shown_as_winner(0) ? &PLAYER_WON : &PLAYER_LOST, first_song_of_player()};
    const u32 TEAMS_THAT_SCORE = ra(0x800BE814u);
    for (u32 number = 0; number < mem_read32(TEAMS_THAT_SCORE); number++)
        if (is_shown_as_winner(number)) return {&TEAM_WON, first_song_of_team(c, number)};
    return {nullptr, NO_SONG};
}

// Writes the name of the file at `name`: the language chosen on the first screen, 0 to 2 on the European disc, has an
// ending of its own. The setup's first value, 5, stands for none: the game then takes what was on the stack for a name,
// here there is none and no song
void write_name(CPU* c, u32 name, const SongFile& file) {
    const u32 ROUTINE_FORMAT_TEXT = ra(0x800222ECu); // the C library's sprintf
    const u32 NAME_AND_ENDING = ra(0x800540B4u), LANGUAGE = ra(0x8004A9C4u);
    const u32 ENDINGS_OF_NAME[] = {ra(0x800540BCu), ra(0x800540C4u), ra(0x800540D0u)};
    const u32 language = mem_read32(LANGUAGE);
    mem_write8(name, 0);
    if (language < std::size(ENDINGS_OF_NAME))
        shots::call_game(c, ROUTINE_FORMAT_TEXT, name, NAME_AND_ENDING, file.name, ENDINGS_OF_NAME[language]);
}

void play_song(CPU* c, const Song& song) {
    constexpr u32 NOT_A_SONG = 31, QUARTER = 64, ROOM_FOR_NAME = 48;
    u32 which = song.number + (random_number(c) & 0xFF) / QUARTER;
    if (which == NOT_A_SONG) which--;
    const StackRoom room(c, ROOM_FOR_NAME);
    write_name(c, room.address(), *song.file);
    mem_write16(SECTORS_OF_MUSIC, song.file->sectors);
    call_game(c, ROUTINE_STOP_MUSIC);
    call_game(c, ROUTINE_LOAD_MUSIC, room.address());
    call_game(c, ROUTINE_PLAY_MUSIC, which);
}

void step_end_music(CPU* c) {
    if (!has_ended()) return;
    const u32 lasted = mem_read32(VBLANKS) - mem_read32(MUSIC_BEGAN);
    const bool chosen = mem_read32(SONG_IS_CHOSEN) != 0;
    if (!chosen && lasted > JINGLE_VBLANKS) {
        mem_write32(SONG_IS_CHOSEN, 1);
        mem_write32(MUSIC_BEGAN, mem_read32(VBLANKS));
        const Song song = choose_song(c);
        if (song.file && song.number != NO_SONG) play_song(c, song);
    } else if (chosen && lasted > SONG_VBLANKS) {
        call_game(c, ROUTINE_STOP_MUSIC);
    }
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
    const u16 turns = mem_read16(TURNS_SINCE_END) + 1;
    mem_write16(TURNS_SINCE_END, turns);
    if (results_were_seen(turns)) go_to(LEAVING);
}

// Called from the match loop, rt_call (cpu.cpp) takes a routine for the loop's next step and has it begin: by the return
// address, which as in the game is another one while the turn calls its own. As long as this lives
class InsideTheTurn {
public:
    explicit InsideTheTurn(CPU* c) : cpu_(c), before_(c->r[31]) { c->r[31] = ra(0x800A5244u); }
    ~InsideTheTurn() { cpu_->r[31] = before_; }
    InsideTheTurn(const InsideTheTurn&) = delete;
    InsideTheTurn& operator=(const InsideTheTurn&) = delete;

private:
    CPU* cpu_;
    u32 before_;
};

void count_turn() { mem_write32(TURNS, mem_read32(TURNS) + 1); }

}  // namespace

// ENG 800A512C (): one turn -> 0
void match_turn(CPU* c) {
    const InsideTheTurn inside(c);
    count_turn();
    read_pads(c);
    run_rules(c);
    call_game(c, ROUTINE_PICTURE);
    pause_if_asked(c);
    step_end_music(c);
    call_game(c, ROUTINE_SOUNDS);
    leave_when_over();
    hurry_music(c);
    c->r[2] = 0;
}

// ---------------------------------------------------------------- a turn played again (match_turn.h)

GamePads pads_of_turn() {
    GamePads pads;
    memcpy(pads.bytes, g_ram + (PAD_ROWS & RAM_MASK), sizeof pads.bytes);
    return pads;
}

u32 turns_played() { return mem_read32(TURNS); }
bool match_is_played() { return mem_read32(MATCH_STATE) == PLAYING && !has_ended(); }

void match_turn_rules(CPU* c, const GamePads& pads) {
    const InsideTheTurn inside(c);
    count_turn();
    memcpy(g_ram + (PAD_ROWS & RAM_MASK), pads.bytes, sizeof pads.bytes);
    run_rules(c);
    picture_for_rules(c);
    sounds_count();
    leave_when_over();
}
