// map_dates.cpp - see map_dates.h.
#include "map_dates.h"
#include "launcher/ui/plat.h"
#include <cstdio>
#include <map>

namespace map_dates {

static std::map<std::string, Dates> s_dates; // by the map's id
static std::wstring s_file;

static void save() {
    FILE* f = plat::open_file(s_file, "wb");
    if (!f) return; // a folder that can't be written: the order is by the files' dates
    for (const auto& [id, dates] : s_dates) fprintf(f, "%lld %lld %s\n", dates.made, dates.played, id.c_str());
    fclose(f);
}

void load(const std::wstring& maps_folder) {
    s_dates.clear();
    s_file = maps_folder + L"dates.txt";
    FILE* f = plat::open_file(s_file, "rb");
    if (!f) return;
    char line[512], id[401];
    Dates dates;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "%lld %lld %400[^\r\n]", &dates.made, &dates.played, id) == 3) s_dates[id] = dates;
    fclose(f);
}

Dates of(const std::string& id, long long file_date) {
    const auto [it, is_new] = s_dates.try_emplace(id, Dates{file_date, 0});
    if (is_new) save();
    return it->second;
}

void played_now(const std::string& id) {
    const long long now = plat::now_seconds();
    s_dates.try_emplace(id, Dates{now, 0}).first->second.played = now;
    save();
}

void forget(const std::string& id) {
    if (s_dates.erase(id)) save();
}

} // namespace map_dates
