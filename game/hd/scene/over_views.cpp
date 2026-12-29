// over_views.cpp - what the views of a battle share: the clock, the map of three or four views, the line that says how to go on after
// the results, and the black lines between the views.
#include "game/battle/match/battle.h"
#include "game/battle/match/battle_picture.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "game/console/picture_packets.h"
#include "game/hud/hd_words.h"
#include "game/hud/hud_views.h"

namespace {

const u32 BATTLE_END = ra(0x800C0468u);              // namespace battle_end
const u32 SCREEN = ra(0x8004905Cu);                  // namespace screen_box

void show_clock() {
    constexpr s32 STEPS_A_SECOND = 25;
    const s16 left = setup::steps_left(MATCH_SETUP);
    if (battle::is_decided_by_rules() || left < 0) return;
    hud_clock(left / STEPS_A_SECOND);
}

// The results stay a while. Then a line that comes and goes says which button leaves them
void show_way_on() {
    constexpr u32 FIRST_TURN = 176, HALF_A_BLINK = 8;
    const u32 turns = battle_end::turns(BATTLE_END);
    if (setup::has(MATCH_SETUP, battle_trait::IS_MISSION)) return;
    if (turns >= FIRST_TURN && turns & HALF_A_BLINK) hd_words_way_on();
}

// Everything drawn before this in a list is over what comes after it: the last to be put there is drawn first
void draw_black_line(s32 x, s32 y, s32 wide, s32 high) {
    constexpr u32 BLACK_BOX = 0x60000000;
    draw_in_front({BLACK_BOX, (u32)y << 16 | (u32)x, (u32)high << 16 | (u32)wide});
}

void draw_lines_between_views() {
    const u32 shared = setup::screens(MATCH_SETUP);
    const s32 wide = screen_box::wide(SCREEN), high = screen_box::high(SCREEN);
    if (shared == setup::FOUR_VIEWS) draw_black_line(wide / 2 - 1, 0, 1, high);
    if (shared == setup::TWO_VIEWS || shared == setup::FOUR_VIEWS) draw_black_line(0, high / 2 - 1, wide, 1);
}

// The view drawn before them had only its own part of the screen (view_drawing.cpp). ENG 800AD334
void take_whole_screen() {
    const u32 the_picture = mem_read32(PICTURE);
    const s32 left = picture::drawn_x(the_picture), top = picture::drawn_y(the_picture);
    draw_in_front(only_drawn_in(left, top, screen_box::wide(SCREEN), screen_box::high(SCREEN), left, top).commands);
}

}  // namespace

void show_over_views() {
    if (battle_end::state(BATTLE_END) & battle_end::OVER) show_way_on();
    else hud_map();
    show_clock();
    draw_lines_between_views();
    take_whole_screen();
}
