// numbers_test.cpp - test harness: the numbers that the converter took out of the disc's programs (game/data/numbers.h) beside
// those programs in memory, which the game's own routines still read. If they part, the two halves of the game play by other
// numbers. It goes when the programs do.
#include "game/console/psx.h"
#include "game/data/buddy_numbers.h"
#include "game/data/crate_numbers.h"
#include "game/data/effect_numbers.h"
#include "game/data/map_numbers.h"
#include "game/data/match_numbers.h"
#include "game/data/mind_numbers.h"
#include "game/data/model_numbers.h"
#include "game/data/sound_numbers.h"
#include "game/data/team_numbers.h"
#include "game/data/vehicle_numbers.h"
#include "game/data/weapon_numbers.h"
#include "game/recompiled/region.h"

namespace {

template <typename Number> Number in_memory(u32 at) {
    if (sizeof(Number) == 1) return (Number)mem_read8(at);
    if (sizeof(Number) == 2) return (Number)mem_read16(at);
    return (Number)mem_read32(at);
}

template <typename Number, size_t COUNT> void compare(const char* name, const Number (&ours)[COUNT], u32 address) {
    for (u32 i = 0; i < COUNT; i++) {
        const Number theirs = in_memory<Number>(address + (u32)sizeof(Number) * i);
        if (ours[i] != theirs) fatal("numbers test: %s, place %u: %lld in the file, %lld in the program", name, i, (long long)ours[i], (long long)theirs);
    }
}

template <typename Number> void compare(const char* name, const Number& ours, u32 address) {
    const Number row[1] = {ours};
    compare(name, row, address);
}

} // namespace

// bench.cpp, before the first step it looks at
void numbers_test() {
    const MindNumbers& minds = mind_numbers();
    compare("senses_of_time", minds.senses_of_time, ra(0x8010E664u));
    compare("item_after", minds.item_after, ra(0x800B9B60u));
    compare("sounds_to_say", minds.sounds_to_say, ra(0x8010E69Cu));
    const CrateNumbers& crates = crate_numbers();
    compare("pile_of_sides", crates.pile_of_sides, ra(0x80118A84u));
    compare("sides_of_item", crates.sides_of_item, ra(0x80118ADCu));
    compare("sides_of_black", crates.sides_of_black, ra(0x80118B28u));
    compare("pile_of_black", crates.pile_of_black, ra(0x800B57F4u));
    const MatchNumbers& match = match_numbers();
    compare("beside_meeting", match.beside_meeting, ra(0x80053470u));
    compare("folders_with_dress", model_numbers().folders_with_dress, ra(0x800BD8C0u));
    compare("colour_of_flash", model_numbers().colour_of_flash, ra(0x800BCB74u));
    const VehicleNumbers& vehicles = vehicle_numbers();
    compare("frames_of_move", vehicles.frames_of_move, ra(0x80119858u));
    compare("walker_parts", vehicles.walker_parts, ra(0x80119884u));
    compare("boss_parts", vehicles.boss_parts, ra(0x801198A0u));
    compare("leg_points", vehicles.leg_points, ra(0x80119818u));
    compare("thrown_from", vehicles.thrown_from, ra(0x800C7404u));
    compare("thrown_by", vehicles.thrown_by, ra(0x800C740Cu));
    compare("middle_of_aeroplane", vehicles.middle_of_aeroplane, ra(0x800C6EC4u));
    compare("middle_of_walker", vehicles.middle_of_walker, ra(0x800C717Cu));
    compare("middle_of_boss", vehicles.middle_of_boss, ra(0x800C73FCu));
    compare("unshielded_sides", vehicles.unshielded_sides, ra(0x800C7264u));
    compare("unshielded_middle", vehicles.unshielded_middle, ra(0x800C726Cu));
    const SoundNumbers& sounds = sound_numbers();
    compare("group_of_weapon", sounds.group_of_weapon, ra(0x80047890u));
    compare("people_of_colour", sounds.people_of_colour, ra(0x80047978u));
    const WeaponNumbers& weapons = weapon_numbers();
    compare("sparks_from_boss", weapons.sparks_from_boss, ra(0x800C7A58u));
    compare("sparks_to_boss", weapons.sparks_to_boss, ra(0x800C7A60u));
    const BuddyNumbers& buddies = buddy_numbers();
    compare("middle_of_body", buddies.middle_of_body, ra(0x80051DB4u));
    compare("feet_down", buddies.feet_down, ra(0x8005196Cu));
    compare("colour_of_debris", buddies.colour_of_debris, ra(0x800B28F0u));
    compare("footings", buddies.footings, ra(0x800BD918u));
    compare("surprises", buddies.surprises, ra(0x800B29F8u));
    const MapNumbers& map = map_numbers();
    compare("sides_of_parted_body", map.sides_of_parted_body, ra(0x80053E24u));
    compare("middle_of_hidden_crate", map.middle_of_hidden_crate, ra(0x80053E2Cu));
    compare("sun_towards", map.sun_towards, ra(0x800B57D8u));
    compare("sun_colour", map.sun_colour, ra(0x800B57D0u));
    compare("shade", map.shade, ra(0x800B57E0u));
    compare("orders_of_four", team_numbers().orders_of_four, ra(0x800B580Cu));
    compare("orders_of_two", team_numbers().orders_of_two, ra(0x800B586Cu));
    for (u32 i = 0; i < EffectNumbers::PUFFS; i++) {
        const PuffCourse& puff = effect_numbers().puffs[i];
        const u32 row = ra(0x800BC90Cu) + 24 * i;
        compare("puffs, size", (u16)puff.size, row);
        compare("puffs, colour", puff.colour, row + 4);
        compare("puffs, rise", (u16)puff.rise, row + 8);
        const s32 grows[] = {puff.last_size, puff.size_step};
        compare("puffs, growth", grows, row + 12);
        compare("puffs, colour_loss", puff.colour_loss, row + 20);
    }
    for (u32 i = 0; i < EffectNumbers::FLASHES; i++) {
        const FlashCourse& flash = effect_numbers().flashes[i];
        const u32 numbers[] = {flash.brightens, flash.lasts, flash.gain, flash.loss};
        compare("flashes", numbers, ra(0x800BC8CCu) + 16 * i);
    }
    plog("numbers test: the files and the programs agree\n");
}
