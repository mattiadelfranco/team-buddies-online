// battle_picture.cpp - the picture of a step (ENG 800A2EF0): each view goes on and is drawn, one after the other, what all of them
// share comes with the last, and then the picture waits for its time on the screen. How things look is not known here: the views
// are drawn by game/hd/scene (battle_picture.h).
#include "battle.h"
#include "battle_picture.h"
#include "next_frame.h"
#include "game/battle/camera/view_camera.h"
#include "game/battle/camera/view_routines.h"
#include "game/battle/sounds/sound_steps.h"
#include "game/battle/teams/teams.h"

namespace {

// When the views do not cover all of it: three of them leave a quarter free
bool begins_black() { return battle::is_decided_by_rules() || setup::screens(MATCH_SETUP) == setup::THREE_VIEWS; }

// Each picture is on the screen for as long, and that is all there is to the speed of a battle: 24.9 steps a second
void wait_for_its_time() {
    constexpr u32 FRAMES_OF_A_STEP = 2;
    for (u32 frame = 0; frame < FRAMES_OF_A_STEP; frame++) next_frame();
}

}  // namespace

void battle::make_picture(CPU* c) {
    const u32 views = setup::views(MATCH_SETUP);
    view_blocks::forget_all_views();
    for (u32 number = 0; number < views; number++) {
        const u32 link = view_link_at(number), part = view_link::picture(link), camera = view_link::camera(link), view = view_link::view(link);
        const bool is_last = number + 1 == views;
        if (is_last) keep_over_views();
        view_ours::go_on(c, part, camera, view);
        keep_view(c, part, camera, view);
        if (is_last) wait_for_its_time();
        if (number == 0) turn_pictures_over(begins_black());
        draw_kept_view(number);
    }
    draw_kept_over_views();
    if (is_decided_by_rules()) sounds::mute();
    view_blocks::give_all_views();
}
