// battle_views.cpp - the views of a battle that wait for the screen (battle_views.h).
//
// The game's loop builds the lists of a picture while the ones before are being sent, and sends them later. The port reads what a view
// shows from the battle's memory at the time the game would have drawn it, and draws it when its list is sent: right after the packet
// that gives the view its part of the screen, below what else is in the list (the pause menu, the dark behind the results).
#include "battle_views.h"
#include "scene.h"
#include "scene_numbers.h"
#include "scene_things.h"
#include "tree_shades.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "game/console/picture_packets.h"
#include "game/hd/buddies/hd_buddy.h"
#include "game/hd/ground/hd_world.h"
#include "game/hd/models/hd_card.h"
#include "game/hud/hd_words.h"
#include "game/hud/hud_views.h"
#include "game/menus/loading_screen.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <memory>
#include <optional>
#include <vector>

namespace {

struct Waiting {
    u32 picture;                          // the one its list belongs to: there are two, and the game fills them in turn
    u32 packet;                           // the view's first; until it is known, where the view's packets go from
    int hud;                              // the number of what the HUD shows of it (hud_view_now)
    std::optional<HdView> world;          // none: nothing draws the world (TB_RENDERER=software)
    int lists_waited = 0;
};
std::vector<Waiting> s_waiting;
std::deque<SceneCamera> s_last_cameras;   // of the views before, the newest at the end

// Every view of a frame has a list of its own, and they come in the same order in each frame
std::optional<SceneCamera> camera_a_frame_before(const SceneCamera& camera) {
    constexpr double ANOTHER_PLACE = 1500;     // the game's units: no camera moves so far in a frame
    const size_t views = std::max<size_t>(1, setup::views(MATCH_SETUP));
    if (s_last_cameras.size() < views) return std::nullopt;
    const SceneCamera& before = s_last_cameras[s_last_cameras.size() - views];
    const HdWorldPlace now = hd_eye_of(camera), then = hd_eye_of(before);
    if (std::hypot(now.x - then.x, now.y - then.y, now.z - then.z) >= ANOTHER_PLACE) return std::nullopt;
    return before;
}

void remember(const SceneCamera& camera) {
    constexpr size_t MOST_VIEWS = 16;
    s_last_cameras.push_back(camera);
    if (s_last_cameras.size() > MOST_VIEWS) s_last_cameras.pop_front();
}

HdView world_of(u32 part_of_screen, u32 view) {
    const scene::Scene scene = scene::of_view(part_of_screen, view);
    HdView world;
    static_cast<SceneCamera&>(world) = scene.camera;
    world.before = camera_a_frame_before(scene.camera);
    remember(scene.camera);
    world.ground = hd_squares_of(scene);
    hd_back_note(part_of_screen, world);
    const auto things = std::make_shared<scene::Drawing>(scene.camera);
    scene::add_things(scene, *things);
    world.things = things;
    hd_words_over_things(scene::numbers_over_things(scene));
    for (const scene::Thing& one : scene.things)
        if (one.kind == KIND_SCENERY) note_tree(one.at);
    return world;
}

u32 next_packet() { return picture::next_packet(mem_read32(PICTURE)) & RAM_MASK; }

// The game fills a picture from its start again: the views that were in it and were never sent are written over
void forget_overwritten(u32 picture, u32 packet) {
    const auto of_that_picture = [&](const Waiting& one) { return one.picture == picture; };
    const bool starts_again = std::any_of(s_waiting.begin(), s_waiting.end(), [&](const Waiting& one) { return of_that_picture(one) && one.packet >= packet; });
    if (starts_again) s_waiting.erase(std::remove_if(s_waiting.begin(), s_waiting.end(), of_that_picture), s_waiting.end());
}

void draw_world(HdView& world) {
    const u32 GROUND = ra(0x800BB3F4u);    // -> the tile table
    const u32 VERTICES = ra(0x800BB3E4u);  // -> the ground's vertices
    if (HdCard::on()) {
        hd_buddy_ahead();                  // HD graphics turned on since the start
        g_hd_land_made = [](size_t points, size_t corners) { g_renderer->hd_ahead(points, corners); };
    }
    if (hd_ground_ready(mem_read32(GROUND), mem_read32(VERTICES))) paint_tree_shades();
    else world.ground = nullptr;
    gpu_hd_view(world);
}

} // namespace

void keep_battle_view(u32 part_of_screen, u32 its_camera, u32 view) {
    const u32 picture = mem_read32(PICTURE), packet = next_packet();
    forget_overwritten(picture, packet);
    Waiting one{picture, packet, 0, std::nullopt};
    if (hd_on()) one.world = world_of(part_of_screen, view);
    hud_read_view(part_of_screen, its_camera, view);   // with the numbers over the things of this world
    one.hud = hud_view_now();
    s_waiting.push_back(std::move(one));
}

void battle_view_begins_here() { s_waiting.back().packet = next_packet(); }

void draw_view_begun_by(u32 packet) {
    const auto found = std::find_if(s_waiting.begin(), s_waiting.end(), [&](const Waiting& one) { return one.packet == packet; });
    if (found == s_waiting.end()) return;
    Waiting one = std::move(*found);
    s_waiting.erase(found);
    if (g_gpu_skip_draw) return;
    const TimingScope timing(TIME_LIST);
    loading_screen_world_drawn();
    hud_view_reaches_screen(one.hud);
    if (one.world) draw_world(*one.world);
}

// What was not in this list is in the next one, made meanwhile in the other picture, or was never sent
void battle_views_list_ends() {
    constexpr int LONGEST_WAIT = 8;   // lists: those of two pictures of four views
    s_waiting.erase(std::remove_if(s_waiting.begin(), s_waiting.end(), [](Waiting& one) { return ++one.lists_waited > LONGEST_WAIT; }), s_waiting.end());
    hud_view_list_end();
}
