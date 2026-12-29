// level_of_ours_check.cpp - levels made without the disc's data (shared/level_of_ours.h), from .tbmap files that were made with it. Of
// each: the game takes it, nothing changes when it is made so again, and none of the disc's dots, colours and faces are left.
//   level_of_ours_check [--out FOLDER] FILE.tbmap...      FOLDER: the level.bind of each goes there
#include "shared/ground/known_tiles.h"
#include "shared/ground/ground_sheet.h"
#include "shared/ground/tile_drawing.h"
#include "shared/level_of_ours.h"
#include "shared/measures.h"
#include <cstdio>
#include <fstream>
#include <iterator>

using Bytes = std::vector<uint8_t>;

static Bytes read(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return Bytes((std::istreambuf_iterator<char>(file)), {});
}

// what is wrong with it; "" nothing
static std::string disc_data_in(const Bytes& level) {
    std::vector<std::pair<std::string, Bytes>> files;
    if (!tbmap::read_bind(level, files)) return "not a level";
    ground::PictureSheet sheet;
    if (!ground::read_sheet(files[0].second, sheet)) return "no pictures";
    for (const ground::TileDots& dots : sheet.pictures) {
        const ground::KnownTiles known = ground::known_tiles_of(ground::hash_of(dots));
        if (known.begin() != known.end()) return "a picture of the disc's ground";
    }
    std::string wrong;
    for (size_t i = 1; i < files.size(); i++)
        if (measures::is_bind(files[i].second)) measures::with_parts_changed(files[i].second, [&](measures::Part& part) {
            const bool is_model = part.ends_with(".LOD");
            if (is_model && measures::half(part.bytes, measures::model::MARK) != measures::model::MEASURED) wrong = "the shape of " + part.name;
            if (!is_model && measures::word(part.bytes, 0) != measures::picture::MEASURED) wrong = "the picture " + part.name;
        });
    return wrong;
}

static std::string check(const std::string& path, Bytes& level, level_of_ours::Made& made) {
    tbmap::Map map;
    std::string err;
    if (!tbmap::parse(read(path), path, map, err)) return "cannot be read: " + err;
    level = map.level;
    if (!level_of_ours::of(map.level, map.textures, made, err)) return err;
    if (!tbmap::check_level(made.level, err)) return "the game would not take it: " + err;
    level_of_ours::Made again;
    if (!level_of_ours::of(made.level, made.pictures, again, err)) return "not a second time: " + err;
    if (again.level != made.level || again.pictures != made.pictures || again.left_out) return "another one the second time";
    return disc_data_in(made.level);
}

int main(int count, char** words) {
    std::string out;
    int bad = 0, seen = 0;
    for (int i = 1; i < count; i++) {
        if (std::string(words[i]) == "--out" && i + 1 < count) { out = words[++i]; continue; }
        const std::string path = words[i];
        Bytes level;
        level_of_ours::Made made;
        const std::string wrong = check(path, level, made);
        seen++;
        if (!wrong.empty()) {
            printf("WRONG %s: %s\n", path.c_str(), wrong.c_str());
            bad++;
            continue;
        }
        const std::string name = path.substr(path.find_last_of('/') + 1);
        printf("%s: %zu bytes, %zu before, %zu pictures, %d left out\n", name.c_str(), made.level.size(), level.size(), made.pictures.size(), made.left_out);
        if (!out.empty()) std::ofstream(out + "/" + name + ".bind", std::ios::binary).write((const char*)made.level.data(), (std::streamsize)made.level.size());
    }
    printf("%d levels, %d wrong\n", seen, bad);
    return bad || !seen;
}
