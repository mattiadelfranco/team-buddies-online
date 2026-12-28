// level_check.cpp - runs the custom levels' checks (runtime/tbmap_level.cpp) on files, without the game:
//   c++ -std=c++17 -O1 -fsanitize=address,undefined -Iruntime -o /tmp/level_check tools/tests/level_check.cpp
//       runtime/tbmap.cpp runtime/tbmap_level.cpp
//   level_check <file>...              each a .tbmap, a level's BIND or, with a name ending in .script, a mission script
//   level_check --fuzz <n> <file>...   and n damaged copies of each: none may crash the checks
// Prints a line for each file that is refused; the exit status is 1 when there is one.
#include "tbmap.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>

using namespace tbmap;

// a script whose long lists went on in more records must pass as it did before, with nothing left to split
static bool check_split(std::vector<u8> script, std::string& err) {
    if (!check_script(script, "script", err)) return false;
    split_script(script);
    std::string wrong;
    if (!check_script(script, "script", wrong)) { printf("a split script is refused: %s\n", wrong.c_str()); exit(2); }
    const std::vector<u8> once = script;
    split_script(script);
    if (script.size() != once.size()) { printf("a split script was split again\n"); exit(2); }
    return true;
}

static bool check(const std::string& name, const std::vector<u8>& b, std::string& err) {
    if (b.size() > 4 && !memcmp(b.data(), "BIND", 4)) return check_level(b, err);
    if (name.size() > 7 && name.compare(name.size() - 7, 7, ".script") == 0) return check_split(b, err);
    Map m;
    return parse(b, name, m, err);
}

int main(int argc, char** argv) {
    int at = 1, bad = 0;
    long rounds = 0, passed = 0, tried = 0;
    if (argc > 2 && !strcmp(argv[1], "--fuzz")) { rounds = atol(argv[2]); at = 3; }
    std::mt19937 rnd(1);
    for (; at < argc; at++) {
        FILE* f = fopen(argv[at], "rb");
        if (!f) { printf("%s: cannot be read\n", argv[at]); bad++; continue; }
        std::vector<u8> b, buf(1 << 16);
        for (size_t n; (n = fread(buf.data(), 1, buf.size(), f)) > 0;) b.insert(b.end(), buf.begin(), buf.begin() + (long)n);
        fclose(f);
        std::string err;
        if (!check(argv[at], b, err)) { printf("%s: %s\n", argv[at], err.c_str()); bad++; continue; }
        // damage goes to the level itself: a package's zip would refuse it by its CRC
        Map m;
        std::string name = argv[at];
        if (memcmp(b.data(), "BIND", 4) && parse(b, name, m, err)) b = m.level;
        for (long i = 0; i < rounds; i++) {
            std::vector<u8> d = b;
            for (u32 k = 0, n = 1 + rnd() % 4; k < n; k++) {
                const size_t p = rnd() % d.size() & ~(size_t)1;
                static const u8 v[6] = {0, 1, 0x7F, 0x80, 0xFF, 0x40};
                for (size_t j = p; j < p + (rnd() & 2) + 2 && j < d.size(); j++) d[j] = rnd() & 1 ? v[rnd() % 6] : (u8)rnd();
            }
            if (rnd() % 16 == 0) d.resize(rnd() % d.size());
            tried++;
            passed += d.size() > 4 && check(name, d, err);
        }
    }
    if (rounds) printf("%ld damaged copies: %ld still in range, the others refused\n", tried, passed);
    return bad ? 1 : 0;
}
