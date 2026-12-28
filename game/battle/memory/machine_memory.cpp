// machine_memory.cpp - the battle's part of the memory: all that the game uses but for the machine's places, named here.
#include "machine_memory.h"
#include "game/battle/maths/random_numbers.h"
#include "game/recompiled/region.h"
#include "game/battle/teams/teams.h"
#include <algorithm>

namespace {

struct Range { u32 from, to; };                      // addresses; `to` is not in it

// Some pointers of the game leave out the bit that all the addresses here have
constexpr u32 whole_address(u32 pointer) { return 0x80000000u | pointer; }

// The random numbers' seed lies among the libraries' own words and is the battle's.
constexpr u32 LIBRARIES_END = ra(0x80038F80u);
using maths::RANDOM_SEED;

constexpr Range MACHINE[] = {
    {0x80000000u, 0x8000A000u},                      // the console's kernel. Six teams have their bases and more after it (six.cpp)
    {0x8000D000u, RANDOM_SEED},                      // the stack of the interrupts (bios.cpp), and from 80010000 the libraries
    {RANDOM_SEED + 4, LIBRARIES_END},
    {ra(0x80043CFCu), ra(0x80043D10u)},              // which of the two pictures is being made, and where its commands begin
    {ra(0x800478FCu), ra(0x80047900u)},              // the music: how long the songs of its file are,
    {ra(0x80047960u), ra(0x80047972u)},              // what the CD was asked for, and what it answered
    {ra(0x80048A48u), ra(0x80048A84u)},
    {ra(0x8004A658u), ra(0x8004A65Au)},              // how long the song is when its file does not say
    {ra(0x80049050u), ra(0x80049198u)},              // the two pictures: their state, where the next command goes, the vblanks
    {ra(0x8004CCD8u), ra(0x8004CD2Cu)},              // the pads as they answer, and what their motors are told
    {ra(0x8004CEB8u), ra(0x8004CED8u)},              // which pads there are
    {ra(0x8004D950u), ra(0x80051954u)},              // the drawing commands put in order, 2048 rows of them
};

// The program and what was taken from below for this battle. Nothing is taken from the top in one, and its end does not move
// from the first step to the last: larger maps and the Extended limits only put it higher
Range by_the_game() {
    const u32 TAKEN_TO = ra(0x80046F70u);            // -> the first byte that nobody has taken from below
    return {0x80000000u, whole_address(mem_read32(TAKEN_TO))};
}

// The stack, which grows down from the port's own memory, and that memory
constexpr u32 STACK_BYTES = 0x10000;
constexpr Range STACK_AND_PORT = {PORT_RAM - STACK_BYTES, 0x80000000u + RAM_BYTES};

// The panels of a view count up to the numbers they show, and the picture does it
Range counted_by_picture(u32 a_view) { return {a_view + view::PANELS, view::word_picture.at(a_view)}; }

// The drawing commands of both pictures, one after the other, in the space the game took for them when the battle was loaded
Range drawing_commands() {
    const u32 FIRST = ra(0x80043D00u), BYTES_OF_ONE = ra(0x80049084u), PICTURES = 2;
    const u32 from = whole_address(mem_read32(FIRST));
    return {from, from + mem_read32(BYTES_OF_ONE) * PICTURES};
}

template <class T> Range place_of(const Field<T>& field, u32 record) { return {field.at(record), field.at(record) + (u32)sizeof(T)}; }

// What the picture notes in the parts of the models that were loaded with the battle
void add_notes_in_models(std::vector<Range>& ranges) {
    const u32 MODEL_COUNT = ra(0x800C05D4u), MODELS = ra(0x800C05D8u);   // u16; -> each model, 0 none
    for (u32 i = 0; i < mem_read16(MODEL_COUNT); i++) {
        const u32 a_model = mem_read32(MODELS + i * 4);
        for (u32 k = 0; a_model && k < model::mesh_count(a_model); k++) {
            const u32 a_mesh = model::mesh_at(a_model, k), parts = whole_address(mesh::parts(a_mesh));
            for (s32 number = 0; number < mesh::part_count(a_mesh); number++) {
                const u32 part = parts + (u32)number * mesh_part::SIZE;
                ranges.push_back(place_of(mesh_part::picture_begins, part));
                ranges.push_back(place_of(mesh_part::tint, part));
                ranges.push_back(place_of(mesh_part::plain_command, part));
            }
        }
    }
}

std::vector<Range> machine_ranges() {
    std::vector<Range> ranges(std::begin(MACHINE), std::end(MACHINE));
    ranges.push_back(drawing_commands());
    for (u32 i = 0; i < setup::views(MATCH_SETUP); i++) ranges.push_back(counted_by_picture(view_at(i)));
    for (u32 i = 0; i < crates_most(); i++) ranges.push_back(place_of(crate::parachute_y, crates_at() + i * crate::SIZE));
    add_notes_in_models(ranges);
    std::sort(ranges.begin(), ranges.end(), [](const Range& a, const Range& b) { return a.from < b.from; });
    return ranges;
}

void add(std::vector<MemoryPart>& parts, u32 from, u32 to) {
    if (from < to) parts.push_back({from & RAM_MASK, to - from});
}

// What `whole` has besides the machine's ranges, which are in order
void add_all_but(std::vector<MemoryPart>& parts, const Range& whole, const std::vector<Range>& machine) {
    u32 from = whole.from;
    for (const Range& range : machine) {
        add(parts, from, std::min(range.from, whole.to));
        from = std::max(from, range.to);
    }
    add(parts, from, whole.to);
}

}  // namespace

std::vector<MemoryPart> battle_memory() {
    const std::vector<Range> machine = machine_ranges();
    std::vector<MemoryPart> parts;
    add_all_but(parts, by_the_game(), machine);
    add_all_but(parts, STACK_AND_PORT, machine);
    return parts;
}

MemoryPart memory_nobody_took() {
    const u32 from = by_the_game().to;
    return {from & RAM_MASK, STACK_AND_PORT.from - from};
}
