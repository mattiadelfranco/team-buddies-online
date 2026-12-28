// hud_results.cpp - the table of a battle's results, read from the game's records.
//
// Under YOU WIN, YOU LOSE or DRAW the game writes a table (ENG 800A5EA4, its second half): after a Death Match the awards of
// the player's team, else the points of every team, and below the Buddies that the player's team has killed of each. What
// stands here is what that routine decides, for as many teams as the battle has; hd_words.cpp draws it. The shade behind it is the
// console's own drawing, a part of the scene.
#include "hud_results.h"
#include "big_word.h"
#include "game/battle/memory/game_records.h"
#include "game/console/picture_packets.h"
#include "game/recompiled/rec.h"
#include "game/battle/teams/teams.h"
#include <algorithm>

namespace {

const u32 DRAW_BUFFER = ra(0x80042F50u);             // -> the one of the two that is drawn in now,
const u32 SECOND_BUFFER = ra(0x80049088u);           // and the second of them
const u32 GAME_TEXTS = ra(0x80046B14u);              // -> the game's words, the address of each
const u32 TEAM_COLOURS = ra(0x800BCAA8u);            // a word for each colour
const u32 BATTLE_END = ra(0x800C0468u);              // namespace battle_end

// The words of the table, by their place among the game's
constexpr u32 TEXT_KILLS = 11, TEXT_POINTS = 12, TEXT_FIRST_AWARD = 14;
u32 game_text(u32 number) { return mem_read32(mem_read32(GAME_TEXTS) + 4 * number); }

// ---------------------------------------------------------------- where things go

// How the columns of the teams lie: the middle of them, from the middle of the picture, and from one to the next
struct Columns {
    int middle, apart;
};

// The game's own places suit six teams; more of them stand closer together
Columns columns_of(int teams) {
    constexpr Columns WIDE{0, 64}, SPLIT{64, 32};    // SPLIT: half as wide, and the words at the left need their room
    constexpr int WIDE_ROOM = 400, SPLIT_ROOM = 160; // from the first column to the last
    const bool split = setup::players(MATCH_SETUP) > 2;
    const Columns as_in_game = split ? SPLIT : WIDE;
    const int gaps = std::max(1, teams - 1);
    return {as_in_game.middle, std::min(as_in_game.apart, (split ? SPLIT_ROOM : WIDE_ROOM) / gaps)};
}

int column_x(const Columns& columns, int wide, int teams, int number) {
    return wide / 2 + columns.middle + (2 * number - teams + 1) * columns.apart / 2;
}

// ---------------------------------------------------------------- the rows

u32 colour_of(u32 number) { return mem_read32(TEAM_COLOURS + 4 * team::colour(team_at(number))) >> 1 & 0x7F7F7F; }

// The points of the only winner flash: white in every other picture
bool flashes(u32 number) {
    constexpr u32 ONE_WINNER = 1;
    return (battle_end::state(BATTLE_END) & battle_end::WINNERS) == ONE_WINNER && battle_end::winner(BATTLE_END) == (int)number &&
           mem_read32(DRAW_BUFFER) == SECOND_BUFFER;
}

// A row with a number for each team; its words stand two pixels higher than the numbers
template <class Number> void add_row(ResultsTable& table, u32 words, int wide, int y, Number number_of) {
    constexpr int WORDS_UP = 2;
    table.texts.push_back({game_text(words), wide / 16, y - WORDS_UP});
    const int teams = setup::teams(MATCH_SETUP);
    const Columns columns = columns_of(teams);
    for (int number = 0; number < teams; number++) {
        ResultsNumber shown = number_of((u32)number);
        shown.x = column_x(columns, wide, teams, number);
        shown.y = y;
        table.numbers.push_back(shown);
    }
}

void add_awards(ResultsTable& table, u32 counts, int wide) {
    constexpr int FIRST_ROW = 140, ROW = 28, LEFT_OF_MIDDLE = 150;    // rows in 256ths of the height
    for (u32 place = 0; place < team_count::AWARD_PLACES; place++) {
        const u16 award = team_count::awards(counts, place);
        if (award == team_count::NO_AWARD) continue;
        table.texts.push_back({game_text(TEXT_FIRST_AWARD + award), wide / 2 - LEFT_OF_MIDDLE, (FIRST_ROW + ROW * (int)place) * table.high / 256});
    }
}

void add_points(ResultsTable& table, int wide) {
    constexpr u32 WHITE = 0xFFFFFF;
    add_row(table, TEXT_POINTS, wide, 35 * table.high / 64, [](u32 number) {
        return ResultsNumber{(int)team::points(team_at(number)), 0, 0, flashes(number) ? WHITE : colour_of(number)};
    });
}

// Close under the big word when awards follow it, else further down, below the points
void add_kills(ResultsTable& table, u32 by, bool above_awards, int wide) {
    const int y = above_awards ? 25 * table.high / 64 : 95 * table.high / 128;
    add_row(table, TEXT_KILLS, wide, y, [by](u32 victim) {
        return ResultsNumber{(int)team_count::kills(counts_of(by), victim), 0, 0, colour_of(victim)};
    });
}

constexpr int BEGINS = 83;                           // of view::word_steps
// It comes up out of the dark
u32 brightness_at(int steps) {
    constexpr int ALL_THERE = 99, ALL = 0x7F;
    return steps < ALL_THERE ? (u32)(steps - BEGINS) * 8 : ALL;
}

}  // namespace

// A shared screen has a line of pixels free between its parts, which the part's record leaves out and its places count in
int with_free_line(int size) { return size + (size & 1); }

bool results_are_shown(u32 a_view) {
    return big_word::is_of_an_ending(view::word(a_view)) && !setup::has(MATCH_SETUP, battle_trait::IS_MISSION) &&
           view::word_steps(a_view) >= BEGINS;
}

void darken_behind_results(u32 a_view) {
    if (!results_are_shown(a_view)) return;
    constexpr u32 TAKEN_FROM_WHAT_IS_THERE = 0xE1000240, RECTANGLE_SEE_THROUGH = 0x62000000, AT_THE_CORNER = 0;
    const u32 WIDE = 0x1F8003F4u, HIGH = 0x1F8003F6u;    // of the view, a pixel more than is seen of it
    const u32 shade = brightness_at(view::word_steps(a_view)) * 0x010101, size = (mem_read16(HIGH) + 1u) << 16 | (mem_read16(WIDE) + 1u);
    draw_over_scene({TAKEN_FROM_WHAT_IS_THERE, RECTANGLE_SEE_THROUGH | shade, AT_THE_CORNER, size});
}

ResultsTable results_table_of(u32 a_view, u32 its_picture) {
    ResultsTable table;
    const u32 player = view::player(a_view), counts = counts_of(player);
    const int wide = with_free_line(view_picture::wide(its_picture));
    table.high = with_free_line(view_picture::high(its_picture));
    table.brightness = brightness_at(view::word_steps(a_view));
    const bool awards = setup::has(MATCH_SETUP, battle_trait::SHOWS_COUNTERS);
    if (awards) add_awards(table, counts, wide);
    else add_points(table, wide);
    add_kills(table, player, awards && team_count::awards(counts, 0) != team_count::NO_AWARD, wide);
    return table;
}
