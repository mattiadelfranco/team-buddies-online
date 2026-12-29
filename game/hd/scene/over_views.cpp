// over_views.cpp - what the views of a battle share: the clock, the map of three or four views, the line that says how to go on after
// the results, and the black lines between the views.
#include "game/battle/match/battle.h"
#include "game/battle/match/battle_picture.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "game/hud/hd_words.h"
#include "game/hud/hud_views.h"
#include "game/renderer/screen.h"

namespace {

const u32 BATTLE_END = ra(0x800C0468u);              // namespace battle_end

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

}  // namespace

void begin_with_dark_screen() { screen::go_dark(); }

void turn_pictures_over(bool begins_black) {
    screen::turn_over();
    if (begins_black) screen::make_black({0, 0, screen::WIDE, screen::HIGH});
}

void keep_over_views() {
    if (battle_end::state(BATTLE_END) & battle_end::OVER) show_way_on();
    else hud_map();
    show_clock();
}

void draw_kept_over_views() {
    hd_words_way_on_reaches_screen();
    const u32 shared = setup::screens(MATCH_SETUP);
    if (shared == setup::FOUR_VIEWS) screen::make_black({screen::WIDE / 2 - 1, 0, 1, screen::HIGH});
    if (shared == setup::TWO_VIEWS || shared == setup::FOUR_VIEWS) screen::make_black({0, screen::HIGH / 2 - 1, screen::WIDE, 1});
}
