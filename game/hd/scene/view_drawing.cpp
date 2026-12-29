// view_drawing.cpp - the rewrite, family OURS_DRAWN: a view of a battle is drawn from what the battle's memory holds, and the
// game's own drawing of it does not run at all.
//
// The world is in the scene (scene.h), which is noted as the view begins (hd_src_view) and drawn where the view's first packet is
// (hd_src_view_opens). The panels, the big word and the table of the results are read from the records in the same way.
// What the port still learns while the game's routines run is not seen with this family on: the counters, the sight, the bars of
// health, the number over a lit ball, the ring round a Gun Frenzy's body and the black bands of an ending. So it is not on for everyone.
#include "view_drawing.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "game/battle/weapons/shots.h"   // call_game, kind_of_thing
#include "game/console/picture_packets.h"
#include "game/hd/ground/hd_world.h"     // hd_src_in_battle_view
#include "game/hud/big_word.h"
#include "game/hud/hud_results.h"
#include "game/recompiled/rec.h"

namespace view_drawing {
namespace {

// The game's sky and backdrop, where a map keeps them: the port draws them for a view that has asked
void ask_for_backdrop(CPU* c) {
    hd_src_ground();
    hd_src_ground_end(c);
    hd_src_sky();
    hd_src_far_end(c);
}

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

void draw(CPU* c, u32 part_of_screen, u32 its_camera, u32 view) {
    const u32 ROUTINE_TAKE_PART_OF_SCREEN = ra(0x800AD054u);   // (view_picture): what is drawn next is cut to it
    view_blocks_only(c);                               // the rules and the sounds ask what is seen
    mouse_aim_view(view);
    begin_scene_packets();
    gpu_frame_has_world();
    ask_for_backdrop(c);
    darken_behind_results(view);
    big_word::go_on(view);
    read_panels(c, its_camera, view);
    shots::call_game(c, ROUTINE_TAKE_PART_OF_SCREEN, part_of_screen);
    put_scene_in_picture();
}

} // namespace view_drawing

// In place of ENG 800A59B8 (a part of the screen, its camera, its view), once the HD look and the HUD have begun the view. False:
// the original look is on, whose drawing is the game's
bool draw_view(CPU* c) {
    const u32 view = c->r[6];
    if (!hd_src_in_battle_view() || !view) return false;
    view_drawing::draw(c, c->r[4], c->r[5], view);
    hd_all_view_end(c);
    return true;
}
