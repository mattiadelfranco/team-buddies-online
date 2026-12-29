// ai_build.cpp - two sorts of goals about building (ai.h): one chooses what the team builds (sort 4), the other which crate
// to fetch for it (sort 238). Both are over with their first bit.
#include "ai.h"
#include "game/battle/map/map_size_routines.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 SECTORS_AROUND = ra(0x8006C948u);     // sector, where to list them: how many
constexpr u32 BUILD_FREELY = ra(0x80079CC0u);       // team, 1: anything may be put together, 0: only what was picked
constexpr u32 GROUND_KIND = ra(0x800AC6C4u);        // place: the kind of ground there, with flags above it
constexpr u32 PAD_OF_CRATE = ra(0x800E91B0u);       // crate: the pad it stands on, 0 none
constexpr u32 CRATE_ON_PAD = ra(0x800E942Cu);       // pad, square: the crate there, 0 none
constexpr u32 SPECIAL_CRATE = ra(0x800EA8A8u);      // the black crate of a mission, 0 none
}

constexpr u32 CRATES_IN_USE = ra(0x8011603Cu);      // the list of the battle's crates
constexpr u32 BALLS_IN_BATTLE = ra(0x80119C18u);    // u16: whether there is the ball of a Bomb Ball battle,
constexpr u32 THE_BALL = ra(0x80119C20u);           // -> it

// ------------------------------------------------------------------ what the team builds
// The orders for it, and what they pick (team::build_item): each a pile, the same in blue BLUE_ITEMS further on
enum BuildOrder : u32 {
    BUILD_NOTHING = 71, BUILD_1 = 72, BUILD_2 = 73, BUILD_6 = 74, BUILD_3 = 82, BUILD_7 = 83, BUILD_11 = 89,
    BUILD_NEXT = 396, BUILD_ANYTHING = 397, BUILD_WHAT_WAS_PICKED = 398,
    BUILD_IT_IN_BLUE = 414
};
constexpr u32 ANYTHING = ~0u, FIRST_BLUE = 8, LAST_RED = 11, BLUE_ITEMS = 7;

u32 item_of(u32 order) {
    switch (order) {
    case BUILD_1: return 1;
    case BUILD_2: return 2;
    case BUILD_3: return 3;
    case BUILD_6: return 6;
    case BUILD_7: return 7;
    case BUILD_11: return 11;
    default: return 0;
    }
}

// Its own team turns to who chose. big_pad_order: on a big pad the port may have it build something larger instead.
void build(u32 of_team, u32 buddy, u32 item) {
    team::captain.set(of_team, buddy);
    team::build_item.set(of_team, item ? big_pad_order(of_team, item) : 0);
}

// The same pile in blue. big_pad_red: one of the port's own that can become blue.
void build_in_blue(u32 of_team) {
    const u32 item = team::build_item(of_team);
    if (item == ANYTHING) return;
    const bool is_blue = item >= FIRST_BLUE && item != LAST_RED && !big_pad_red(item);
    if (!is_blue) team::build_item.set(of_team, big_pad_order(of_team, item + BLUE_ITEMS));
}

// GAME 800D574C
void choose_what_to_build(const Job& job) {
    const u32 FREELY = 1, AS_PICKED = 0;
    const u32 of_team = unit::team(job.buddy);
    const u32 order = job.order();
    switch (order) {
    case BUILD_NOTHING: case BUILD_1: case BUILD_2: case BUILD_3: case BUILD_6: case BUILD_7: case BUILD_11:
        return build(of_team, job.buddy, item_of(order));
    case BUILD_NEXT: build_next_item(job.c, of_team, job.buddy); break;
    case BUILD_ANYTHING: call_game(job.c, routine::BUILD_FREELY, of_team, FREELY); break;
    case BUILD_WHAT_WAS_PICKED: call_game(job.c, routine::BUILD_FREELY, of_team, AS_PICKED); break;
    case BUILD_IT_IN_BLUE: build_in_blue(of_team); break;
    }
}

// ------------------------------------------------------------------ which crate to fetch
enum CrateOrder : u32 {
    ONE_OF_ITS_OWN = 55,                            // none that a friend is after
    ANY_CRATE = 56,
    NO_CRATE = 77,
    FIRST_ON_ITS_PAD = 79,
    FIRST_ON_ENEMY_PAD = 170,
    A_BLUE_ONE = 401,
    THE_BALL_ITSELF = 455,
    THE_BLACK_ONE = 631
};

struct Search {
    CPU* c;
    u32 buddy;
    bool not_a_friends;                             // it leaves those its friends are after
};

// The game's fault: it looks through as many places of the team as it has members alive, and these need not be the first.
bool friend_is_after(u32 buddy, u32 what) {
    const u32 of_team = unit::team(buddy);
    const u32 count = team::alive(of_team) & 0xFFFF;
    for (u32 i = 0; i < count; i++) {
        const u32 member = team::units(of_team, i);
        if (member && member != buddy && unit::goal_crate(member) == what) return true;
    }
    return false;
}

// A single crate that no one has, that lies still, on ground a unit can walk on
bool can_be_fetched(const Search& search, u32 what) {
    if (search.not_a_friends && friend_is_after(search.buddy, what)) return false;
    if (crate::sides(what) != crate::SINGLE) return false;
    if (crate::state(what) & (crate::CARRIED | crate::IN_VEHICLE | crate::LOOSE)) return false;
    if (crate::flags(what) & (crate::PARACHUTE | crate::BLACK)) return false;
    return !(call_game(search.c, routine::GROUND_KIND, what + crate::POSITION) & GROUND_IS_A_WALL);
}

bool is_on_own_pad(const Search& search, u32 what) {
    if (crate::on_pad(what) == crate::NO_PAD) return false;
    return call_game(search.c, routine::PAD_OF_CRATE, what) == team::pad(unit::team(search.buddy));
}

u32 distance_to(u32 buddy, u32 what) {
    const Flat way = way_between(flat_at(place_of(buddy)), flat_at(place_of(what)));
    const s32 up = (s16)map_sub16((u32)thing::y(what), (u32)thing::y(buddy));
    return (u32)dot(way, way) + (u32)product(up, up);
}

// The nearest blue crate in the sectors around it, 0 none
u32 nearest_blue(const Search& search) {
    const u32 MOST_SECTORS = 10, POINTER_SIZE = 4;
    const StackRoom room(search.c, MOST_SECTORS * POINTER_SIZE);
    u32 nearest = 0;
    u32 least = ~0u;
    const u32 count = call_game(search.c, routine::SECTORS_AROUND, thing::sector(search.buddy), room.address());
    for (u32 i = count; i-- > 0;) {
        for (u32 what = sector::first(word_at(room.address(), i), KIND_CRATE); what; what = thing::next_in_sector(what)) {
            if (!(crate::flags(what) & crate::BLUE) || !can_be_fetched(search, what) || is_on_own_pad(search, what)) continue;
            const u32 distance = distance_to(search.buddy, what);
            if (distance >= least) continue;
            nearest = what;
            least = distance;
        }
    }
    return nearest;
}

// The nearest of the whole battle that is on no pad, of any colour, 0 none
u32 nearest_of_all(const Search& search) {
    u32 nearest = 0;
    u32 least = ~0u;
    for (u32 i = game_list::first(CRATES_IN_USE); i != game_list::END; i = game_list::next(CRATES_IN_USE, i)) {
        const u32 what = crates_at() + i * crate::SIZE;
        if (crate::on_pad(what) != crate::NO_PAD || !can_be_fetched(search, what)) continue;
        const u32 distance = distance_to(search.buddy, what);
        if (distance >= least) continue;
        nearest = what;
        least = distance;
    }
    return nearest;
}

// GAME 800D5C0C: the crate it has, or the nearest one it can fetch. The game's fault: for order 56 it looks for a blue one
// near it as well, but when there is one it answers with none.
u32 choose_crate(const Search& search, u32 order) {
    if (unit::carries(search.buddy)) return unit::carries(search.buddy);
    if (order != ONE_OF_ITS_OWN) {
        const u32 blue = nearest_blue(search);
        if (blue) return order == A_BLUE_ONE ? blue : 0;
    }
    return nearest_of_all(search);
}

u32 first_on_pad(CPU* c, u32 whose) {
    const u32 FIRST_SQUARE = 0;
    return call_game(c, routine::CRATE_ON_PAD, team::pad(unit::team(whose)), FIRST_SQUARE);
}

// GAME 800D5954: any other order leaves it with the crate it had in mind
// big_pad_break: on a big pad the pile it goes to break is not always the one in the corner.
void choose_which_crate(const Job& job) {
    const u32 of_mind = job.of_mind, order = job.order();
    switch (order) {
    case ONE_OF_ITS_OWN: case A_BLUE_ONE: watch_crate(of_mind, choose_crate({job.c, job.buddy, true}, order)); break;
    case ANY_CRATE: watch_crate(of_mind, choose_crate({job.c, job.buddy, false}, order)); break;
    case NO_CRATE: watch_crate(of_mind, 0); break;
    case FIRST_ON_ITS_PAD: watch_crate(of_mind, big_pad_break(job.buddy, first_on_pad(job.c, job.buddy))); break;
    case FIRST_ON_ENEMY_PAD: watch_crate(of_mind, first_on_pad(job.c, job.enemy)); break;
    case THE_BALL_ITSELF: watch_crate(of_mind, mem_read32(THE_BALL)); break;
    case THE_BLACK_ONE: watch_crate(of_mind, call_game(job.c, routine::SPECIAL_CRATE)); break;
    }
    walk_past(of_mind, mind::crate(of_mind));
}

// GAME 800D5B18
bool can_choose_crate(const Job& job) {
    switch (job.order()) {
    case ONE_OF_ITS_OWN: case ANY_CRATE: return (game_list::used(CRATES_IN_USE) & 0xFFFF) != 0;
    case THE_BALL_ITSELF: return mem_read16(BALLS_IN_BATTLE) != 0;
    case FIRST_ON_ENEMY_PAD: return job.enemy && team::pad(unit::team(job.enemy));
    default: return true;
    }
}

// When it is stuck it does as who carries a crate
struct ChooseCrate : OneDeedWhenPossible<choose_which_crate, can_choose_crate> {
    using OneDeedWhenPossible::OneDeedWhenPossible;
    bool is_stuck(const Job& job) const override { return CARRY.is_stuck(job); }
    bool get_free(const Job& job) const override { return CARRY.get_free(job); }
};

} // namespace

const Goal& CHOOSE_WHAT_TO_BUILD = OneDeed<choose_what_to_build>{ra(0x800C4F3Cu)};
const Goal& CHOOSE_CRATE = ChooseCrate{ra(0x800C4EDCu)};

} // namespace ai

// ------------------------------------------------------------------ still called by their addresses (recomp/ai.inc)
using namespace ai;

u32 ai_build_act(CPU* c) { return CHOOSE_WHAT_TO_BUILD.act({c, c->r[4]}); }          // GAME 800D574C
u32 ai_crate_act(CPU* c) { return CHOOSE_CRATE.act({c, c->r[4]}); }                  // GAME 800D5954
u32 ai_crate_is_possible(CPU* c) { return CHOOSE_CRATE.is_possible({c, c->r[4]}); }  // GAME 800D5B18
