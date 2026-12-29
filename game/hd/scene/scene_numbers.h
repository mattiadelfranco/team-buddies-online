// scene_numbers.h - the seconds that a view shows over what is about to end: an Armageddon barrel, a ball or a crate that does not
// last, an animal whose fuse burns. They are written with the battle's other words (hd_words.cpp)
#pragma once
#include "game/menus/hd_front.h"
#include "scene.h"
#include <vector>

namespace scene {

std::vector<NumberOver> numbers_over_things(const Scene& scene);

}
