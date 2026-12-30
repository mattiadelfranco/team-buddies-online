// toy_facts.h - what the launcher tells of a toy where one is chosen: how strong it is beside the others of its kind, and what is
// special about it. It comes from the numbers the battles go by (values/, models/).
#pragma once
#include <string>

// "TBFACTS 1 " and the 180 toys, a | between them, each "signs,level,level,level,count,better". signs: ToySign (launcher/services/online.h has
// the same), added up. A level goes from 1, the least of its kind, to 5, the most; 0: there is nothing to tell.
//   a weapon: the damage of a shot, how often it shoots, how far; count: its shots, -1 they never end
//   a vehicle: life, speed, the damage of its weapon's shot; count: its seats
//   a Buddy: life, speed, the strength of its bare hands; count 0
// better: the toy that is its better version, -1 there is none. A power-up has nothing
std::string launcher_toy_facts();
