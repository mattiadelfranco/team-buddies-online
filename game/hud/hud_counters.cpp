// hud_counters.cpp - the numbers at the foot of a view and the life of a mission's big enemies.
//
// The game has them drawn by routines of its own (ENG 800940D8 a counter; ENG 80095288, 8009542C, 80095534 and 80095740 the
// enemies of a mission each), which the port does not run. What stands here is what those routines decide: which counters there
// are, how a number gets to what it is to be and when an icon warns. The game keeps where a number has got to in the
// view's record; here it is no part of the battle. The base's life is the port's own: the game shows none.
// Everything here only reads the battle.
#include "hud_counters.h"
#include "battle_things.h"
#include "game/battle/teams/teams.h"
#include "game/recompiled/rec.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <string>

extern u64 g_dbg_frames; // sched.cpp: vblanks

namespace {

const u32 BATTLE_TIME = ra(0x800BDF9Cu);             // since the battle began, in thousandths of a second
constexpr float WHOLE_TURN = 6.2831853f;

// When the camera shows something else than its player, the view is without them
bool shows_its_player(u32 a_view, u32 its_camera) {
    const u32 mode = camera::mode(its_camera);
    return a_view && mode != camera::LOOKS_AT_PLACE && mode != camera::LOOKS_AT_FACE;
}

// ---------------------------------------------------------------- whose life and ammunition
enum Panel : u32 { AMMO_PANEL, LIFE_PANEL, GOAL_PANEL };                 // their places in the view's record
u32 panel_of(u32 a_view, Panel which) { return a_view + view::PANELS + which * view::PANEL_BYTES; }

// Not always the one the view follows: that may be the missile he guides
u32 unit_of(u32 panel) {
    const u32 one = view_panel::unit(panel);
    return one && thing::link(one) != thing::NOT_LINKED ? one : 0;
}
bool has_type(u32 one, u32 type) { return unit_type::number(unit::type(one)) == type; }

int life_left(u32 one) { return thing::life(one) - thing::hurt(one); }

bool counts_ammunition(u32 one) {
    constexpr u32 SUPERBUDDY = 5, OTHER_SUPERBUDDY = 39;                 // they strike with their hands
    return !has_type(one, SUPERBUDDY) && !has_type(one, OTHER_SUPERBUDDY);
}

int counted_by(u32 a_sensor) { return (s16)(sensor::count(a_sensor) + sensor::teams_in(a_sensor) + sensor::vehicles_in(a_sensor)); }

// What a mission counts, by the number of its picture among the game's own
HdIcon icon_of_goal(u32 panel) {
    constexpr u32 FIRST = 2;                         // after the heart and the shell
    static const HdIcon ICONS[] = {HD_RUBBISH, HD_MEDAL, HD_SHIRT, HD_PIG, HD_ALIEN, HD_PENGUIN, HD_ORANGE_FACE, HD_WHITE_FACE};
    const u32 which = view_panel::picture(panel) - FIRST;
    return which < std::size(ICONS) ? ICONS[which] : HD_NONE;
}

// ---------------------------------------------------------------- how a number moves
// Each picture takes it a quarter of the way to what it is to be, and one at least
class MovingNumber {
public:
    int next(int wanted) {
        constexpr int MOST = 9999;
        const int now = shown_, near_it = (3 * now + wanted) / 4;
        if (wanted > now) shown_ = std::min(std::max(near_it, now + 1), MOST);
        if (wanted < now) shown_ = std::min(near_it, now - 1);
        return now;
    }

private:
    int shown_ = 0;
};

// While there is little left the icon grows and shrinks, slowly at first
class Warning {
public:
    float next(bool little_left, bool paused) {
        if (!little_left) {
            *this = Warning{};
            return 1;
        }
        constexpr u32 ANGLES = 4096, FASTEST = 563, FASTER = 52, PICTURES = 512;
        if (speed_ < FASTEST) speed_ = pictures_ + FASTER;
        if (!paused) pictures_ = (pictures_ + 1) % PICTURES;
        return swollen((float)(pictures_ * speed_ % ANGLES) * WHOLE_TURN / ANGLES);
    }
    static float swollen(float angle) {
        constexpr float LEAST = 0.82f;
        return LEAST + (1 - LEAST) * std::fabs(std::sin(angle));
    }

private:
    u32 pictures_ = 0, speed_ = 0;
};

struct Motion {
    u32 unit = 0;                                    // whose life and ammunition
    MovingNumber life, ammo, goal;
    Warning little_life, little_ammo;
    u64 seen = 0;                                    // the vblank it was last asked for
};

// A view that was not there for a while belongs to another battle: its numbers begin at 0
Motion& motion_of(u32 a_view) {
    constexpr u64 A_WHILE = 50;                      // vblanks
    static std::map<u32, Motion> motions;
    Motion& motion = motions[a_view];
    if (g_dbg_frames - motion.seen > A_WHILE) motion = Motion{};
    motion.seen = g_dbg_frames;
    return motion;
}

std::string words(int number) { return number < 0 ? "" : std::to_string(number); }

bool is_paused() {
    constexpr u32 PAUSED = 2;
    return mem_read32(ra(0x800C0480u)) == PAUSED;
}

// ---------------------------------------------------------------- the counters one by one
HdCounter count_life(u32 one, Motion& motion) {
    constexpr int LITTLE = 20;
    const int left = life_left(one);
    HdCounter counter;
    counter.on = true;
    counter.icon = HD_HEART;
    counter.text = words(motion.life.next(left));
    counter.pulse = motion.little_life.next(left >= 0 && left <= LITTLE, is_paused());
    return counter;
}

HdCounter count_ammunition(u32 one, Motion& motion) {
    constexpr int LITTLE = 10;
    const int left = unit::ammo(one);
    HdCounter counter;
    counter.on = true;
    counter.icon = HD_SHELL;
    counter.text = words(motion.ammo.next(left));
    counter.pulse = motion.little_ammo.next(left <= LITTLE, is_paused());
    return counter;
}

HdCounter count_goal(u32 panel, u32 a_sensor, Motion& motion) {
    const int wanted = view_panel::wanted(panel);
    HdCounter counter;
    counter.on = true;
    counter.icon = icon_of_goal(panel);
    counter.text = words(motion.goal.next(counted_by(a_sensor)));
    if (wanted >= 0) counter.text += "/" + std::to_string(wanted);
    return counter;
}

// The missions have no base, and some have one that nothing can hurt: no counter then
HdCounter count_base(u32 one) {
    constexpr u32 NEVER_HURT = 0x100B0;              // of scenery::flags: whoever strikes it leaves it alone (ENG 80091174)
    HdCounter counter;
    const u32 its_team = unit::team(one), its_pad = its_team ? team::pad(its_team) : 0, base = its_pad ? pad::base_thing(its_pad) : 0;
    if (!base) return counter;
    const bool lost = pad::off(its_pad) != 0;
    if (!lost && scenery::flags(base) & NEVER_HURT) return counter;
    const int left = lost ? 0 : std::max(0, life_left(base));
    counter.on = true;
    counter.icon = HD_BASE;
    counter.team = (int)team::colour(its_team);
    counter.text = std::to_string(left);
    constexpr u32 SWELL = 100;                       // thousandths of a second
    if (left > 0 && is_base_alarmed(one)) counter.pulse = Warning::swollen((float)(mem_read32(BATTLE_TIME) % SWELL) * WHOLE_TURN / SWELL);
    return counter;
}

float part_left(u32 one) { return thing::life(one) > 0 ? (float)life_left(one) / (float)thing::life(one) : 0; }

} // namespace

bool ViewCounters::any() const {
    return std::any_of(std::begin(counters), std::end(counters), [](const HdCounter& counter) { return counter.on; });
}
int ViewCounters::rows() const { return 2 + counters[GOAL].on + counters[BASE].on; }

ViewCounters counters_of(u32 a_view, u32 its_camera) {
    ViewCounters of;
    if (!shows_its_player(a_view, its_camera)) return of;
    Motion& motion = motion_of(a_view);
    const u32 one = unit_of(panel_of(a_view, LIFE_PANEL)), goal_panel = panel_of(a_view, GOAL_PANEL);
    if (!one) return of;
    if (const u32 a_sensor = view_panel::sensor(goal_panel)) of.counters[ViewCounters::GOAL] = count_goal(goal_panel, a_sensor, motion);
    if (has_type(one, unit_type::BUDDY_GHOST)) return of;
    if (one != motion.unit) {                        // the numbers set out for another's at once, a step before the picture's own
        motion.unit = one;
        motion.life.next(life_left(one));
        motion.ammo.next(unit::ammo(one));
    }
    of.counters[ViewCounters::LIFE] = count_life(one, motion);
    if (counts_ammunition(one)) of.counters[ViewCounters::AMMO] = count_ammunition(one, motion);
    of.counters[ViewCounters::BASE] = count_base(one);
    return of;
}

int life_shown(u32 a_view) {
    const u32 one = unit_of(panel_of(a_view, LIFE_PANEL));
    return one ? std::max(0, life_left(one)) : 0;
}

bool is_base_alarmed(u32 one) {
    constexpr u32 LASTS = 200;                       // thousandths of a second
    if (!one || setup::tutorial(MATCH_SETUP)) return false;
    const u32 its_team = unit::team(one), its_pad = its_team ? team::pad(its_team) : 0;
    return its_pad && mem_read32(BATTLE_TIME) - pad::event_at(its_pad) < LASTS;
}

// ---------------------------------------------------------------- the big enemies of four missions
namespace {
constexpr u32 MACHINES = 4, WALKERS = 14, HANGAR = 22, LAST_BOSS = 30;   // the maps of those missions

template <class Use> void for_each_vehicle_of_number(u32 number, Use use) {
    battle_things::for_each_vehicle([&](u32 one) { if (vehicle::number(one) == number) use(one); });
}
}

bool is_mission_of_big_enemies() {
    const u32 map = setup::map(MATCH_SETUP);
    return map == MACHINES || map == WALKERS || map == HANGAR || map == LAST_BOSS;
}

BigEnemies big_enemies_of(u32 a_view, u32 its_camera) {
    BigEnemies enemies;
    if (!shows_its_player(a_view, its_camera)) return enemies;
    const auto add_boss = [&](u32 one) { enemies.bosses.push_back(part_left(one)); };
    const auto add_other = [&](u32 one) { enemies.others.push_back(part_left(one)); };
    switch (setup::map(MATCH_SETUP)) {
    case MACHINES:
        for_each_vehicle_of_number(74, add_boss);
        break;
    case WALKERS: {
        constexpr u32 ITS_DRIVER = 57;               // of the unit types: once he has no walker any more
        for_each_vehicle_of_number(80, add_boss);
        if (enemies.empty()) battle_things::for_each_placed([&](u32 one) { if (has_type(one, ITS_DRIVER)) add_boss(one); });
        break;
    }
    case HANGAR:                                     // it goes with the turrets around it; when it is gone the boss comes
        if (const u32 hangar = battle_things::guarded()) {
            add_boss(hangar);
            for_each_vehicle_of_number(79, add_other);
        } else {
            for_each_vehicle_of_number(83, add_boss);
        }
        break;
    case LAST_BOSS:
        for_each_vehicle_of_number(81, add_boss);
        break;
    }
    return enemies;
}
