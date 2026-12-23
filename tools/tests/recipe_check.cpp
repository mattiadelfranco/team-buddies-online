// recipe_check.cpp - custom levels to recipes and back (launcher/recipe.h), with the disc:
//   c++ -std=c++17 -O2 -fsanitize=address,undefined -Iruntime -Ilauncher -o /tmp/recipe_check tools/tests/recipe_check.cpp
//       launcher/recipe.cpp runtime/tbmap.cpp runtime/tbmap_level.cpp
//   recipe_check <disc.bin> [--out <folder>] [--fuzz <n>] <file.tbmap>...
// Each map: its recipe is made, put together again, compared with the map, and damaged n times (none may crash or give a
// package other than the recipe's). --out keeps the recipes: the same maps with another edition of the disc must give the
// same files. The exit status is 1 when a map failed.
#include "recipe.h"

#include <cstdlib>
#include <cstring>
#include <map>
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
    if (argc < 3) return 2;
    FILE* f = fopen(argv[1], "rb");
    Disc image(f);
    std::string err, out;
    if (!image.open(err)) return printf("%s: %s\n", argv[1], err.c_str()), 1;
    std::map<u32, std::vector<u8>> kept;   // so that the damaged copies do not read the disc again
    const Source disc = [&](u32 s, std::vector<u8>& b) {
        auto it = kept.find(s);
        if (it == kept.end()) { image.read(s, b); it = kept.emplace(s, b).first; }
        b = it->second;
        return !b.empty();
    };
    long rounds = 0, tried = 0, built = 0;
    int bad = 0;
    std::mt19937 rnd(1);
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--out")) { out = argv[++i]; continue; }
        if (!strcmp(argv[i], "--fuzz")) { rounds = atol(argv[++i]); continue; }
        const std::vector<u8> map = read_all(argv[i]);
        std::vector<u8> r, back;
        std::vector<std::string> left;
        Sha sha;
        tbmap::Map a, b;
        if (!make(map, disc, r, sha, left, err) || !build(r, disc, back, err) || !tbmap::parse(map, "", a, err) || !tbmap::parse(back, "", b, err) ||
            !is_clean(r, disc, err)) {
            printf("FAILED %s: %s\n", argv[i], err.c_str());
            bad++;
            continue;
        }
        if (a.level != b.level || a.rules != b.rules || a.id != b.id || a.name != b.name || a.zones != b.zones || a.crates != b.crates || a.modes != b.modes) {
            printf("FAILED %s: not the same level\n", argv[i]);
            bad++;
            continue;
        }
        std::string without;
        for (const std::string& l : left) without += " " + l;
        printf("%7zu -> recipe %6zu -> %7zu  %s%s%s\n", map.size(), r.size(), back.size(), argv[i], left.empty() ? "" : "  without", without.c_str());
        if (!out.empty()) {
            const std::string name = argv[i];
            std::string flat = name;
            for (char& c : flat) if (c == '/' || c == '\\') c = '_';
            if (FILE* o = fopen((out + "/" + flat + ".tbrecipe").c_str(), "wb")) { fwrite(r.data(), 1, r.size(), o); fclose(o); }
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
            if (!build(d, disc, p, err)) continue;
            built++;
            if (p != back) { printf("FAILED %s: a damaged recipe gave another package\n", argv[i]); bad++; break; }
        }
    }
    if (rounds) printf("%ld damaged recipes: %ld still gave the right package, the others refused\n", tried, built);
    fclose(f);
    return bad ? 1 : 0;
}
