// scene_buddies.cpp - what is drawn of a Buddy and where (scene_buddies.h). The game decides the same as it draws: ENG 80097B58,
// and ENG 8009916C for the second model.
#include "scene_buddies.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/weapons.h"

namespace scene {
namespace {

using Pieces = std::vector<BuddyPiece>;

// What all Buddies share, each place -> its figure. Those that are worn are read in this order (level_start.cpp)
const u32 WORN_FIGURES = ra(0x800BC228u), BINOCULARS_FIGURE = ra(0x80119AFCu);
enum WornFigure : u32 { JET_PACK, GOGGLES, SKATES, ROCKET_BOOTS, FAST_BOOTS };

u32 worn_figure(WornFigure which) { return mem_read32(WORN_FIGURES + which * 4); }
u32 mesh_of(u32 its_figure) { return model::mesh(figure::model(its_figure)); }
u32 part_of(u32 its_mesh, u32 number) { return mesh::parts(its_mesh) + number * mesh_part::SIZE; }

void add(Pieces& pieces, BuddyPiece::Of of, u32 its_mesh, u32 number, const Place& place) {
    const u32 part = part_of(its_mesh, number);
    if (mem_read32(mesh_part::polygons(part))) pieces.push_back({of, number, part, place});
}

// These have no model of their own: what the game keeps as theirs is the whole model of who has them
bool comes_out_of_body(u32 the_weapon) { return weapons::is_part_of_body(weapons::number_of(the_weapon)); }

bool is_barrel(u32 the_weapon) { return weapon::number(weapon::type(the_weapon)) == weapons::ARMAGEDDON_BARREL; }

// ---------------------------------------------------------------- what it holds
// In its hands, or on its body as the Armageddon barrel is
struct Held {
    u32 its_mesh = 0;                              // 0: nothing that is drawn
    u32 part_in_hand = 0;
    bool is_in_hand = false;
    bool is_on_body = false;                       // and nothing is seen of the body itself
};

// Its move leaves the weapon out of its hand: it throws, strikes, cheers, or has just put it away
bool move_hides_weapon(u32 buddy) {
    constexpr u16 GAIT_HIDES = 0xE0;               // of gait::flags; which moves these are is not known
    constexpr u16 CLIP_HIDES = clip::VICTORY | clip::ORDER, CLIP_HIDES_EMPTY = clip::KICK | clip::IDLE | clip::CELEBRATE;
    if (const u32 walk = unit::walk(buddy, unit::UPPER); walk && gait::flags(walk) & GAIT_HIDES) return true;
    const u32 move = unit::clip(buddy, unit::UPPER);
    if (!move) return false;
    const u16 flags = clip::flags(move);
    return flags & CLIP_HIDES || (flags & CLIP_HIDES_EMPTY && !(flags & clip::WITH_WEAPON));
}

bool looks_through_binoculars(u32 buddy) {
    const u32 move = unit::clip(buddy, unit::UPPER);
    if (!move || move_hides_weapon(buddy)) return false;
    return unit::state_flags(buddy) & unit::LOOKS_ABOUT || clip::flags(move) & clip::LOOKOUT;
}

Held held_by(u32 buddy) {
    constexpr u32 HAND_WITH_BINOCULARS = 1;
    Held held;
    if (looks_through_binoculars(buddy)) {
        held.its_mesh = mesh_of(mem_read32(BINOCULARS_FIGURE));
        held.part_in_hand = unit::striking_bones(buddy, HAND_WITH_BINOCULARS);
        held.is_in_hand = true;
    }
    const u32 the_weapon = unit::in_hand(buddy);
    if (!the_weapon || comes_out_of_body(the_weapon)) return held;
    held.is_on_body = is_barrel(the_weapon);
    if (held.is_in_hand || !(weapon::flags(the_weapon) & weapon::SHOWN || held.is_on_body)) return held;
    const bool hands_are_full = unit::carries(buddy) || unit::grabbed(buddy);
    held.its_mesh = mesh_of(weapon::model(the_weapon));
    held.part_in_hand = weapon::right_palm(the_weapon);
    held.is_in_hand = unit::target(buddy) || !(move_hides_weapon(buddy) || hands_are_full);
    return held;
}

// ---------------------------------------------------------------- what it wears
u32 boots_of(u32 buddy) {                          // -> their figure, 0 its own feet are seen
    switch (powerup_slot(buddy, toy::ROCKET_BOOTS, toy::HEAVY_BOOTS, toy::FISHY)) {
    case toy::ROCKET_BOOTS: return worn_figure(ROCKET_BOOTS);
    case toy::HEAVY_BOOTS: return worn_figure(SKATES);
    case toy::FISHY: return worn_figure(FAST_BOOTS);
    }
    return 0;
}

// On its head or its back; a weapon that is worn on the back takes the place of the jet pack
u32 worn_on_body(u32 buddy, const Held& held) {    // -> its figure, 0 nothing
    const u32 worn = powerup_slot(buddy, toy::SUPER_VISION, toy::JET_PACK);
    if (worn == toy::SUPER_VISION) return worn_figure(GOGGLES);
    if (worn != toy::JET_PACK) return 0;
    const bool back_is_taken = held.its_mesh && mem_read32(mesh_part::polygons(part_of(held.its_mesh, 0)));
    return back_is_taken ? 0 : worn_figure(JET_PACK);
}

// ---------------------------------------------------------------- the parts, from the hands down
void add_arms(Pieces& pieces, u32 buddy, const UnitPose& pose, const Held& held) {
    const u32 own_mesh = mesh_of(unit::skeleton(buddy));
    for (u32 bone = RIGHT_PALM; bone <= LEFT_FINGERS; bone++) add(pieces, BuddyPiece::ITS_OWN, own_mesh, bone, pose.of_own(bone));
    if (!held.its_mesh || !held.is_in_hand) return;
    add(pieces, BuddyPiece::HELD, held.its_mesh, held.part_in_hand, pose.of(RIGHT_PALM, part_of(held.its_mesh, held.part_in_hand)));
}

void add_body(Pieces& pieces, u32 buddy, const UnitPose& pose, const Held& held) {
    const auto on_body = [&](BuddyPiece::Of of, u32 its_mesh) { add(pieces, of, its_mesh, 0, pose.of(BODY_BONE, part_of(its_mesh, 0))); };
    if (held.its_mesh) on_body(BuddyPiece::HELD, held.its_mesh);
    if (!held.is_on_body) on_body(BuddyPiece::ITS_OWN, mesh_of(unit::skeleton(buddy)));
    if (const u32 worn = worn_on_body(buddy, held)) on_body(BuddyPiece::WORN, mesh_of(worn));
}

void add_legs(Pieces& pieces, u32 buddy, const UnitPose& pose) {
    const u32 boots = boots_of(buddy);
    const u32 its_mesh = mesh_of(boots ? boots : unit::skeleton(buddy));
    for (u32 bone = LEFT_HEEL; bone <= RIGHT_TOES; bone++)
        add(pieces, boots ? BuddyPiece::WORN : BuddyPiece::ITS_OWN, its_mesh, bone, pose.of(bone, part_of(its_mesh, bone)));
}

// ---------------------------------------------------------------- the second model of a type
bool shows_second_model(u32 buddy) {
    constexpr u32 NINJA = 33, ENEMY_NINJA = 37, MEDIC = 3, ENEMY_MEDIC = 41;
    const u32 its_type = unit::type(buddy);
    if (!unit_type::second_figure(its_type)) return false;
    switch (unit_type::number(its_type)) {
    case NINJA: case ENEMY_NINJA: {                // its sword, while it strikes with it
        const u32 move = unit::clip(buddy, unit::UPPER);
        return move && (clip::flags(move) & (clip::KICK | clip::WITH_WEAPON)) == clip::KICK;
    }
    case MEDIC: case ENEMY_MEDIC: return !unit::grabbed(buddy);
    }
    return true;
}

void add_second_model(Pieces& pieces, u32 buddy, const UnitPose& pose) {
    if (!shows_second_model(buddy)) return;
    const u32 its_mesh = mesh_of(unit_type::second_figure(unit::type(buddy)));
    for (s32 part = 0; part < mesh::part_count(its_mesh); part++)
        add(pieces, BuddyPiece::BESIDE, its_mesh, (u32)part, pose.of_second_model((u32)part, part_of(its_mesh, (u32)part)));
}

} // namespace

bool is_buddy(u32 a_unit) { return moveset::body_sort(unit_type::moves(unit::type(a_unit))) == moveset::BUDDY_BODY; }

bool holds_in_hand(u32 buddy) {
    const Held held = held_by(buddy);
    return held.its_mesh && held.is_in_hand;
}

std::vector<BuddyPiece> pieces_of_buddy(u32 buddy) {
    Pieces pieces;
    const UnitPose pose(buddy);
    const Held held = held_by(buddy);
    const u32 shown = unit::state_flags(buddy);
    if (shown & unit::ARMS_SHOWN) add_arms(pieces, buddy, pose, held);
    if (shown & unit::HEAD_SHOWN) add_body(pieces, buddy, pose, held);
    if (shown & unit::LEGS_SHOWN) add_legs(pieces, buddy, pose);
    add_second_model(pieces, buddy, pose);
    return pieces;
}

float shadow_of_buddy(u32 buddy) {
    constexpr float WIDTH = 300, SWOLLEN_FOR_ONE_MORE = 16;
    const bool is_flat = unit::lean(buddy, unit::LEAN_UP) < 0;
    if (unit::vehicle(buddy) || is_flat || !(unit::state_flags(buddy) & unit::HEAD_SHOWN)) return 0;
    return WIDTH + unit::swollen(buddy) / SWOLLEN_FOR_ONE_MORE;
}

} // namespace scene
