// end_music.cpp - the music after the end of a battle (end_music.h): a jingle, then the winner's kind of Buddy sings one of
// its four songs, then nothing.
#include "end_music.h"
#include "match_turn.h"
#include "psx.h"
#include "region.h"
#include "shots.h"
#include "teams.h"
#include <iterator>

namespace {

using shots::random_number;

const u32 RULES_ARE_DONE = ra(0x801197F8u);          // not 0: the battle is decided
bool has_ended() { return mem_read32(RULES_ARE_DONE) != 0; }

// ---- the music, from the disc
const u32 ROUTINE_STOP_MUSIC = ra(0x8003E9CCu);      // ()
const u32 ROUTINE_LOAD_MUSIC = ra(0x8003E7C0u);      // (its file's name, which of the lists of songs' lengths is this file's)
const u32 ROUTINE_PLAY_MUSIC = ra(0x8003E838u);      // (which song of the file, 0)
const u32 SECTORS_OF_MUSIC = ra(0x8004A658u);        // s16: how many of the disc a song has, -1: its file's own table says

// ---------------------------------------------------------------- which song it is

struct SongFile { u32 name; u16 sectors; };
enum SongFileNumber : u32 { PLAYER_WON, PLAYER_LOST, TEAM_WON };
const SongFile SONG_FILES[] = {{ra(0x8005409Cu), 202}, {ra(0x800540A4u), 242}, {ra(0x800540ACu), 170}};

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

struct Song { SongFileNumber file; u32 number; };

// The first of the winner's four songs
Song first_song(CPU* c) {
    if (!setup::versus(MATCH_SETUP)) return {is_shown_as_winner(0) ? PLAYER_WON : PLAYER_LOST, first_song_of_player()};
    const u32 TEAMS_THAT_SCORE = ra(0x800BE814u);
    for (u32 number = 0; number < mem_read32(TEAMS_THAT_SCORE); number++)
        if (is_shown_as_winner(number)) return {TEAM_WON, first_song_of_team(c, number)};
    return {TEAM_WON, NO_SONG};
}

// One of the four at random. NO_SONG: nobody has won, or who has won does not sing
Song choose_song(CPU* c) {
    constexpr u32 NOT_A_SONG = 31, QUARTER = 64;
    Song song = first_song(c);
    if (song.number == NO_SONG) return song;
    song.number += (random_number(c) & 0xFF) / QUARTER;
    if (song.number == NOT_A_SONG) song.number--;
    return song;
}

// ---------------------------------------------------------------- what the CD is told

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
    constexpr u32 ROOM_FOR_NAME = 48;
    const SongFile& file = SONG_FILES[song.file];
    const StackRoom room(c, ROOM_FOR_NAME);
    write_name(c, room.address(), file);
    mem_write16(SECTORS_OF_MUSIC, file.sectors);
    call_game(c, ROUTINE_STOP_MUSIC);
    call_game(c, ROUTINE_LOAD_MUSIC, room.address());
    call_game(c, ROUTINE_PLAY_MUSIC, song.number);
}

void play_jingle(CPU* c, bool a_player) {
    const u32 NAME_OF_FILE = ra(0x800C65E4u);
    constexpr u32 LENGTHS_OF_BATTLES = 1, FOR_A_PLAYER = 1, FOR_NO_PLAYER = 2;
    call_game(c, ROUTINE_STOP_MUSIC);
    call_game(c, ROUTINE_LOAD_MUSIC, NAME_OF_FILE, LENGTHS_OF_BATTLES);
    call_game(c, ROUTINE_PLAY_MUSIC, a_player ? FOR_A_PLAYER : FOR_NO_PLAYER);
}

// ---------------------------------------------------------------- the game's own time: vblanks
// Only until the battle's time counts for everyone (sounds_count_steps): this goes then.

const u32 VBLANKS = ra(0x80049080u);                 // since the console was switched on
const u32 MUSIC_BEGAN = ra(0x800BD8D4u);             // the vblank it did, of the music that plays now
const u32 SONG_IS_CHOSEN = ra(0x800C04A8u);
constexpr u32 VBLANKS_A_TURN = 2, JINGLE_VBLANKS = 200, SONG_VBLANKS = 250;

void step_by_vblanks(CPU* c) {
    const u32 lasted = mem_read32(VBLANKS) - mem_read32(MUSIC_BEGAN);
    const bool chosen = mem_read32(SONG_IS_CHOSEN) != 0;
    if (!chosen && lasted > JINGLE_VBLANKS) {
        mem_write32(SONG_IS_CHOSEN, 1);
        mem_write32(MUSIC_BEGAN, mem_read32(VBLANKS));
        const Song song = choose_song(c);
        if (song.number != NO_SONG) play_song(c, song);
    } else if (chosen && lasted > SONG_VBLANKS) {
        call_game(c, ROUTINE_STOP_MUSIC);
    }
}

// ---------------------------------------------------------------- the battle's time: turns

void give_order(u32 what) {
    end_music::what.set(END_MUSIC, (u16)what);
    end_music::turns.set(END_MUSIC, 0);
}

void order_song(CPU* c) {
    const Song song = choose_song(c);
    give_order(song.number == NO_SONG ? end_music::NO_SONG : end_music::SONG);
    end_music::file.set(END_MUSIC, (u16)song.file);
    end_music::song.set(END_MUSIC, (u16)song.number);
}

void step_by_turns(CPU* c) {
    constexpr u32 JINGLE_TURNS = JINGLE_VBLANKS / VBLANKS_A_TURN, SONG_TURNS = SONG_VBLANKS / VBLANKS_A_TURN;
    const u32 turns = end_music::turns(END_MUSIC) + 1u, what = end_music::what(END_MUSIC);
    end_music::turns.set(END_MUSIC, (u16)turns);
    const bool is_jingle = what == end_music::JINGLE_FOR_PLAYER || what == end_music::JINGLE_FOR_NO_PLAYER;
    const bool is_song = what == end_music::SONG || what == end_music::NO_SONG;
    if (is_jingle && turns > JINGLE_TURNS) order_song(c);
    else if (is_song && turns > SONG_TURNS) give_order(end_music::SILENCE);
}

}  // namespace

// ---------------------------------------------------------------- for the others (end_music.h)

void end_music_begin(CPU* c, bool a_player) {
    if (sounds_count_steps()) {
        give_order(a_player ? end_music::JINGLE_FOR_PLAYER : end_music::JINGLE_FOR_NO_PLAYER);
        return;
    }
    mem_write32(MUSIC_BEGAN, mem_read32(VBLANKS));
    play_jingle(c, a_player);
}

void end_music_step(CPU* c) {
    if (!has_ended()) return;
    if (sounds_count_steps()) step_by_turns(c);
    else step_by_vblanks(c);
}

void end_music_play(CPU* c) {
    static u32 carried_out = 0;                      // the turn that gave the order carried out last, 0 none yet
    if (!has_ended()) carried_out = 0;
    if (!sounds_count_steps() || !has_ended()) return;
    // By its turn, not by its age: turns that are played again can move the end back to an earlier one
    const u32 given_in = turns_played() - end_music::turns(END_MUSIC);
    if (given_in == carried_out) return;
    carried_out = given_in;
    switch (end_music::what(END_MUSIC)) {
    case end_music::JINGLE_FOR_PLAYER: play_jingle(c, true); break;
    case end_music::JINGLE_FOR_NO_PLAYER: play_jingle(c, false); break;
    case end_music::SONG: play_song(c, {(SongFileNumber)end_music::file(END_MUSIC), end_music::song(END_MUSIC)}); break;
    case end_music::SILENCE: call_game(c, ROUTINE_STOP_MUSIC); break;
    default: break;
    }
}
