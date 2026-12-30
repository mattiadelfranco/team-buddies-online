// map_dates.h - when each of the player's maps came to this PC, and when it was last played: the date of its file says neither.
// maps/dates.txt, a line per map: "<made> <last played> <id>", in seconds since 1970, 0 never. The window's thread only.
#pragma once
#include <string>

namespace map_dates {

struct Dates { long long made = 0, played = 0; };

void load(const std::wstring& maps_folder);
Dates of(const std::string& id, long long file_date); // a map not seen before was made, or downloaded, when its file was
void played_now(const std::string& id);
void forget(const std::string& id);                   // removed: if it comes back, it is a new one

} // namespace map_dates
