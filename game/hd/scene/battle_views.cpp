// battle_views.cpp - see battle_views.h. What a view shows is read as soon as the step is over, and drawn when the picture before it has
// been on the screen for its time: only then the other picture, which was there until now, is free.
#include "battle_views.h"
#include "scene.h"
#include "scene_numbers.h"
#include "scene_things.h"
#include "tree_shades.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "game/hd/buddies/hd_buddy.h"
#include "game/hd/ground/hd_world.h"
#include "game/hd/models/hd_card.h"
#include "game/hd/models/hd_scene.h"
#include "game/hud/hd_words.h"
#include "game/hud/hud_results.h"
#include "game/hud/hud_views.h"
#include "game/menus/loading_screen.h"
#include "game/renderer/screen.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <memory>
#include <optional>
#include <vector>

namespace {

struct Kept {
    int hud;                                  // the number of what the HUD shows of it (hud_view_now)
    std::optional<HdView> world;              // none: nothing draws the world (TB_RENDERER=software)
    screen::Part seen;                        // the part of the picture that shows it,
    int left, top;                            // and where its places are counted from
    u8 darkness;                              // laid over the world, behind the results of the battle; 0 none
};
std::optional<Kept> s_kept;                   // none: nothing of the view is on the screen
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

screen::Part part_that_shows(u32 part_of_screen) {
    return {view_picture::shown_left(part_of_screen), view_picture::shown_top(part_of_screen), view_picture::shown_wide(part_of_screen),
            view_picture::shown_high(part_of_screen)};
}

// ---------------------------------------------------------------- the world, from the farthest to the nearest

class WorldDrawing {
public:
    WorldDrawing(const HdView& world, const GpuDrawState& state, float left, float top)
        : world_(world), state_(state), left_(left), top_(top), has_depth_(g_renderer->hd_view()) {}

    void draw() {
        draw_what_lies_beyond(world_, state_);
        if (world_.ground) draw_ground_and_what_lies_on_it();
        world_.things->show(left_, top_, state_);
    }

private:
    void draw_ground_and_what_lies_on_it() {
        const SceneCamera* const before = world_.before ? &*world_.before : nullptr;
        const HdSquares& squares = *world_.ground;
        draw_ground({0, squares.pads}, DEEP_GROUND);
        world_.things->show_under_pads(before, left_, top_, state_);
        // A pad lies over what an explosion leaves on the ground, and a hill before it hides it
        draw_ground({squares.pads, squares.all.size()}, DEEP_ON_GROUND);
        world_.things->show_on_ground(before, left_, top_, state_);
        if (world_.backdrop && !world_.own_sky) draw_bushes_below_rim();
    }

    void draw_ground(HdStretch stretch, int thing) {
        if (stretch.from == stretch.until) return;
        GpuDrawState state = solid(thing);
        state.hd_net = hd_net_at();
        hd_squares_draw(*world_.ground, stretch, [&](const HdWorldPlace& place) { return hd_seen_by(world_, place); }, left_, top_, state);
        if (g_interp_on) interp_rec_squares(stretch, left_, top_, state);
    }

    void draw_what_lies_beyond(const HdView& what, const GpuDrawState& state) {
        hd_back_draw(what, left_, top_, state);
        hd_scene_draw(what, left_, top_, state);
        if (g_interp_on) interp_rec_back(what, left_, top_, state);
    }

    void draw_bushes_below_rim() {
        constexpr int BUSHES = 4;                      // their number among the things (DEEP_GROUND ...)
        HdView strip = world_;
        strip.strip = true;
        draw_what_lies_beyond(strip, solid(BUSHES));
    }

    GpuDrawState solid(int thing) const {              // it hides what is farther away
        GpuDrawState state = state_;
        if (has_depth_) { state.hd_deep = DEEP_SOLID; state.hd_thing = thing; }
        return state;
    }

    const HdView& world_;
    const GpuDrawState state_;
    const float left_, top_;                           // the view's corner in the renderer's memory
    const bool has_depth_;
};

void draw_world(HdView& world, const GpuDrawState& state, float left, float top) {
    const u32 GROUND = ra(0x800BB3F4u);    // -> the tile table
    const u32 VERTICES = ra(0x800BB3E4u);  // -> the ground's vertices
    if (HdCard::on()) {
        hd_buddy_ahead();                  // HD graphics turned on since the start
        g_hd_land_made = [](size_t points, size_t corners) { g_renderer->hd_ahead(points, corners); };
    }
    if (hd_ground_ready(mem_read32(GROUND), mem_read32(VERTICES))) paint_tree_shades();
    else world.ground = nullptr;
    WorldDrawing(world, state, left, top).draw();
}

} // namespace

void keep_battle_view(u32 part_of_screen, u32 its_camera, u32 view) {
    Kept kept = {};
    if (hd_on()) kept.world = world_of(part_of_screen, view);
    hud_read_view(part_of_screen, its_camera, view);   // with the numbers over the things of this world
    kept.hud = hud_view_now();
    kept.seen = part_that_shows(part_of_screen);
    kept.left = view_picture::left(part_of_screen);
    kept.top = view_picture::top(part_of_screen);
    kept.darkness = darkness_behind_results(view);
    s_kept.reset();
    if (!(view_picture::flags(part_of_screen) & view_picture::OFF_SCREEN)) s_kept = std::move(kept);
}

void draw_kept_battle_view() {
    if (!s_kept) return;
    const TimingScope timing(TIME_LIST);
    loading_screen_world_drawn();
    hud_view_reaches_screen(s_kept->hud);
    if (s_kept->world) draw_world(*s_kept->world, screen::only_in(s_kept->seen), (float)s_kept->left, (float)(screen::top() + s_kept->top));
    if (s_kept->darkness) screen::darken(s_kept->seen, s_kept->darkness);
    s_kept.reset();
}
