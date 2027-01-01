// ai_mine_places.cpp - where a mine is of use: for who has land mines in its hands and has the time to think of it (ai_mines.cpp).
//
// The best mine is one that an enemy will walk over. So the way from each enemy base to its own is worked out over the squares of the
// ground, and mines go on its nearer half: rather near the base, and where that way is narrow, for nobody goes round it there. The
// drop zones on its side are the other place where all go sooner or later. No two mines of a team lie so near that one bang would
// have done for both, and none lies where the team's own Buddies build.
//
// All of it is worked out anew each time from the battle's memory, in whole numbers: every PC of a match finds the same place.
#include "ai.h"
#include "ai_mines.h"
#include "game/battle/crates/crates.h"
#include "game/battle/map/map_size_routines.h"
#include "game/battle/teams/teams.h"
#include "game/battle/weapons/shots.h"
#include <algorithm>
#include <functional>
#include <limits>
#include <optional>
#include <queue>

namespace ai::mines {
namespace {

using maths::Vector, terrain::Cell, terrain::SQUARE;

constexpr s32 APART = 2 * SQUARE + SQUARE / 8;      // between two mines of a team that are laid with care
constexpr s32 APART_IN_HASTE = SQUARE;              // and with an enemy near
constexpr s32 AT_ITS_FEET = SQUARE;                 // one there hit something as it was thrown: the next would too
constexpr s32 KEPT_FROM_PAD = 5 * SQUARE;           // of its own team: it does not throw them over the crates there

// ------------------------------------------------------------------ distances
s32 off(s32 a, s32 b) { return (s16)map_sub16((u32)a, (u32)b); }
s32 distance(const Vector& a, const Vector& b) {
    const s32 x = off(a.x, b.x), z = off(a.z, b.z);
    return maths::square_root((u32)(x * x) + (u32)(z * z));
}
Vector vector_of(u32 one) { return shots::vector_at(place_of(one)); }

// ------------------------------------------------------------------ the mines there are
bool has_mine_near(u32 of_team, const Vector& place, s32 within) {
    const s16 side = (s16)team::number(of_team);
    const std::vector<u32> all = shots::all_of_kind(shot_type::MINE);
    return std::any_of(all.begin(), all.end(), [&](u32 one) { return shot::side(one) == side && distance(shots::vector_at(shot::place.at(one, 0)), place) < within; });
}

// ------------------------------------------------------------------ the ground, square by square
class Squares {
public:
    explicit Squares(CPU* c) : wide_((s32)MAP_W), deep_((s32)MAP_H), open_((size_t)(wide_ * deep_)), height_(open_.size()) {
        const StackRoom room(c, position::SIZE);
        for (s32 row = 0; row < deep_; row++)
            for (s32 column = 0; column < wide_; column++) {
                const size_t number = number_of({column, row});
                const Vector middle = middle_of({column, row});
                height_[number] = middle.y;
                open_[number] = can_be_walked(room.address(), middle);
            }
    }
    s32 count() const { return wide_ * deep_; }
    s32 wide() const { return wide_; }
    size_t number_of(Cell of) const { return (size_t)(of.row * wide_ + of.column); }
    Cell cell(s32 number) const { return {number % wide_, number / wide_}; }
    bool is_inside(Cell of) const { return of.column >= 0 && of.column < wide_ && of.row >= 0 && of.row < deep_; }
    bool is_open(Cell of) const { return is_inside(of) && open_[number_of(of)]; }
    bool is_open_at(const Vector& place) const { return is_open(terrain::square_with(place.x, place.z)); }
    Vector middle_of(Cell of) const {
        const s32 x = of.column * SQUARE + terrain::HALF_SQUARE - (s32)MAP_HX, z = of.row * SQUARE + terrain::HALF_SQUARE - (s32)MAP_HZ;
        return {x, terrain::height_at(x, z), z};
    }
    // Whether a Buddy can go from a square to one beside it, or aslant past two that are open
    bool can_step(Cell from, Cell to) const {
        const s32 STEEPEST = SQUARE * 17 / 10;      // as in ai_detour.cpp
        if (!is_open(to) || !is_open({from.column, to.row}) || !is_open({to.column, from.row})) return false;
        return size_of(height_[number_of(from)] - height_[number_of(to)]) <= STEEPEST;
    }

private:
    static bool can_be_walked(u32 room, const Vector& middle) {
        const u32 KIND = 31, LAVA = 4, LAVA_TOO = 7;
        const s32 KNEES = 128;
        const u32 ground = terrain::kind_at(middle);
        if (ground & GROUND_IS_A_WALL || (ground & KIND) == LAVA || (ground & KIND) == LAVA_TOO) return false;
        if (terrain::is_too_steep(middle.x, middle.z)) return false;
        const u32 NONE_LEFT_OUT = 0;
        shots::write_vector(room, {middle.x, middle.y - KNEES, middle.z});
        return on_the_map(room) && physics::things_at(kind_bit(KIND_SCENERY), room, NONE_LEFT_OUT).empty();
    }

    s32 wide_, deep_;
    std::vector<u8> open_;
    std::vector<s32> height_;
};

// ------------------------------------------------------------------ the ways that lead to a base
class WaysHome {
public:
    static constexpr s32 STRAIGHT = 5, ASLANT = 7;  // what a step costs
    static constexpr s32 NO_WAY = std::numeric_limits<s32>::max();

    WaysHome(const Squares& squares, Cell home) : squares_(squares), cost_((size_t)squares.count(), NO_WAY), next_(cost_.size(), -1) {
        typedef std::pair<s32, s32> Step;           // what it costs from there, the square: no two are equal, so the order is one
        std::priority_queue<Step, std::vector<Step>, std::greater<Step>> open;
        const s32 start = (s32)squares.number_of(home);
        cost_[(size_t)start] = 0;
        open.push({0, start});
        while (!open.empty()) {
            const Step step = open.top();
            open.pop();
            if (step.first != cost_[(size_t)step.second]) continue;
            for_each_beside(squares.cell(step.second), [&](Cell beside, s32 more) {
                const size_t number = squares.number_of(beside);
                if (step.first + more >= cost_[number]) return;
                cost_[number] = step.first + more;
                next_[number] = step.second;
                open.push({cost_[number], (s32)number});
            });
        }
    }
    s32 cost(Cell from) const { return squares_.is_inside(from) ? cost_[squares_.number_of(from)] : NO_WAY; }
    // Every square of the way home from one, and the one after it
    template <class Visit> void follow(Cell from, Visit visit) const {
        if (cost(from) == NO_WAY) return;
        for (s32 here = (s32)squares_.number_of(from), after; (after = next_[(size_t)here]) >= 0; here = after) visit(squares_.cell(here), squares_.cell(after));
    }

private:
    template <class Visit> void for_each_beside(Cell here, Visit visit) const {
        for (s32 row = -1; row <= 1; row++)
            for (s32 column = -1; column <= 1; column++) {
                const Cell beside = {here.column + column, here.row + row};
                if ((row || column) && squares_.can_step(here, beside)) visit(beside, row && column ? ASLANT : STRAIGHT);
            }
    }
    const Squares& squares_;
    std::vector<s32> cost_;
    std::vector<s32> next_;                         // the next square on the way home
};

// How many squares wide the ground is across the way from a square to the next, no more than `most`
s32 width_across(const Squares& squares, Cell here, Cell next, s32 most) {
    const Cell aside = {next.row - here.row, here.column - next.column};
    s32 wide = 1;
    for (const s32 side : {-1, 1})
        for (s32 away = 1; wide < most && squares.is_open({here.column + side * away * aside.column, here.row + side * away * aside.row}); away++) wide++;
    return wide;
}

// ------------------------------------------------------------------ which of them it takes
// Looks at one place after another and keeps the best: the nearest to who lays it, but a good one is worth some steps more
class Choice {
public:
    Choice(const Squares& squares, u32 buddy, const Vector& pad) : squares_(squares), team_(unit::team(buddy)), here_(vector_of(buddy)), pad_(pad) {}
    void consider(const Vector& place, s32 worth) {
        const s32 score = distance(here_, place) - worth;
        if (best_ && score >= best_score_) return;
        if (distance(place, pad_) < KEPT_FROM_PAD || has_mine_near(team_, place, APART)) return;
        const Vector stand = stand_for(place);
        if (!is_free_between(stand, place) || has_mine_near(team_, stand, AT_ITS_FEET)) return;
        best_ = stand;
        best_score_ = score;
    }
    const std::optional<Vector>& best() const { return best_; }

private:
    // It stands on the side of its base, and throws it away from there
    Vector stand_for(const Vector& place) const {
        const Vector thrown = way_thrown(direction_to_throw({off(place.x, pad_.x), off(place.z, pad_.z)}));
        const s32 x = place.x - thrown.x, z = place.z - thrown.z;
        return {x, terrain::height_at(x, z), z};
    }
    bool is_free_between(const Vector& stand, const Vector& place) const {
        const s32 PARTS = 6;
        for (s32 part = 0; part <= PARTS; part++)
            if (!squares_.is_open_at({stand.x + (place.x - stand.x) * part / PARTS, 0, stand.z + (place.z - stand.z) * part / PARTS})) return false;
        return true;
    }
    const Squares& squares_;
    u32 team_;
    Vector here_, pad_;
    std::optional<Vector> best_;
    s32 best_score_ = 0;
};

constexpr s32 WORTH_NARROW = 6 * SQUARE, WORTH_AT_BASE = 3 * SQUARE, WORTH_WHERE_CRATES_FALL = 4 * SQUARE;

template <class Visit> void each_enemy_pad(u32 of_team, Visit visit) {
    ::place_where(of_team, ::ENEMIES, [&](u32 enemy) {
        if (const u32 its_pad = enemy ? team::pad(enemy) : 0; its_pad && pad::base_thing(its_pad)) visit(shots::vector_at(its_pad + pad::POSITION));
        return false;
    });
}

void consider_way(Choice& choice, const Squares& squares, const WaysHome& ways, Cell from) {
    const s32 NARROW = 3, AT_BASE = 8 * WaysHome::STRAIGHT;
    const s32 half_way = ways.cost(from) / 2;
    ways.follow(from, [&](Cell here, Cell next) {
        if (ways.cost(here) > half_way) return;
        const s32 narrow = width_across(squares, here, next, NARROW + 1) <= NARROW ? WORTH_NARROW : 0;
        choice.consider(squares.middle_of(here), narrow + (ways.cost(here) <= AT_BASE ? WORTH_AT_BASE : 0));
    });
}

// Those no farther from its own base than from any other
void consider_drop_zones(Choice& choice, const WaysHome& ways, u32 of_team, const Vector& pad) {
    for (const u32 zone : crates::all_zones()) {
        const Vector middle = shots::vector_at(zone + zone::POSITION);
        if (ways.cost(terrain::square_with(middle.x, middle.z)) == WaysHome::NO_WAY) continue;
        bool is_ours = true;
        each_enemy_pad(of_team, [&](const Vector& theirs) { is_ours = is_ours && distance(pad, middle) <= distance(theirs, middle); });
        if (is_ours) choice.consider(middle, WORTH_WHERE_CRATES_FALL);
    }
}

} // namespace

std::optional<Vector> where_to_lay(CPU* c, u32 buddy) {
    const u32 its_team = unit::team(buddy), its_pad = team::pad(its_team);
    if (!its_pad || !pad::base_thing(its_pad)) return std::nullopt;
    const Vector pad = shots::vector_at(its_pad + pad::POSITION);
    const Squares squares(c);
    const WaysHome ways(squares, terrain::square_with(pad.x, pad.z));
    Choice choice(squares, buddy, pad);
    each_enemy_pad(its_team, [&](const Vector& theirs) { consider_way(choice, squares, ways, terrain::square_with(theirs.x, theirs.z)); });
    consider_drop_zones(choice, ways, its_team, pad);
    return choice.best();
}

bool is_free_before(u32 buddy, u32 enemy) {
    const Vector here = vector_of(buddy), there = vector_of(enemy);
    const Vector thrown = way_thrown(direction_to_throw({off(there.x, here.x), off(there.z, here.z)}));
    return !has_mine_near(unit::team(buddy), {here.x + thrown.x, 0, here.z + thrown.z}, APART_IN_HASTE);
}

} // namespace ai::mines
