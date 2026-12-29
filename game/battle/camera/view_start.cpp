// view_start.cpp - the rewrite, family OURS_VIEW: the views and cameras before a battle, how each player gets theirs as it
// begins, each camera as its player has chosen it, and how far a player has turned one away from the unit (camera::LOOKS_ABOUT).
#include "game/battle/teams/teams.h"
#include "game/battle/maths/calculations.h"
#include "view_camera.h"
#include "view_frame.h"

namespace view_ours {
namespace {

const u32 OPTIONS = ra(0x8004A9C4u);              // namespace options
const u32 CAMERAS_TAKEN = ra(0x800C0420u);        // u8: how many of the cameras have a view
u32 camera_at(u32 number) { return (g_six ? 0x8000AC00u : ra(0x800C0240u)) + number * camera::SIZE; }
u32 view_count() { return g_six ? 6 : 4; }

const u32 ROUTINE_CLEAR_PANEL = ra(0x80093BD4u);  // (one of the game's own panels of a view)
const u32 ROUTINE_SET_PANEL_KIND = ra(0x80093D98u);   // (a panel, what it shows)
const u32 ROUTINE_CLEAR_TEAM_PANEL = ra(0x8007B910u); // (the panel of another kind)

const u32 ROUTINE_FILL_TEAM_PANEL = ra(0x8007B93Cu);  // (it, its view, 0)
constexpr u32 PANEL_KINDS[view::PANEL_COUNT] = {1, 0, 3, 4};

void clear_view(CPU* c, u32 a_view) {
    for (u32 i = 0; i < view::PANEL_COUNT; i++) {
        const u32 panel = a_view + view::PANELS + i * view::PANEL_BYTES;
        call_game(c, ROUTINE_CLEAR_PANEL, panel);
        call_game(c, ROUTINE_SET_PANEL_KIND, panel, PANEL_KINDS[i]);
    }
    call_game(c, ROUTINE_CLEAR_TEAM_PANEL, a_view + view::TEAM_PANEL);
    view::unit.set(a_view, 0);
    view::camera.set(a_view, 0);
    view::picture.set(a_view, 0);
    view::word.set(a_view, 0);
    view::word_steps.set(a_view, 0);
    view::word_picture.set(a_view, 0);
    view::second_word_picture.set(a_view, 0);
}

// ---------------------------------------------------------------- the parts of the screen, one for each view
const u32 PARTS_TAKEN = ra(0x800C05D0u);          // u8: how many of them have a view
u32 part_count() { return view_count() + 1; }     // the last is never taken
u32 part_at(u32 number) { return (g_six ? 0x8000AF00u : ra(0x800C051Cu)) + number * view_picture::SIZE; }

const u32 VIEWS_TAKEN = ra(0x800BD148u);          // u16: how many views have a player
const u32 ROUTINE_STEP_VIEW = ra(0x800A5898u), ROUTINE_DRAW_VIEW = ra(0x800A59B8u);

// ---------------------------------------------------------------- the buttons
const u32 LAYOUTS = ra(0x80048F68u);              // the ready-made ones, a view::buttons each
const u32 OWN_LAYOUTS = ra(0x80048FBCu);          // and one for each player, made here of the buttons they chose
const u32 CHOSEN_BUTTONS = ra(0x8004CF24u);       // for each player the number of a button of the pad, a u8 for each thing to do
constexpr u32 LAYOUT_BYTES = 28, READY_MADE = 3, CHOICES = 8;

// The options of a player; those of players 5 and 6 are elsewhere, which is the port's (six.cpp)
u32 options_of(u32 player) { return OPTIONS + (g_six ? six_options(player) : 0); }

// What each of the game's own buttons is for is a choice of the player, but for one that is always the same
u32 own_layout(u32 player) {
    constexpr s32 FIXED = -1, FIXED_BUTTON = 1;
    struct Button { u32 place; s32 choice; };
    constexpr Button MADE_OF[] = {{0, 0}, {1, 1}, {2, 1}, {3, 2}, {4, FIXED}, {5, 3}, {6, 4}, {7, 5}, {8, 6}, {9, 0}, {10, 7}, {11, 7}, {12, 7}};
    const u32 layout = OWN_LAYOUTS + player * LAYOUT_BYTES, chosen = CHOSEN_BUTTONS + player * CHOICES;
    for (const Button& one : MADE_OF)
        mem_write16(layout + one.place * 2, (u16)(one.choice == FIXED ? FIXED_BUTTON : 1u << (mem_read8(chosen + (u32)one.choice) & 31)));
    return layout;
}

u32 buttons_of(u32 player) {
    const u32 layout = options::buttons(options_of(player), player);
    return (s32)layout < (s32)READY_MADE ? LAYOUTS + layout * LAYOUT_BYTES : own_layout(player);
}

// The camera is over the middle of the map, as long as there is no unit to follow, and each looks another way
void begin_camera(u32 one, u32 number) {
    constexpr s16 A_QUARTER = 1024;
    shots::write_vector(one + camera::POSITION, {0, 0, 0});
    camera::angles_by_words.set(one, 0, 0);
    camera::angles_by_words.set(one, 1, 0);
    camera::angles.set(one, 1, (s16)(number * A_QUARTER));
    set_mode(one, camera::FROM_AFAR);
}

// The next part of the screen, and the next camera, that has no view yet
u32 take_part_of_screen() {
    const u32 taken = mem_read8(PARTS_TAKEN);
    mem_write8(PARTS_TAKEN, (u8)(taken + 1));
    return part_at(taken);
}

u32 take_camera() {
    const u32 taken = mem_read8(CAMERAS_TAKEN);
    mem_write8(CAMERAS_TAKEN, (u8)(taken + 1));
    return camera_at(taken);
}

} // namespace

void clear_parts_of_screen() {
    mem_write8(PARTS_TAKEN, 0);
    for (u32 at = part_at(0); at < part_at(part_count()); at += 4) mem_write32(at, 0);
}

// The original meant to make every view ready here, but its loop never goes on to the
// next: it does the first over and over, which is left with the number of the last. give_views then makes ready each that plays
void begin_first_view(CPU* c) {
    const u32 first = view_at(0);
    view::player.set(first, (u16)(view_count() - 1));
    for (u32 i = 0; i < view::PANEL_COUNT; i++)
        call_game(c, ROUTINE_SET_PANEL_KIND, first + view::PANELS + i * view::PANEL_BYTES, PANEL_KINDS[i]);
    call_game(c, ROUTINE_FILL_TEAM_PANEL, first + view::TEAM_PANEL, first, 0);
    mem_write16(VIEWS_TAKEN, 0);
}

// Each team that has a part of the screen gets it, with a view and a camera
void give_views(CPU* c) {
    for (u32 number = 0; number < setup::views(MATCH_SETUP); number++) {
        const u32 link = view_link_at(number), part = take_part_of_screen(), its_camera = take_camera();
        const u32 taken = mem_read16(VIEWS_TAKEN), one = view_at(taken);
        mem_write16(VIEWS_TAKEN, (u16)(taken + 1));
        view_link::picture.set(link, part);
        view_link::camera.set(link, its_camera);
        view_link::view.set(link, one);

        clear_view(c, one);
        view::player.set(one, (u16)number);
        share_out_screen(part, true, number);
        view_picture::step.set(part, ROUTINE_STEP_VIEW);
        view_picture::draw.set(part, ROUTINE_DRAW_VIEW);
        begin_camera(its_camera, number);
        view::camera.set(one, its_camera);
        view::picture.set(one, part);
        if (number < setup::players(MATCH_SETUP)) view::buttons.set(one, buttons_of(number));
    }
}

void clear_views(CPU* c) {
    for (u32 number = 0; number < view_count(); number++) clear_view(c, view_at(number));
}

void set_cameras_back() {
    constexpr s32 HEIGHT = -8192;
    for (u32 number = 0; number < view_count(); number++) {
        const u32 one = camera_at(number);
        camera::back.set(one, 0);
        camera::turn.set(one, 0);
        camera::up.set(one, HEIGHT);
        camera::angle.set(one, 0);
        shots::write_vector(one + camera::FOCUS, {0, 0, 0});
        camera::own_bit.set(one, 1u << number);
        camera::mode.set(one, camera::NO_MODE);
        camera::flags.set(one, 0);
    }
    mem_write8(CAMERAS_TAKEN, 0);
}

void set_mode_of_player(u32 a_view) {
    const u32 followed = view::unit(a_view), player = view::player(a_view);
    const u32 chosen = options_of(player);
    const bool from_behind = followed && options::behind_in_vehicle(chosen, player) && unit::vehicle(followed);
    set_mode(view::camera(a_view), from_behind ? camera::FROM_BEHIND : options::camera_mode(chosen, player));
}

void look_about(u32 one, s32 pushed_x, s32 pushed_z, u32 farthest) {
    constexpr s32 OF_THE_PAD = 256;                // so much of it, of 4096, in a step
    if (!(camera::flags(one) & camera::LOOKS_ABOUT)) {
        shots::set_flag(camera::flags, one, camera::LOOKS_ABOUT);
        camera::about_x.set(one, 0);
        camera::about_z.set(one, 0);
    }
    const s32 x = (s16)(camera::about_x(one) + (pushed_x * OF_THE_PAD >> 12));
    const s32 z = (s16)(camera::about_z(one) + (pushed_z * OF_THE_PAD >> 12));
    const u32 square = (u32)(x * x) + (u32)(z * z);
    s32 share = 1, of = 1;
    if (square > farthest * farthest) {
        share = (s32)farthest;
        of = maths::square_root(square);
    }
    camera::about_x.set(one, (s16)(x * share / of));
    camera::about_z.set(one, (s16)(z * share / of));
}

// ---------------------------------------------------------------- still called by their addresses (recomp/view.inc)
void clear_parts_of_screen(CPU*) { clear_parts_of_screen(); }              // ENG 800ACCC4
u32 take_part_of_screen(CPU*) { return take_part_of_screen(); }            // ENG 800ACCF8
void set_cameras_back(CPU*) { set_cameras_back(); }                        // ENG 800A1C48
u32 take_camera(CPU*) { return take_camera(); }                            // ENG 800A1CA8
void set_mode_of_player(CPU* c) { set_mode_of_player(c->r[4]); }           // ENG 800A0AA0
void look_about(CPU* c) { look_about(c->r[4], (s32)c->r[5], (s32)c->r[6], c->r[7]); }   // ENG 800A29B8
// begin_first_view (ENG 8009F62C) and clear_views (ENG 800A0C18) take nothing: these two are called as they are

} // namespace view_ours
