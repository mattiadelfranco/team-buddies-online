// sent_units.h - the units that a battle's rules send (sent_units.cpp)
#pragma once
#include "rec.h"
#include <set>

std::set<u32> types_sent_by_rules();                 // the types of unit that the rules of the battle about to start send
