// numbers_test.cpp - test harness: the numbers that the converter took out of the disc's programs (game/data/numbers.h) beside
// those programs in memory, which the game's own routines still read. If they part, the two halves of the game play by other
// numbers. It goes when the programs do.
#include "game/console/psx.h"
#include "game/data/crate_numbers.h"
#include "game/data/match_numbers.h"
#include "game/data/mind_numbers.h"
#include "game/data/model_numbers.h"
#include "game/data/vehicle_numbers.h"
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
    compare("seconds_of_silence", match.seconds_of_silence, ra(0x8004788Cu));
    compare("phrases", match.phrases, ra(0x800478ECu));
    compare("beside_meeting", match.beside_meeting, ra(0x80053470u));
    compare("folders_with_dress", model_numbers().folders_with_dress, ra(0x800BD8C0u));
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
    plog("numbers test: the files and the programs agree\n");
}
