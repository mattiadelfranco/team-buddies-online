// recipe_check.cpp - custom levels to recipes and back (launcher/services/recipe.h):
//   c++ -std=c++17 -O2 -fsanitize=address,undefined -I. -o /tmp/recipe_check tools/tests/recipe_check.cpp
//       launcher/services/recipe.cpp shared/*.cpp shared/ground/*.cpp      (but shared/settings.cpp and shared/discord_ipc.cpp)
//   recipe_check [--out <folder>] [--fuzz <n>] [--disc <disc.bin>] [--published <recipe>] <file.tbmap or file.tbrecipe>...
// Each map: its recipe is made, put together again, compared with the map, and damaged n times (none may crash or give a
// package other than the recipe's). --out keeps the recipes and what they make. Of a recipe of the first version, which needs the disc,
// the level is put together first. --published: the recipe that 0.19 made of the next map, whose package must be worked out again from it. The exit status is 1 when a map failed.
#include "launcher/services/recipe.h"
#include "shared/level_of_ours.h"

#include <cstdlib>
#include <cstring>
#include <random>

using namespace recipe;

static std::vector<u8> read_all(const char* path) {
    std::vector<u8> b, buf(1 << 16);
    if (FILE* f = fopen(path, "rb")) {
        for (size_t n; (n = fread(buf.data(), 1, buf.size(), f)) > 0;) b.insert(b.end(), buf.begin(), buf.begin() + (long)n);
        fclose(f);
    }
    return b;
}

int main(int argc, char** argv) {
    const std::string abc = "abc", two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";   // FIPS 180-4's own
    if (sha256((const u8*)abc.data(), 3)[0] != 0xba || sha256((const u8*)two.data(), two.size())[31] != 0xc1) return printf("SHA-256 is wrong\n"), 1;
    if (argc < 2) return 2;
    std::string err, out;
    std::vector<u8> published;
    FILE* f = nullptr;
    Disc image(nullptr);
    const Source disc = [&](u32 s, std::vector<u8>& b) { return f && image.read(s, b); };
    long rounds = 0, tried = 0, built = 0;
    int bad = 0;
    std::mt19937 rnd(1);
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--out")) { out = argv[++i]; continue; }
        if (!strcmp(argv[i], "--published")) { published = read_all(argv[++i]); continue; }
        if (!strcmp(argv[i], "--fuzz")) { rounds = atol(argv[++i]); continue; }
        if (!strcmp(argv[i], "--disc")) {
            f = fopen(argv[++i], "rb");
            image = Disc(f);
            if (!image.open(err)) return printf("%s: %s\n", argv[i], err.c_str()), 1;
            continue;
        }
        std::vector<u8> map = read_all(argv[i]);
        if (needs_disc(map)) {
            const std::vector<u8> of_disc = map;
            if (!build(of_disc, disc, nullptr, map, err)) { printf("FAILED %s: %s\n", argv[i], err.c_str()); bad++; continue; }
        }
        if (!published.empty()) {
            std::vector<u8> of_019;
            const bool same = published.size() > 44 && package_with_disc(map, of_019, err) && !memcmp(sha256(of_019.data(), of_019.size()).data(), &published[12], 32);
            published.clear();
            if (!same) { printf("FAILED %s: not what 0.19 published\n", argv[i]); bad++; continue; }
        }
        Made made;
        const std::vector<u8>& r = made.recipe;
        const Fetch beside = [&](const Media& what, std::vector<u8>& d) {
            for (const auto& f : made.media) if (f.first.name == what.name) { d = f.second; return true; }
            return false;
        };
        std::vector<u8> back;
        tbmap::Map a, b;
        const auto same_loading = [&] { return !a.loading || !b.loading ? a.loading == b.loading : a.loading->w == b.loading->w && a.loading->rgba == b.loading->rgba; };
        level_of_ours::Made ours;
        if (!make(map, made, err) || !build(r, nullptr, beside, back, err) || !tbmap::parse(map, "", a, err) || !tbmap::parse(back, "", b, err) ||
            !is_clean(r, beside, err) || !level_of_ours::of(a.level, a.textures, ours, err)) {
            printf("FAILED %s: %s\n", argv[i], err.c_str());
            bad++;
            continue;
        }
        if (ours.level != b.level || a.rules != b.rules || a.weapons != b.weapons || a.units.size() != b.units.size() || a.hd.size() != b.hd.size() || a.id != b.id || a.name != b.name || a.zones != b.zones || a.crates != b.crates || a.modes != b.modes ||
            !same_loading() || a.song.empty() != b.song.empty() || ours.pictures.size() != b.textures.size()) {
            printf("FAILED %s: not the same level\n", argv[i]);
            bad++;
            continue;
        }
        size_t media = 0;
        for (const auto& f : made.media) media += f.second.size();
        printf("%7zu -> recipe %6zu, %3zu files beside it %7zu -> %7zu  %s, %d left out\n", map.size(), r.size(), made.media.size(), media, back.size(), argv[i], made.left_out);
        if (!out.empty()) {
            const std::string name = argv[i];
            std::string flat = name;
            for (char& c : flat) if (c == '/' || c == '\\') c = '_';
            const auto keep = [&](const char* ending, const std::vector<u8>& bytes) {
                if (FILE* o = fopen((out + "/" + flat + ending).c_str(), "wb")) { fwrite(bytes.data(), 1, bytes.size(), o); fclose(o); }
            };
            keep(".tbrecipe", r);
            keep(".tbmap", back);
        }
        for (const auto& f : made.media)   // the pictures and the music damaged: what is taken must stay the same when cleaned again
            for (long k = 0; k < std::min(rounds, 40L); k++) {
                std::vector<u8> d = f.second, once, twice;
                for (u32 n = 1 + (u32)(rnd() % 6); n; n--) d[rnd() % (rnd() & 1 ? d.size() : std::min<size_t>(d.size(), 200))] = (u8)rnd();
                if (rnd() % 4 == 0) d.insert(d.begin() + (long)(rnd() % d.size()), rnd() % 300, (u8)rnd());
                const auto clean = f.first.name == "music.mp3" ? clean_mp3 : clean_png;
                if (clean(d, once) && (!clean(once, twice) || once != twice)) { printf("FAILED %s: %s does not stay clean\n", argv[i], f.first.name.c_str()); bad++; }
            }
        std::vector<u8> body;
        u32 size;
        memcpy(&size, &r[8], 4);
        tbmap::inflate(&r[44], r.size() - 44, body, size);
        for (long k = 0; k < rounds; k++) {   // damage to the file, or to what is packed in it (stored, so it still unpacks)
            std::vector<u8> d = r;
            if (k & 1) {
                std::vector<u8> e = body;
                for (u32 n = 1 + rnd() % 4; n; n--) e[rnd() % (rnd() & 1 ? e.size() : std::min<size_t>(e.size(), 400))] = (u8)(rnd() & 1 ? rnd() : 0xFF * (rnd() & 1));
                if (rnd() % 8 == 0) e.resize(rnd() % e.size());
                d.resize(44);
                const u32 n = (u32)e.size();
                memcpy(&d[8], &n, 4);
                for (size_t o = 0; o < e.size() || !o; o += 65535) {
                    const u32 len = (u32)std::min<size_t>(65535, e.size() - o);
                    const u8 h[5] = {(u8)(o + len >= e.size()), (u8)len, (u8)(len >> 8), (u8)~len, (u8)(~len >> 8)};
                    d.insert(d.end(), h, h + 5);
                    d.insert(d.end(), e.begin() + (long)o, e.begin() + (long)(o + len));
                }
            } else {
                for (u32 n = 1 + rnd() % 4; n; n--) d[rnd() % d.size()] = (u8)rnd();
                if (rnd() % 8 == 0) d.resize(rnd() % d.size());
            }
            std::vector<u8> p;
            tried++;
            if (!build(d, nullptr, beside, p, err)) continue;
            built++;
            if (p != back) { printf("FAILED %s: a damaged recipe gave another package\n", argv[i]); bad++; break; }
        }
    }
    if (rounds) printf("%ld damaged recipes: %ld still gave the right package, the others refused\n", tried, built);
    if (f) fclose(f);
    return bad ? 1 : 0;
}
