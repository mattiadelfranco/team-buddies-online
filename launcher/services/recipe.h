// recipe.h - a custom level as a recipe (docs/RECIPE_FORMAT.md): what its author made, and where the rest is on the disc.
// A .tbmap is almost all data of the game's disc, so it is never published: the launcher publishes the recipe, and the one
// that downloads it puts the level together from its own disc, byte for byte the same on every machine (online play knows a
// level by its bytes). Nothing here runs anything: a recipe is copies and bytes, and what it makes passes tbmap::parse.
#pragma once
#include "shared/tbmap.h"

#include <array>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace recipe {

typedef tbmap::u8 u8;
typedef uint16_t u16;
typedef tbmap::u32 u32;
typedef tbmap::u64 u64;
typedef std::array<u8, 32> Sha;

const u32 VERSION = 1;
const u32 MAX_RECIPE_BYTES = 256u << 10;   // the file, at most
const u32 MAX_OWN_BYTES = 512u << 10;      // the author's own bytes in it, unpacked: the maps measured have up to 43 KB
const u32 MAX_BODY_BYTES = 2u << 20;       // all of it unpacked
const u32 MAX_MEDIA = 1024;                // pictures and music of one level, at most

// The disc's files that a recipe may copy from, by number: file f (0-6, in a level's order) of level m (0-45) is 7 m + f,
// the script of mission n (0-53) is SCRIPTS + n. The same numbers on every edition of the disc.
const u32 SCRIPTS = 7 * 46, SOURCES = SCRIPTS + 54;
typedef std::function<bool(u32 source, std::vector<u8>& out)> Source;

// The disc image (its data track, raw sectors), read as a Source. It does not close f.
class Disc {
public:
    explicit Disc(FILE* f) : m_f(f) {}
    bool open(std::string& err);
    bool read(u32 source, std::vector<u8>& out);
private:
    bool sector(u32 lba, u8* out2048);
    bool entry(u32 n, std::vector<u8>& out);
    FILE* m_f;
    u32 m_dat = 0, m_dat_size = 0, m_levels = 0;   // BUDDIES.DAT: first sector, bytes; the first level's entry
    std::vector<u8> m_index;
    u32 m_have = ~0u;                              // the level in m_level
    std::vector<u8> m_level;
};

// A level's own pictures and music travel beside its recipe, one file each, known by their SHA-256 (loading.png, music.mp3,
// textures/<16 hex digits>.png). They are written anew by clean(), so that nothing but the picture or the sound is in them.
struct Media { std::string name; u32 size = 0; Sha sha{}; };
typedef std::function<bool(const Media& what, std::vector<u8>& out)> Fetch;

// A picture (PNG) or a song (MP3) with nothing else in it: no text, tags or bytes that no player reads. False: not one the
// game takes. What it gives, given again, stays the same.
bool clean_png(const std::vector<u8>& in, std::vector<u8>& out);
bool clean_mp3(const std::vector<u8>& in, std::vector<u8>& out);

// What the launcher sends for a level
struct Made {
    std::vector<u8> recipe;
    Sha sha{};                                                  // of the package build() will make
    std::vector<std::pair<Media, std::vector<u8>>> media;       // the files beside the recipe
    std::vector<std::string> left_out;                          // the package's files that are not shared (units/): the caller says so
};

// A package's recipe. False with err set when it can't be made.
bool make(const std::vector<u8>& package, const Source& disc, Made& out, std::string& err);

// The files a recipe needs beside it. False for a damaged recipe.
bool media_of(const std::vector<u8>& recipe, std::vector<Media>& out, std::string& err);

// The package of a recipe, checked: its SHA-256 is the recipe's, and tbmap::parse takes it.
bool build(const std::vector<u8>& recipe, const Source& disc, const Fetch& fetch, std::vector<u8>& package, std::string& err);

// Whether the recipe is what make() writes for its own level: no byte of the disc's levels and scripts goes as the author's
// (who approves a level runs it; the server has no disc to do it with). Pictures and music are for people to judge.
bool is_clean(const std::vector<u8>& recipe, const Source& disc, const Fetch& fetch, std::string& err);

Sha sha256(const u8* p, size_t n);

}  // namespace recipe
