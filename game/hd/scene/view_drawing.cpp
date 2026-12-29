// view_drawing.cpp - the rewrite: a view of a battle is drawn from what the battle's memory holds, in place of ENG 800A59B8.
//
// What the view shows, the world and the HUD, is read here and drawn when the view's list goes to the graphics chip (battle_views.h).
// What stays in that list is the packet that gives the view its part of the screen and the dark behind the results.
// It does the same whatever draws the picture, or nothing does (TB_RENDERER=software): online the memory is one.
#include "battle_views.h"
#include "game/battle/camera/view_camera.h"
#include "game/battle/input/input_routines.h"
#include "game/battle/match/battle_picture.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "game/battle/weapons/shots.h"   // kind_of_thing
#include "game/console/picture_packets.h"
#include "game/hud/big_word.h"
#include "game/hud/hud_results.h"
#include "game/hud/hud_views.h"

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

// What is drawn after this is cut to what the view shows, and its places are counted from the view's corner. ENG 800AD054
void take_part_of_screen(u32 part_of_screen) {
    if (view_picture::flags(part_of_screen) & view_picture::OFF_SCREEN) return;
    const u32 the_picture = mem_read32(PICTURE);
    const s32 picture_x = picture::drawn_x(the_picture), picture_y = picture::drawn_y(the_picture);
    draw_before_scene(only_drawn_in(picture_x + view_picture::shown_left(part_of_screen), picture_y + view_picture::shown_top(part_of_screen),
                                    view_picture::shown_wide(part_of_screen), view_picture::shown_high(part_of_screen),
                                    picture_x + view_picture::left(part_of_screen), picture_y + view_picture::top(part_of_screen)).commands);
}

} // namespace

void show_view(CPU* c, u32 number, u32 part_of_screen, u32 its_camera, u32 view) {
    const OfOnlineView packets(number);
    keep_battle_view(part_of_screen, its_camera, view);
    view_ours::find_what_is_seen(view);
    mouse_aim_view(view);
    begin_scene_packets();
    gpu_frame_has_world();
    darken_behind_results(view);
    big_word::go_on(view);
    read_panels(c, its_camera, view);
    battle_view_begins_here();
    take_part_of_screen(part_of_screen);
    put_scene_in_picture();
}
