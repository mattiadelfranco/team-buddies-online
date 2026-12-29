// big_word.cpp - READY, GO, YOU WIN and the like, which come up over a player's part of the screen.
//
// READY and then GO stand there for a number of pictures each. The word of an ending stays; in a battle it goes up, after a
// while, to make room for the table of the results (hud_results.cpp). Which word a view has and for how long is a part of
// its record; hd_words.cpp draws it. In place of ENG 800A5EA4, which did all of it and drew the game's own pictures.
#include "big_word.h"
#include "game/battle/memory/game_records.h"
#include "hud_results.h"
#include "hud_routines.h"
#include "game/recompiled/rec.h"
#include "game/battle/teams/teams.h"
#include <algorithm>

namespace big_word {
namespace {

const u32 ROUTINE_FIND_PICTURE = ra(0x8004126Cu);    // (its name, 1: it may be lacking) -> it
const u32 PICTURES = ra(0x800C0424u);                // -> each of them, in the order of the names
const u32 MATCH_STATE = ra(0x800C0480u);

const u32 NAMES[] = {ra(0x8005418Cu), ra(0x80054194u), ra(0x80054198u), ra(0x800541A4u),
                     ra(0x800541ACu), ra(0x800541B4u), ra(0x800541C0u), ra(0x800541C8u)};

// Two pictures that no word has stand between GO and YOU WIN
u32 picture_of(Word word) {
    const u32 place = word <= GO ? word - READY : word;
    return mem_read32(PICTURES + place * 4);
}

Word word_of(u32 a_view) { return (Word)view::word(a_view); }

bool is_paused() {
    constexpr u32 PAUSED = 2;
    return mem_read32(MATCH_STATE) == PAUSED;
}

void show_picture(Word word, u32 a_view) {
    view::word_picture.set(a_view, word == NONE ? 0 : picture_of(word));
    view::second_word_picture.set(a_view, 0);
}

// READY and GO stay for so many pictures
void start_count(u32 a_view) {
    constexpr s8 PICTURES_IT_STAYS = 25;
    if (!view::word_steps(a_view)) view::word_steps.set(a_view, PICTURES_IT_STAYS);
}

// The words of an ending count up for as long as they are there
void count_up(u32 a_view) {
    constexpr s8 MOST = 127;
    const s8 steps = view::word_steps(a_view);
    if (steps < MOST) view::word_steps.set(a_view, steps + 1);
}

void count_down(u32 a_view) {
    const s8 steps = view::word_steps(a_view);
    if (!steps) return;
    view::word_steps.set(a_view, steps - 1);
    if (steps > 1) return;
    const Word word = word_of(a_view);
    show_picture(NONE, a_view);
    if (!is_of_an_ending(word)) view::word.set(a_view, word == READY ? GO : NONE);
}

// The table of a battle's results comes under the word; a mission has none
bool has_table() { return !setup::has(MATCH_SETUP, battle_trait::IS_MISSION); }

// A Death Match without awards has nothing below its middle to make room for
bool makes_room(u32 a_view) {
    if (!has_table()) return false;
    return !setup::has(MATCH_SETUP, battle_trait::SHOWS_COUNTERS) ||
           team_count::awards(counts_of(view::player(a_view)), 0) != team_count::NO_AWARD;
}

}  // namespace

void find_pictures(CPU* c) {
    constexpr u32 IT_IS_THERE = 0;
    u32 to = PICTURES;
    for (const u32 name : NAMES) {
        mem_write32(to, call_game(c, ROUTINE_FIND_PICTURE, name, IT_IS_THERE));
        to += 4;
    }
}

void say(Word word, u32 a_view) {
    view::word.set(a_view, (u8)word);
    if (is_of_an_ending(word)) view::word_steps.set(a_view, 0);
    go_on(a_view);
}

void go_on(u32 a_view) {
    const Word word = word_of(a_view);
    show_picture(word, a_view);
    if (word == READY || word == GO) start_count(a_view);
    if (is_paused()) return;
    if (is_of_an_ending(word) && has_table()) count_up(a_view);
    else count_down(a_view);
}

Place place_of(u32 a_view, u32 its_picture) {
    constexpr int STARTS = 75, STEPS = 8;                 // of view::word_steps: it begins to go up, and how long that takes
    const int screen = with_free_line(view_picture::high(its_picture));
    const int high = named_picture::high(picture_of(word_of(a_view))), steps = view::word_steps(a_view);
    int top = (screen - high) / 2;
    if (is_of_an_ending(word_of(a_view)) && steps >= STARTS && makes_room(a_view)) {
        const int top_above = (screen / 2 - high) / 2, gone = std::min(steps - STARTS, STEPS);
        top = (top_above * gone + top * (STEPS - gone)) / STEPS;
    }
    return {top + high / 2, high};
}

}  // namespace big_word

// ENG 800A5EA4 (view::word, 0: the one it has; a view): the port draws the word itself (hd_words.cpp)
void view_big_word(CPU* c) {
    using namespace big_word;
    constexpr u32 FIND_PICTURES = 1;                      // in the place of a word, and no view
    const u32 word = c->r[4], a_view = c->r[5];
    if (word == FIND_PICTURES) find_pictures(c);
    else if (word) say((Word)word, a_view);
    else {
        darken_behind_results(a_view);
        go_on(a_view);
    }
}
