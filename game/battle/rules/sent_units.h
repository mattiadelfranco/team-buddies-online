// sent_units.h - the units that a battle's rules send (sent_units.cpp)
#pragma once
#include "game/recompiled/rec.h"
#include <set>

std::set<u32> types_sent_by_rules();                 // the types of unit that the rules of the battle about to start send
std::set<u32> vehicles_brought_by_rules();           // and the vehicles
