// order_of_bases.h - which base, with its pad, each team of a battle gets.
#pragma once
#include "game/battle/memory/pad_table.h"
#include <array>
#include <optional>

using OrderOfBases = std::array<u8, PAD_PLACES>;     // by the team's number, the number of its base

constexpr OrderOfBases each_its_own() {
    OrderOfBases order{};
    for (u32 i = 0; i < PAD_PLACES; i++) order[i] = (u8)i;
    return order;
}

// Online and on a level that says where its teams start: the order that counts there, from the one that the battle drew. None:
// each team gets the base of its number, and the house and the sign beside it keep their colour (six.cpp)
std::optional<OrderOfBases> bases_online(const std::optional<OrderOfBases>& drawn);
