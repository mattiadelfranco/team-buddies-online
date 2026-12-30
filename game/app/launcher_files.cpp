// launcher_files.cpp - see launcher_files.h
#include "launcher_files.h"
#include "game/battle/items/toy_names.h"
#include "game/battle/map/level_gen.h"
#include "game/battle/match/battle_list.h"
#include "game/console/psx.h"
#include "game/data/archive.h"
#include "game/data/custom_levels.h"
#include "game/data/disc_files.h"
#include "game/data/disc_image.h"
#include "game/data/drawn_level.h"
#include "game/data/made_maps.h"
#include "game/data/the_disc.h"
#include "game/data/values_folder.h"
#include "game/hd/ground/hd_world.h"
#include "game/hud/hud_hd.h"
#include "shared/files.h"
#include "shared/tbmap.h"
#include <algorithm>
#include <fstream>
#include <iterator>

namespace {

using tbmap::Image;

bool write_file(const std::string& path, const void* bytes, size_t count) {
    FILE* const file = fopen(path.c_str(), "wb");
    if (!file) return false;
    const bool whole = fwrite(bytes, 1, count, file) == count;
    return fclose(file) == 0 && whole;
}

bool write_png(const std::string& path, const Image& picture) {
    const std::vector<u8> png = tbmap::png_write(picture);
    return write_file(path, png.data(), png.size());
}

// ---------------------------------------------------------------- the pictures
u32 from_15_bits(u32 colour) {
    const auto part = [&](int at) { return ((colour >> at) & 31) * 255 / 31; };
    return part(0) | part(5) << 8 | part(10) << 16 | 0xFF000000u;
}

// Smaller: each dot is the mean of those it stands for
Image scaled(const Image& from, int w, int h) {
    Image to;
    to.w = w;
    to.h = h;
    to.rgba.reserve((size_t)w * h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const int left = x * from.w / w, right = std::max(left + 1, (x + 1) * from.w / w);
            const int top = y * from.h / h, bottom = std::max(top + 1, (y + 1) * from.h / h);
            u32 red = 0, green = 0, blue = 0;
            for (int row = top; row < bottom; row++)
                for (int column = left; column < right; column++) {
                    const u32 dot = from.rgba[(size_t)row * from.w + column];
                    red += dot & 255;
                    green += dot >> 8 & 255;
                    blue += dot >> 16 & 255;
                }
            const u32 dots = (u32)((right - left) * (bottom - top));
            to.rgba.push_back(red / dots | (green / dots) << 8 | (blue / dots) << 16 | 0xFF000000u);
        }
    return to;
}

// A custom level's
bool write_overview(const std::vector<u8>& level, const std::string& path) {
    LevelPicture above;
    std::string error;
    if (!level_overview(level, above, error)) { plog("map pictures: %s: %s\n", path.c_str(), error.c_str()); return false; }
    Image picture;
    picture.w = above.w;
    picture.h = above.h;
    for (const u16 dot : above.dots) picture.rgba.push_back(from_15_bits(dot));
    return write_png(path, scaled(picture, 160, 120));
}

bool write_cover(const Image& picture, const std::string& path) {
    return picture.w > 0 && picture.h > 0 && write_png(path, scaled(picture, 160, 128));
}

// Our own photographs of the game's maps, in one picture: rows of so many, all of a size
struct Sheet { const char* file; int across, down; };
constexpr u32 LOBBY = 33;                             // the lobby of the menus is among the maps: its place in the picture is empty
constexpr Sheet FROM_ABOVE = {"maps-above.png", 8, 6}, COVERS = {"map-covers.png", 6, 4};

Image read_sheet(const Sheet& sheet) {
    std::ifstream file(hd_file(sheet.file), std::ios::binary);
    const std::vector<u8> png((std::istreambuf_iterator<char>(file)), {});
    Image pictures;
    if (!tbmap::png_read(png.data(), png.size(), pictures)) {
        plog("map pictures: no %s\n", sheet.file);
        return {};
    }
    return pictures;
}

Image picture_of(const Image& pictures, const Sheet& sheet, u32 number) {
    Image one;
    one.w = pictures.w / sheet.across;
    one.h = pictures.h / sheet.down;
    const u32 across = (u32)sheet.across;
    for (int y = 0; y < one.h; y++) {
        const auto from = pictures.rgba.begin() + (ptrdiff_t)(number / across * one.h + y) * pictures.w + number % across * one.w;
        one.rgba.insert(one.rgba.end(), from, from + one.w);
    }
    return one;
}

int maps_from_above(const std::string& folder) {
    int written = 0;
    if (const Image all = read_sheet(FROM_ABOVE); all.w)
        for (u32 row = 0; row < archive::LEVEL_COUNT + made_maps::count(); row++)
            if (row != LOBBY) written += write_png(folder + "map_" + std::to_string(row) + ".png", picture_of(all, FROM_ABOVE, row));
    for (u32 i = 0; i < custom_levels::count(); i++) {
        const tbmap::Map& own = custom_levels::level(i);
        written += write_overview(own.level, folder + "custom_" + own.id + ".png");
    }
    return written;
}

int covers(const std::string& folder) {
    // the maps with battles, in the order of the photographs
    static constexpr int MAPS[] = {0, 6, 8, 11, 17, 21, 25, 31, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47};
    int written = 0;
    if (const Image all = read_sheet(COVERS); all.w)
        for (u32 i = 0; i < std::size(MAPS); i++)
            written += write_png(folder + "cover_" + std::to_string(MAPS[i]) + ".png", picture_of(all, COVERS, i));
    for (u32 i = 0; i < custom_levels::count(); i++) {
        const tbmap::Map& own = custom_levels::level(i);
        if (own.loading) written += write_cover(*own.loading, folder + "cover_custom_" + own.id + ".png");
    }
    return written;
}

// The port's drawing of a toy (hd_items.cpp): its own; else, where the HUD shows the disc's picture, the nearest toy's
bool draw_toy(VecPic& picture, int toy) {
    constexpr float AT = 3, SIZE = 90;
    static constexpr struct { int toy; const char* picture; } NEAREST[] = {{6, "tank"}, {51, "laser"}, {151, "skirttank"}, {160, "tank"},
        {161, "skirttank"}, {163, "boxtank"}, {164, "tank"}, {167, "tank"}};
    static constexpr struct { int toy; u32 number; } BY_NUMBER[] = {{122, 0xDA67E665}, {123, 0x854E4EFC}, {127, 0x4CB56C2B}, {153, 0x1410EAB6}};
    constexpr int ANKH = 91;
    picture.size(96, 96);
    ToyPicture its{toy, toy == ANKH ? "ANKH" : "", 0};
    for (const auto& known : BY_NUMBER) if (known.toy == toy) its.number = known.number;
    if (hd_item(picture, its, AT, AT, SIZE)) return true;
    for (const auto& other : NEAREST) if (other.toy == toy) return hd_picture(picture, other.picture, AT, AT, SIZE);
    return false;
}

// The drawings have their colours times the alpha, a PNG has not
u32 not_times_alpha(u32 colour) {
    const u32 alpha = colour >> 24;
    if (!alpha) return colour;
    u32 out = alpha << 24;
    for (int at = 0; at < 24; at += 8) out |= std::min(255u, ((colour >> at & 255) * 255 + alpha / 2) / alpha) << at;
    return out;
}

int draw_toys(const std::string& folder) {
    constexpr int TOYS = 180;
    int written = 0;
    for (int toy = 0; toy < TOYS; toy++) {
        VecPic drawn;
        if (!draw_toy(drawn, toy)) continue;
        Image picture;
        picture.w = drawn.w;
        picture.h = drawn.h;
        for (const u32 colour : drawn.px) picture.rgba.push_back(not_times_alpha(colour));
        written += write_png(folder + "toy_" + std::to_string(toy) + ".png", picture);
    }
    return written;
}

// Those of the last time go: a level that is no longer there, or no longer has a cover, keeps none
void remove_pictures_of_levels(const std::string& folder) {
    for (const std::string& name : list_files(folder, ".png"))
        if (name.rfind("custom_", 0) == 0 || name.rfind("cover_custom_", 0) == 0) file_delete(folder + name);
}

// The disc has to be there, with the game on it (SYSTEM.CNF: BOOT=cdrom:\SCES_029.86;1)
bool open_disc() {
    if (!disc_image::open(g_settings.disc)) return false;
    const std::vector<u8> start = disc_image::read_file("SYSTEM.CNF");
    return std::string(start.begin(), start.end()).find(the_disc::PROGRAM) != std::string::npos;
}

}  // namespace

int launcher_map_pictures(const std::string& where) {
    const std::string folder = where + PATH_SEP;
    make_dirs(where);
    remove_pictures_of_levels(folder);
    const int written = draw_toys(folder) + maps_from_above(folder) + covers(folder);
    const std::string lines = battle_list_lines() + "\n" + launcher_toys();
    write_file(folder + "battles.txt", lines.data(), lines.size());
    plog("map pictures: %d written to %s\n", written, where.c_str());
    return written;
}

namespace {

// What the level editor takes of the game's files where there is no disc: each as the battles have it (disc_files.h), and the levels with
// their ground drawn. In the names of files are the archive's numbers as the editor counts them, from the one after the archive's own list
int editor_files_of_ours(const std::string& folder) {
    make_dirs(folder);
    int written = 0;
    const auto write = [&](const std::string& name, const std::vector<u8>& bytes) {
        written += write_file(folder + PATH_SEP + name, bytes.data(), bytes.size());
    };
    for (u32 number = 1; number <= archive::LAST; number++) {
        std::vector<u8> bytes;
        if (!disc_file(number, bytes) || bytes.empty()) continue;
        const bool is_level = number >= archive::LEVELS && number < archive::LEVELS + archive::LEVEL_COUNT;
        char name[16];
        snprintf(name, sizeof name, "%04u.bin", number - 1);
        write(name, is_level ? drawn_level::of(bytes) : bytes);
    }
    return written;
}

}  // namespace

int launcher_editor_data_of_ours(const std::string& where) {
    const std::string folder = where + PATH_SEP + "estratto", pictures = folder + PATH_SEP + "toys" + PATH_SEP;   // the names are the editor's
    make_dirs(pictures);
    std::string names;
    for (const char* name : toys::NAMES) names += std::string(name) + "\n";
    const std::string battles = values_folder::text_of("battles.txt");
    const int written = editor_files_of_ours(folder + PATH_SEP + "files") + draw_toys(pictures) + write_file(pictures + "names.txt", names.data(), names.size()) +
                        write_file(folder + PATH_SEP + "battles.txt", battles.data(), battles.size());
    plog("editor data: %d files of ours in %s\n", written, folder.c_str());
    return written;
}

int launcher_editor_data(const std::string& where) {
    if (!open_disc()) return launcher_editor_data_of_ours(where);
    const std::string folder = where + PATH_SEP + "estratto";
    make_dirs(folder);
    int written = disc_image::copy_file("BUDDIES.DAT", folder + PATH_SEP + "BUDDIES.DAT.orig");
    for (const char* name : {"SYSTEM.CNF", "SYS.BIN", "ENG.BIN", "GAME.BIN", "OVERLAY.DAT"})
        written += disc_image::copy_file(name, folder + PATH_SEP + name);
    const std::string disc = std::string(the_disc::CODE) + "\n";
    write_file(where + PATH_SEP + "disc.txt", disc.data(), disc.size());
    plog("editor data: %d files of %s in %s\n", written, the_disc::CODE, folder.c_str());
    return written;
}
