// map_names.h - what the maps of the battles are called (map_names.cpp)
#pragma once
#include <string>

std::string name_of_disc_map(int map, int language); // language: hd_language(); empty: it is no map of a battle's
std::string in_two_lines(std::string name);          // a long name with '\n' where it splits best
