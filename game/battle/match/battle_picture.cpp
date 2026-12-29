// battle_picture.cpp - the picture of a step (ENG 800A2EF0): each view goes on and is drawn, one after the other, what all of them
// share comes with the last, and then the picture waits for its time on the screen. How things look is not known here: the views
// are drawn by game/hd/scene (battle_picture.h).
#include "battle.h"
#include "battle_picture.h"
#include "pictures.h"
#include "game/battle/camera/view_camera.h"
#include "game/battle/camera/view_routines.h"
#include "game/battle/sounds/sound_steps.h"
#include "game/battle/teams/teams.h"

namespace {

// The first view begins on a black picture when it will not be covered: three views leave a quarter of it free
bool is_wiped(u32 view_number) {
    return view_number == 0 && (battle::is_decided_by_rules() || setup::screens(MATCH_SETUP) == setup::THREE_VIEWS);
}

}  // namespace

void battle::make_picture(CPU* c) {
    const u32 views = setup::views(MATCH_SETUP);
    view_blocks::forget_all_views();
    for (u32 number = 0; number < views; number++) {
        const u32 link = view_link_at(number), part = view_link::picture(link), camera = view_link::camera(link), view = view_link::view(link);
        const bool is_last = number + 1 == views;
        const u32 what = pictures::SCREEN_ON | pictures::DRAW | (is_wiped(number) ? pictures::WIPE : 0);
        if (is_last) show_over_views();
        view_ours::go_on(c, part, camera, view, view_ours::IS_DRAWN);
        show_view(c, number, part, camera, view);
        if (is_last) pictures::go_to_next(c, what);
        else pictures::go_to_next_view(what);
    }
    if (is_decided_by_rules()) sounds::mute();
    view_blocks::give_all_views();
}
