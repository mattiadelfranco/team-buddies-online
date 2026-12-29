// battle_memory.cpp - see battle_memory.h
#include "battle_memory.h"
#include "battle_storage.h"

namespace {

// The stack grows down from the port's own memory, which is the last
constexpr u32 STACK_BYTES = 0x10000;
constexpr u32 STACK = (PORT_RAM & RAM_MASK) - STACK_BYTES;

// Nothing is taken from the top in a battle, and the end of what is taken from below does not move from the first step to
// the last: larger maps and the Extended limits only put it higher
u32 end_of_taken() { return battle_storage::free_space().from & RAM_MASK; }

}  // namespace

std::array<MemoryPart, 2> battle_memory() {
    return {{{0, end_of_taken()}, {STACK, RAM_BYTES - STACK}}};
}

MemoryPart memory_nobody_took() {
    const u32 from = end_of_taken();
    return {from, STACK - from};
}
