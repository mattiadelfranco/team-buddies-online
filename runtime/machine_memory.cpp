// machine_memory.cpp - the battle's part of the memory: all that the game uses but for the machine's places, named here.
#include "machine_memory.h"
#include "region.h"
#include "teams.h"
#include <algorithm>

namespace {

struct Range { u32 from, to; };                      // addresses; `to` is not in it

// The random numbers' seed lies among the libraries' own words and is the battle's.
constexpr u32 LIBRARIES = ra(0x80010000u), RANDOM_SEED = ra(0x80013EE0u), LIBRARIES_END = ra(0x80038F80u);

constexpr Range MACHINE[] = {
    {0x80000000u, 0x8000A000u},                      // the console's kernel; six.cpp keeps things of the battle after it
    {LIBRARIES, RANDOM_SEED},
    {RANDOM_SEED + 4, LIBRARIES_END},
    {ra(0x80043D0Cu), ra(0x80043D0Cu) + 4},          // times of the vblanks and of the pictures
    {ra(0x80048A4Cu), ra(0x80048A4Cu) + 8},
    {ra(0x80048A80u), ra(0x80048A80u) + 4},
    // the drawing, measured for the scene and for the HUD: the edges are wider than what is written
    {ra(0x80049050u), ra(0x80049200u)},              // the two pictures: their state, where the next command goes
    {ra(0x8004D950u), ra(0x8004FA00u)},              // lists of what is drawn
    {ra(0x800514B4u), ra(0x800514BCu)},
    {ra(0x80051940u), ra(0x80051960u)},              // letters and figures
    {ra(0x8011A000u), ra(0x80168000u)},              // the drawing commands of both pictures
};

// What the game itself uses in a battle on any map of its own (ours_check.cpp)
constexpr Range BY_THE_GAME = {0x80000000u, 0x80400000u};
// The stack, which grows down from there, and the port's own memory
constexpr u32 STACK_BYTES = 0x10000;
constexpr Range STACK_AND_PORT = {PORT_RAM - STACK_BYTES, 0x80000000u + RAM_BYTES};

// The panels of a view count up to the numbers they show, and its big word how long it has been there: the picture does it
Range counted_by_picture(u32 a_view) { return {a_view + view::PANELS, a_view + view::SIZE}; }

std::vector<Range> machine_ranges() {
    std::vector<Range> ranges(std::begin(MACHINE), std::end(MACHINE));
    for (u32 i = 0; i < setup::views(MATCH_SETUP); i++) ranges.push_back(counted_by_picture(view_at(i)));
    std::sort(ranges.begin(), ranges.end(), [](const Range& a, const Range& b) { return a.from < b.from; });
    return ranges;
}

void add(std::vector<MemoryPart>& parts, u32 from, u32 to) {
    if (from < to) parts.push_back({from & RAM_MASK, to - from});
}

}  // namespace

std::vector<MemoryPart> battle_memory() {
    std::vector<MemoryPart> parts;
    u32 from = BY_THE_GAME.from;
    for (const Range& machine : machine_ranges()) {
        add(parts, from, machine.from);
        from = machine.to;
    }
    add(parts, from, BY_THE_GAME.to);
    add(parts, STACK_AND_PORT.from, STACK_AND_PORT.to);
    return parts;
}
