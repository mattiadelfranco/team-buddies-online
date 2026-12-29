// end_music.cpp - the music after the end of a battle (end_music.h): a jingle, then the winner's kind of Buddy sings one of
// its four songs, then nothing.
#include "end_music.h"
#include "battle_sounds.h"
#include "heard.h"
#include "game/battle/match/match_turn.h"
#include "game/console/psx.h"
#include "game/battle/maths/random_numbers.h"
#include "game/recompiled/region.h"
#include "game/battle/teams/teams.h"
#include <iterator>

namespace {

using maths::random_number;

const u32 RULES_ARE_DONE = ra(0x801197F8u);          // not 0: the battle is decided
bool has_ended() { return mem_read32(RULES_ARE_DONE) != 0; }

// ---------------------------------------------------------------- which song it is

constexpr u32 SONGS_OF_A_KIND = 4, NO_SONG = ~0u;

u32 first_song_of_team(u32 number) {
    return sounds::people_of_colour(colour_of_team(number)) * SONGS_OF_A_KIND;
}

// The first of the winner's four songs
u32 first_song() {
    const u32 TEAMS_THAT_SCORE = ra(0x800BE814u);
    for (u32 number = 0; number < mem_read32(TEAMS_THAT_SCORE); number++)
        if (is_shown_as_winner(number)) return first_song_of_team(number);
    return NO_SONG;
}

// One of the four at random. NO_SONG: nobody has won, or who has won does not sing
u32 choose_song() {
    constexpr u32 NOT_A_SONG = 31, QUARTER = 64;
    const u32 first = first_song();
    if (first == NO_SONG) return NO_SONG;
    const u32 song = first + (random_number() & 0xFF) / QUARTER;
    return song == NOT_A_SONG ? song - 1 : song;
}

// ---------------------------------------------------------------- what is made heard

// They sing in the language chosen on the first screen. The setup's first value, 5, stands for none: then nobody sings
void play_song(u32 song) {
    const u32 LANGUAGE = ra(0x8004A9C4u);
    constexpr const char* FILES[] = {"MPW", "MPW_L1", "MPW_L2"};
    const u32 language = mem_read32(LANGUAGE);
    if (language >= std::size(FILES)) return music::stop();
    music::play(FILES[language], song, music::ONCE);
}

void play_jingle(bool a_player) {
    constexpr u32 FOR_A_PLAYER = 1, FOR_NO_PLAYER = 2;
    music::play("TEAMBUDM", a_player ? FOR_A_PLAYER : FOR_NO_PLAYER, music::ONCE);
}

// ---------------------------------------------------------------- what the rules order

void give_order(u32 what) {
    end_music::what.set(END_MUSIC, (u16)what);
    end_music::turns.set(END_MUSIC, 0);
}

void order_song() {
    const u32 song = choose_song();
    give_order(song == NO_SONG ? end_music::NO_SONG : end_music::SONG);
    end_music::song.set(END_MUSIC, (u16)song);
}

void step_order() {
    constexpr u32 JINGLE_TURNS = 100, SONG_TURNS = 125;   // in the game 200 and 250 vblanks
    const u32 turns = end_music::turns(END_MUSIC) + 1u, what = end_music::what(END_MUSIC);
    end_music::turns.set(END_MUSIC, (u16)turns);
    const bool is_jingle = what == end_music::JINGLE_FOR_PLAYER || what == end_music::JINGLE_FOR_NO_PLAYER;
    const bool is_song = what == end_music::SONG || what == end_music::NO_SONG;
    if (is_jingle && turns > JINGLE_TURNS) order_song();
    else if (is_song && turns > SONG_TURNS) give_order(end_music::SILENCE);
}

}  // namespace

// ---------------------------------------------------------------- for the others (end_music.h)

void end_music_begin(bool a_player) {
    if (ours(OURS_TURN)) {
        give_order(a_player ? end_music::JINGLE_FOR_PLAYER : end_music::JINGLE_FOR_NO_PLAYER);
        return;
    }
    // the game's own turn (TB_OURS=none,teams) plays the song so many vblanks after this one
    const u32 VBLANKS = ra(0x80049080u), MUSIC_BEGAN = ra(0x800BD8D4u);
    mem_write32(MUSIC_BEGAN, mem_read32(VBLANKS));
    play_jingle(a_player);
}

void end_music_step() {
    if (has_ended()) step_order();
}

void end_music_play() {
    static u32 carried_out = 0;                      // the turn that gave the order carried out last, 0 none yet
    if (!has_ended()) {
        carried_out = 0;
        return;
    }
    // By its turn, not by its age: turns that are played again can move the end back to an earlier one
    const u32 given_in = turns_played() - end_music::turns(END_MUSIC);
    if (given_in == carried_out) return;
    carried_out = given_in;
    switch (end_music::what(END_MUSIC)) {
    case end_music::JINGLE_FOR_PLAYER: play_jingle(true); break;
    case end_music::JINGLE_FOR_NO_PLAYER: play_jingle(false); break;
    case end_music::SONG: play_song(end_music::song(END_MUSIC)); break;
    case end_music::SILENCE: music::stop(); break;
    default: break;
    }
}
