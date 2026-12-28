// models_moves.cpp - the rewrite, family OURS_MODELS: the moves of the kinds of unit, from the disc's file of them
// (moves_file), and what the game takes from them for the weapons nobody holds in a hand: fists, a ghost's blow, a boss's kick.
//
// A clip says a pose file by its place among those in memory. As the moves are read no pose file is there yet, so they count
// from 0; once the files are read their first one's place is added to each.
#include "models.h"
#include "game/battle/buddies/units.h"
#include <vector>

namespace models {
namespace {

const u32 MOVESETS = ra(0x800BCAE4u);              // -> the first of the battle
const u32 WEAPON_TYPES = ra(0x8011A528u);          // -> the type (weapon_type) of each weapon, by its number

const u32 ROUTINE_TAKE_MEMORY = ra(0x8003D44Cu);   // (bytes, which end of it, a name) -> memory until the battle ends
const u32 ROUTINE_KEEP_MEMORY = ra(0x8003D754u);   // (which end of it): what is taken there from now on ...
const u32 ROUTINE_GIVE_MEMORY = ra(0x8003D7B4u);   // (which end of it): ... is free again
const u32 ROUTINE_END_LOADING = ra(0x8003D084u);   // (): waits until it is there
constexpr u32 LAST_END = 1;

// ---------------------------------------------------------------- reading them
// The category of a clip by the flags that say what kind of move it is
struct CategoryFlag { u16 flag; u32 category; };
constexpr CategoryFlag CATEGORY_FLAGS[] = {
    {0x0002, moveset::LADEN}, {clip::JUMP, moveset::JUMP}, {clip::KICK, moveset::KICK}, {clip::IDLE, moveset::IDLE},
    {clip::LOOKOUT, moveset::LOOKOUT}, {clip::VICTORY, moveset::VICTORY}, {clip::ORDER, moveset::ORDER},
    {clip::CELEBRATE, moveset::CELEBRATE}, {clip::BRAKE, moveset::BRAKE}, {0x1000, moveset::DEATH}, {0x2000, 10}, {clip::DEFEAT, 11},
};
constexpr u32 NO_CATEGORY = moveset::CATEGORIES;

u32 category_of(u16 flags) {
    u16 all = 0;
    for (const CategoryFlag& known : CATEGORY_FLAGS) all |= known.flag;
    for (const CategoryFlag& known : CATEGORY_FLAGS)
        if ((flags & all) == known.flag) return known.category;
    return NO_CATEGORY;                            // the file has none like that
}

// A moveset's own pose file, or that of the Buddies
u16 poses_for(u32 moves, u32 buddy_moves, bool of_buddy) { return moveset::poses(of_buddy ? buddy_moves : moves); }

void add_gait(u32 moves, u32 row, u32 buddy_moves) {
    const u16 flags = gait_row::flags(row);
    const u32 sort = !(flags & gait_row::FIRST_SORT) && flags & gait_row::SECOND_SORT ? 1 : 0, added = take_gait();
    if (!moveset::gaits(moves, sort)) moveset::gaits.set(moves, sort, added);
    if (const u32 last = moveset::last_gait(moves, sort)) gait::next.set(last, added);
    moveset::last_gait.set(moves, sort, added);

    gait::begin.set(added, (s16)gait_row::frames(row, 0));
    gait::first.set(added, (s16)gait_row::frames(row, 1));
    gait::last.set(added, (s16)gait_row::frames(row, 2));
    gait::end.set(added, (s16)gait_row::frames(row, 3));
    gait::poses.set(added, poses_for(moves, buddy_moves, flags & gait_row::POSES_OF_BUDDY));
}

void add_clip(u32 moves, u32 row, u32 buddy_moves) {
    const u16 flags = clip_row::flags(row);
    const u32 category = category_of(flags);
    if (category == NO_CATEGORY) return;
    const u32 added = take_clip();
    if (!moveset::chain(moves, category)) moveset::chain.set(moves, category, added);
    if (const u32 last = moveset::chain_end(moves, category)) clip::next.set(last, added);
    moveset::chain_end.set(moves, category, added);

    clip::first.set(added, (s16)clip_row::frames(row, 0));
    clip::last.set(added, (s16)clip_row::frames(row, 1));
    clip::poses.set(added, poses_for(moves, buddy_moves, flags & clip_row::POSES_OF_BUDDY));
    clip::flags.set(added, flags);
    moveset::clips.set(moves, category, (u16)(moveset::clips(moves, category) + 1));
}

// The kinds of unit in the battle that are drawn with a model of their own: each has a moveset. A kind that is not in the
// battle has none
std::vector<u32> types_with_moves() {
    std::vector<u32> types;
    for (u32 number = 0; number < mem_read32(UNIT_TYPE_COUNT); number++) {
        const u32 type = unit_type_of(number);
        if (!type || unit_type::model(type) != unit_type::NOTHING) continue;
        if (unit_type::in_battle(type)) types.push_back(type);
        else unit_type::moves.set(type, 0);
    }
    return types;
}

// A kind that is drawn as another moves as that does
void give_moves_of_others() {
    for (u32 number = 0; number < mem_read32(UNIT_TYPE_COUNT); number++) {
        const u32 type = unit_type_of(number);
        if (!type || unit_type::alike(type) != unit_type::NOTHING || unit_type::model(type) == unit_type::NOTHING) continue;
        unit_type::moves.set(type, unit_type::moves(unit_type_of((u32)unit_type::model(type))));
    }
}

void read_moveset(u32 moves, u32 file, u32 row, u32 buddy_moves) {
    const u32 gaits = file + moves_file::HEAD + moves_file::kinds(file) * moveset_row::SIZE;
    const u32 clips = gaits + moves_file::gaits(file) * gait_row::SIZE;
    moveset::poses.set(moves, moveset_row::poses(row));
    moveset::flags.set(moves, moveset_row::flags(row));
    for (u32 i = 0; i < moveset_row::gait_count(row); i++)
        add_gait(moves, gaits + (moveset_row::first_gait(row) + i) * gait_row::SIZE, buddy_moves);
    for (u32 i = 0; i < moveset_row::clip_count(row); i++)
        add_clip(moves, clips + (moveset_row::first_clip(row) + i) * clip_row::SIZE, buddy_moves);
}

// ---------------------------------------------------------------- once the pose files are there
void take_frames_of(u32 taker, u32 giver) {
    clip::first.set(taker, clip::first(giver));
    clip::last.set(taker, clip::last(giver));
}

// A weapon that is no more than a kick: it is shot with one of the kicks of these moves, any of them
void shoot_with_a_kick(CPU* c, u32 its_type, u32 moves, u32 poses) {
    const u32 shoot = take_clip();
    weapon_type::shoot.set(its_type, shoot);
    weapon_type::hold.set(its_type, moveset::poses(moves));
    clip::poses.set(shoot, (u16)poses);
    if (const u32 kicks = moveset::clips(moves, moveset::KICK))
        take_frames_of(shoot, find_clip(moves, random_number(c) % kicks, moveset::KICK));
}

void add_to_poses(u32 moves, u32 first) {
    for (u32 sort = 0; sort < moveset::GAIT_SORTS; sort++)
        for (u32 one = moveset::gaits(moves, sort); one; one = gait::next(one))
            gait::poses.set(one, (u16)(gait::poses(one) + first));
    for (u32 category = 0; category < moveset::CATEGORIES; category++)
        for (u32 one = moveset::chain(moves, category); one; one = clip::next(one))
            clip::poses.set(one, (u16)(clip::poses(one) + first));
    moveset::poses.set(moves, (u16)(moveset::poses(moves) + first));
}

// Those of the Buddies are the moves of more than one kind, which count once
void count_poses_from(u32 first, u32 buddy_moves) {
    bool buddies_done = false;
    for (u32 number = mem_read32(UNIT_TYPE_COUNT); number-- > 0;) {
        const u32 type = unit_type_of(number), moves = type ? unit_type::moves(type) : 0;
        if (!moves || (moves == buddy_moves && buddies_done)) continue;
        add_to_poses(moves, first);
        if (moves == buddy_moves) buddies_done = true;
    }
}

} // namespace

// ENG 800958A4 (the file of moves)
void read_moves(CPU* c) {
    const u32 file = c->r[4];
    const std::vector<u32> types = types_with_moves();
    const u32 movesets = shots::call_game(c, ROUTINE_TAKE_MEMORY, (u32)types.size() * moveset::SIZE);
    for (u32 at = movesets; at < movesets + types.size() * moveset::SIZE; at += 4) mem_write32(at, 0);
    shots::call_game(c, ROUTINE_KEEP_MEMORY, LAST_END);
    mem_write32(MOVESETS, movesets);
    shots::call_game(c, ROUTINE_END_LOADING);

    u32 buddy_moves = 0;
    for (u32 i = 0; i < types.size(); i++) {
        unit_type::moves.set(types[i], movesets + i * moveset::SIZE);
        if (unit_type::number(types[i]) == unit_type::BUDDY) buddy_moves = unit_type::moves(types[i]);
    }
    for (const u32 type : types) {
        const u32 row = file + moves_file::HEAD + unit_type::number(type) * moveset_row::SIZE;
        if (moveset_row::flags(row) & moveset::MOVES_OF_THE_FIRST) unit_type::moves.set(type, buddy_moves);
        else read_moveset(unit_type::moves(type), file, row, buddy_moves);
    }
    shots::call_game(c, ROUTINE_GIVE_MEMORY, LAST_END);
    give_moves_of_others();
}

// ENG 800962AC (), once the pose files and the types of weapons are there
void finish_moves(CPU* c) {
    constexpr u32 FISTS[] = {86, 87}, GHOST_BLOW = 40, SUPER_KICK = 37;      // numbers of weapons
    constexpr u32 SUPERBUDDY = 5, SECOND_KICK = 1;
    const auto weapon_of = [](u32 number) { return mem_read32(WEAPON_TYPES + number * 4); };
    const u32 first = mem_read32(FIRST_UNIT_POSES), buddy_moves = unit_type::moves(unit_type_of(unit_type::BUDDY));

    for (const u32 fist : FISTS)
        if (const u32 type = weapon_of(fist)) shoot_with_a_kick(c, type, buddy_moves, moveset::poses(buddy_moves) + first);
    const u32 ghost = unit_type_of(unit_type::BUDDY_GHOST);
    if (ghost && unit_type::in_battle(ghost)) {
        const u32 moves = unit_type::moves(ghost), type = weapon_of(GHOST_BLOW);
        if (type) shoot_with_a_kick(c, type, moves, moveset::poses(moves) + first);
    }

    if ((s32)first > 0) count_poses_from(first, buddy_moves);

    if (const u32 type = weapon_of(SUPER_KICK)) {
        const u32 moves = unit_type::moves(unit_type_of(SUPERBUDDY)), shoot = take_clip();
        weapon_type::shoot.set(type, shoot);
        clip::poses.set(shoot, moveset::poses(moves));
        take_frames_of(shoot, find_clip(moves, SECOND_KICK, moveset::KICK));
    }
}

// ENG 80096638 (the number of an order, a unit): it shows that it takes the order. Two orders have no move for that
void show_order(CPU* c) {
    constexpr u32 SILENT_ORDERS[] = {253, 267};
    const u32 order = c->r[4], one = c->r[5];
    for (const u32 silent : SILENT_ORDERS)
        if (order == silent) return;
    const u32 shown = find_clip(unit_type::moves(unit::type(one)), 0, moveset::ORDER);
    if (!shown) return;
    for (u32 part = 0; part < unit::PARTS; part++) {
        unit::clip.set(one, part, shown);
        unit::walk.set(one, part, 0);
        unit::frame.set(one, part, clip::first(shown));
        unit::frame_first.set(one, part, clip::first(shown));
        unit::frame_last.set(one, part, clip::last(shown));
    }
}

} // namespace models
