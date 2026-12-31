// view_drawing.cpp - a view of a battle is drawn from what the battle's memory holds, in place of ENG 800A59B8.
//
// What the view shows, the world and the HUD, is read first and drawn later (battle_views.h).
// It does the same whatever draws the picture, or nothing does (TB_RENDERER=software): online the memory is one.
#include "battle_views.h"
#include "drawn_distance.h"
#include "game/battle/camera/view_camera.h"
#include "game/battle/camera/view_distance.h"
#include "game/battle/input/input_routines.h"
#include "game/battle/match/battle_picture.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "game/battle/weapons/shots.h"   // kind_of_thing
#include "game/hd/ground/hd_world.h"
#include "game/hud/big_word.h"
#include "game/hud/hud_views.h"
#include <cmath>

namespace {

// It looks at something its unit has no say in, and nothing is written over what it shows
bool camera_is_on_its_own(u32 its_camera) {
    const u32 mode = camera::mode(its_camera);
    return mode == camera::LOOKS_AT_PLACE || mode == camera::LOOKS_AT_FACE;
}

bool points_are_shown() {
    const u32 SCRIPT_SHOWS_POINTS = ra(0x801197F6u);   // u16, from the level's script (mode_ending_time)
    return setup::all_points(MATCH_SETUP) || mem_read16(SCRIPT_SHOWS_POINTS);
}

bool zones_are_shown() {
    constexpr u16 MAPS_WITH_SIGNS[] = {1, 7, 19};      // missions whose signs stand where the zones' do
    for (const u16 map : MAPS_WITH_SIGNS)
        if (setup::map(MATCH_SETUP) == map) return true;
    return type_if_held_zones(setup::battle_type.at(MATCH_SETUP)) == setup::DOMINATION;
}

void read_panels(CPU* c, u32 its_camera, u32 view) {
    constexpr u32 MOST_VIEWS_WITH_RADAR = 2;           // three or four have a map together
    constexpr u32 ROUND = 1;                           // of the camera's angles, the one round the upright axis
    const u32 followed = view::unit(view);
    const bool over_the_picture = !camera_is_on_its_own(its_camera);
    if (over_the_picture && setup::views(MATCH_SETUP) <= MOST_VIEWS_WITH_RADAR) hud_radar(view, camera::angles(its_camera, ROUND));
    if (zones_are_shown()) {
        if (setup::screens(MATCH_SETUP) == setup::ONE_VIEW) hud_zones();
        else hud_zones_of_view(view);
    }
    if (over_the_picture && points_are_shown() && followed && shots::kind_of_thing(c, followed) == KIND_UNIT)
        hud_scores(unit::team(followed));
}

} // namespace

void look_at_new_ground() {
    if (hd_on()) look_at_ground();
}

void keep_view(CPU* c, u32 part_of_screen, u32 its_camera, u32 view) {
    drawn_distance::go_on(its_camera);
    {
        const view_ours::SeenFromBehind as_drawn((s32)std::lround(drawn_distance::behind(its_camera)));
        keep_battle_view(part_of_screen, its_camera, view);
        mouse_aim_view(view);              // the mouse points at what is drawn
    }
    view_ours::find_what_is_seen(view);
    big_word::go_on(view);
    read_panels(c, its_camera, view);
}

void draw_kept_view(u32 number) {
    if (online_shows_view(number)) draw_kept_battle_view();
}
