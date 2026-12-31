// recipe.h - a custom level as players share it (docs/RECIPE_FORMAT.md): the files that its author made, with nothing of the game's disc
// in them (shared/level_of_ours.h), and the names of the pictures and the music beside it. It is put together again byte for byte the
// same on every machine: online play knows a level by its bytes. Nothing here runs anything: a recipe is bytes, and what it makes
// passes tbmap::parse.
//
// The first version, which launchers up to 0.19 made, said instead where a level's files are on the disc. Those are still read, by who
// has the disc.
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

const u32 VERSION = 2;                     // what make() writes
const u32 VERSION_OF_DISC = 1;
const u32 MAX_RECIPE_BYTES = 4u << 20;     // the file, at most
const u32 MAX_BODY_BYTES = 16u << 20;      // all of it unpacked
const u32 MAX_FILES = 512;                 // in it
const u32 MAX_MEDIA = 1024;                // pictures and music of one level, at most

// The disc's files that a recipe of the first version copies from, by number: file f (0-6, in a level's order) of level m (0-45) is
// 7 m + f, the script of mission n (0-53) is SCRIPTS + n
const u32 SCRIPTS = 7 * 46, SOURCES = SCRIPTS + 54;
typedef std::function<bool(u32 source, std::vector<u8>& out)> Source;     // false: no disc, or not in it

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
    int left_out = 0;                                           // the package's files that are not shared: the caller says so
};

// A package's recipe. False with err set when it can't be made.
bool make(const std::vector<u8>& package, Made& out, std::string& err);

// The package that a recipe of the first version made of this level: launchers up to 0.19 shared the level with the disc's files in it,
// and without its weapons, units and models. By its SHA-256 a published map is known to be this one, without the disc.
bool package_with_disc(const std::vector<u8>& package, std::vector<u8>& out, std::string& err);

bool needs_disc(const std::vector<u8>& recipe);                 // it is of the first version

// The files a recipe needs beside it. False for a damaged recipe.
bool media_of(const std::vector<u8>& recipe, std::vector<Media>& out, std::string& err);

// The package of a recipe, checked: its SHA-256 is the recipe's, and tbmap::parse takes it.
bool build(const std::vector<u8>& recipe, const Source& disc, const Fetch& fetch, std::vector<u8>& package, std::string& err);

// Whether the recipe is what make() writes for its own level, so that nothing of the disc is in it (who approves a level runs it; the
// server can't). Pictures, music and models are for people to judge.
bool is_clean(const std::vector<u8>& recipe, const Fetch& fetch, std::string& err);

Sha sha256(const u8* p, size_t n);

}  // namespace recipe
