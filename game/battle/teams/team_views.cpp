// team_views.cpp - the rewrite's teams family: whom each player's part of the screen follows, and with it whom the
// player steers. When a unit is gone its view goes to another; when its player asks, to the next of the team.
#include "game/battle/input/input_routines.h"
#include "game/battle/memory/game_records.h"
#include "teams.h"
#include "game/battle/buddies/units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_PANEL_OF = ra(0x80093C90u);        // (a panel, a unit, which view)
const u32 ROUTINE_TEAM_PANEL_OF = ra(0x8007BA7Cu);   // (a panel, its view, a unit, which view)
const u32 ROUTINE_SET_CAMERA = ra(0x800A0AA0u);      // (a view): its camera's distance, on foot or in a vehicle
const u32 ROUTINE_NEXT_MEMBER = ra(0x8007910Cu);     // (a team, a member) -> the member after it
const u32 ROUTINE_FIRST_MEMBER = ra(0x800790E4u);    // (a team) -> its first member, 0 none
const u32 ROUTINE_NEXT_UNIT = ra(0x800E3D7Cu);       // (a unit) -> the one after it in the list of all Buddies
const u32 VIEW_COUNT = ra(0x800BD148u);              // how many views the screen has

constexpr u16 BLINKS_WHEN_CHOSEN = 30;               // steps
constexpr u32 WAIT_FOR_NEXT = 6;                     // steps before a player can go on to another again
constexpr u32 NUMBER_KEPT = 0xFF;                    // the game keeps a view's number in 8 bits when it looks one up

u32 view_count() { return mem_read16(VIEW_COUNT); }

bool is_followed(u32 a_team) {
    for (u32 i = 0; i < view_count(); i++)
        if (unit::team(view::unit(view_at(i))) == a_team) return true;
    return false;
}

// Nobody is left in its team: a Death Match shows a unit of a team that no view has. -> 0: there is none
u32 one_of_unseen_team(CPU* c, u32 gone) {
    if (!setup::has(MATCH_SETUP, battle_trait::GHOSTS) || setup::views(MATCH_SETUP) < 2) return 0;
    u32 other = gone;
    do {
        other = call_game(c, ROUTINE_NEXT_UNIT, other);
    } while (is_followed(unit::team(other)) && other != gone);
    return other == gone ? 0 : other;
}

// The unit a view goes to from one that is gone, 0 no one
u32 after(CPU* c, u32 gone) {
    const bool someone_plays = setup::players(MATCH_SETUP) != 0;
    const u32 next = someone_plays ? call_game(c, ROUTINE_NEXT_MEMBER, unit::team(gone), gone) : call_game(c, ROUTINE_NEXT_UNIT, gone);
    return next == gone ? one_of_unseen_team(c, gone) : next;
}

void leave_for_another(CPU* c, u32 number, u32 gone) {
    const u32 next = after(c, gone), its_view = view_at(number & NUMBER_KEPT);
    follow_in_view(c, its_view, next);
    if (!next) return;
    unit::view.set(next, its_view);
    if (mem_read32(team::number.at(unit::team(next))) == number)
        set_control(c, next, number < setup::players(MATCH_SETUP) ? unit::BY_PLAYER : unit::BY_COMPUTER);
}

// The member after this one that is alive; itself when there is no other
u32 next_alive(CPU* c, u32 a_view, u32 now) {
    u32 next = now;
    do {
        next = buddy_pick_next(a_view, call_game(c, ROUTINE_NEXT_MEMBER, unit::team(now), next));   // buddy_pick.cpp: the one clicked
    } while (unit::state_flags(next) & unit::GONE && next != now);
    return next;
}

void let_computer_steer(CPU* c, u32 buddy) {
    unit::blink_steps.set(buddy, 0);
    unit::body_flags.set(buddy, unit::body_flags(buddy) | unit::SHOWN);
    set_control(c, buddy, unit::BY_COMPUTER);
    unit::view.set(buddy, 0);
}

void go_on_to_next(CPU* c, u32 number, u32 a_view) {
    const u32 now = view::unit(a_view);
    view::wants_next.set(a_view, 0);
    const u32 next = now ? next_alive(c, a_view, now) : call_game(c, ROUTINE_FIRST_MEMBER, team_at(number));
    if (next && mem_read32(team::number.at(unit::team(next))) != number) return;
    if (next == now) return;
    unit::blink_steps.set(next, BLINKS_WHEN_CHOSEN);
    if (now) let_computer_steer(c, now);
    const u32 its_view = view_at(number & NUMBER_KEPT);
    follow_in_view(c, its_view, next);
    unit::view.set(next, its_view);
    set_control(c, next, unit::BY_PLAYER);
    view::wait_steps.set(a_view, WAIT_FOR_NEXT);
    team::steered.set(unit::team(next), next);
    unit::gait_number.set(next, 0);
    unit::struggle.set(next, 0);
    call_game(c, ROUTINE_SET_CAMERA, a_view);
}

}  // namespace

// Only a unit on foot or no one at all changes the panels: what else a view may follow has none of what they show
void follow_in_view(CPU* c, u32 a_view, u32 one) {
    view::unit.set(a_view, one);
    if (one && kind_of(c, one) != KIND_UNIT) return;
    const auto set_panel = [&](u32 which) {
        c->r[6] = view::picture(a_view);
        call_game(c, ROUTINE_PANEL_OF, a_view + view::PANELS + which * view::PANEL_BYTES, one);
    };
    for (u32 which = 0; which < view::PANEL_COUNT - 1; which++) set_panel(which);
    c->r[6] = one;
    c->r[7] = view::picture(a_view);
    call_game(c, ROUTINE_TEAM_PANEL_OF, a_view + view::TEAM_PANEL, a_view);
    set_panel(view::PANEL_COUNT - 1);
}

// ENG 800A0130 (a unit that is gone): each view that followed it goes to another, or shows no one
void team_views_leave(CPU* c) {
    const u32 gone = c->r[4];
    for (u32 i = 0; i < view_count(); i++)
        if (view::unit(view_at(i)) == gone) leave_for_another(c, i, gone);
}

// ENG 800A0454 (), once a step: a player who asked, or whose unit is dying, goes on to the next one of the team
void team_views_step(CPU* c) {
    for (u32 i = 0; i < view_count(); i++) {
        const u32 a_view = view_at(i);
        if (const u32 wait = view::wait_steps(a_view)) {
            view::wait_steps.set(a_view, wait - 1);
            view::wants_next.set(a_view, 0);
        }
        if (view::wants_next(a_view)) go_on_to_next(c, i, a_view);
    }
}
