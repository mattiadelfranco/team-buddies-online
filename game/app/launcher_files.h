// launcher_files.h - what the launcher asks of the game in a run without a window, as files; and what it is told of the toys
#pragma once
#include <string>

// --map-pictures DIR, for the choice of a map: each map from above, map_<row>.png and custom_<id>.png, and as a battle there
// looks, cover_<row>.png and cover_custom_<id>.png (a level's own loading picture). The game's maps are our photographs of the HD
// look (hd/maps-above.png and hd/map-covers.png), nothing of the disc's. The toys, toy_<number>.png; and battles.txt,
// what a running game tells the launcher of the battles and the toys. -> how many pictures
int launcher_map_pictures(const std::string& folder);

// --editor-data DIR, for the level editor: the files of the disc that it reads, as they are, in DIR/estratto, and which disc
// it is in DIR/disc.txt; without a disc, ours. -> how many
int launcher_editor_data(const std::string& folder);
// --editor-data-ours DIR: with a disc or without, in DIR/estratto/files, those that the battles have, made of our texts
int launcher_editor_data_of_ours(const std::string& folder);

// Three lines, "" when the disc's files do not read as expected. "TBTOYS 1 a,b,..|..;0:n;1:n;..;48:a,b,..": what each of the 25
// choices of toys builds (for each pile the toy of the red crates, then of the blue ones), then each map's own, one of those
// choices or a custom level's piles. "TBNAMES 1 0Name|1Name..": the 180 toys, the kind of each (0 power-up, 1 vehicle,
// 2 weapon, 3 Buddy; 0 too for a Buddy that no crate can give) and its name in English. The third is launcher_toy_facts() (toy_facts.h)
std::string launcher_toys();
