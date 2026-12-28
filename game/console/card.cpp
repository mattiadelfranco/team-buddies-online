// card.cpp - the memory cards, for reading only. The saves are the story's, and Story Mode is a game of its own (the branch
// stable-0.19), which alone writes them; a battle takes from them the player's options (camera, controls, vibration, sound).
//   savedata\SCES-02986\<PS1 file name>.bin          card 1: the save's raw 8 KB blocks
//   savedata\SCES-02986\card2\<PS1 file name>.bin    card 2
// The game sees two standard 128 KB cards, put together from those files at start. What it writes stays in memory.
#include "psx.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include "shared/files.h"

// the save folder is named after the game's code (rec.h game_code(): SCES-02986 for that disc)
static const int FRAME = 128, BLOCK = 8192, CARD_SIZE = 128 * 1024;

static std::vector<u8> s_card[2];

static void checksum(u8* f) {
    u8 x = 0;
    for (int i = 0; i < 127; i++) x ^= f[i];
    f[127] = x;
}

static void format(std::vector<u8>& c) {
    c.assign(CARD_SIZE, 0);
    c[0] = 'M'; c[1] = 'C';
    c[127] = 0x0E;
    for (int n = 1; n < 16; n++) {
        u8* f = &c[n * FRAME];
        f[0] = 0xA0;
        f[8] = f[9] = 0xFF;
        checksum(f);
    }
    for (int n = 16; n < 36; n++) {
        u8* f = &c[n * FRAME];
        f[0] = f[1] = f[2] = f[3] = 0xFF;
        f[8] = f[9] = 0xFF;
        checksum(f);
    }
    // write test frame copies the header
    memcpy(&c[63 * FRAME], &c[0], FRAME);
}

// ---------------------------------------------------------------- saves -> card image
struct Save { std::string name; std::vector<u8> data; };

// lays saves out on a freshly formatted card in the given order; returns how many fitted
static size_t build(std::vector<u8>& img, const std::vector<Save>& saves) {
    format(img);
    int nextb = 1;
    size_t placed = 0;
    for (const Save& s : saves) {
        int n = (int)(s.data.size() / BLOCK);
        if (n < 1 || nextb + n > 16) continue;
        for (int k = 0; k < n; k++) {
            int b = nextb + k;
            u8* f = &img[b * FRAME];
            memset(f, 0, FRAME);
            f[0] = k == 0 ? 0x51 : k == n - 1 ? 0x53 : 0x52; // first, middle, last block
            if (k == 0) {
                u32 size = (u32)s.data.size();
                memcpy(f + 4, &size, 4);
                memcpy(f + 0x0A, s.name.data(), std::min<size_t>(s.name.size(), 20));
            }
            u16 next = k == n - 1 ? 0xFFFF : (u16)b; // the next block, numbered from 0
            f[8] = (u8)next;
            f[9] = (u8)(next >> 8);
            checksum(f);
            memcpy(&img[b * BLOCK], &s.data[k * BLOCK], BLOCK);
        }
        nextb += n;
        placed++;
    }
    return placed;
}

// ---------------------------------------------------------------- files
// PS1 file names are ASCII; characters Windows does not allow in names are written as %XX
static std::string decode(const std::string& n) {
    std::string o;
    for (size_t i = 0; i < n.size(); i++) {
        if (n[i] == '%' && i + 2 < n.size() && isxdigit((unsigned char)n[i + 1]) && isxdigit((unsigned char)n[i + 2])) {
            o += (char)strtol(n.substr(i + 1, 2).c_str(), nullptr, 16);
            i += 2;
        } else o += n[i];
    }
    return o;
}

static bool read_file(const std::string& p, std::vector<u8>& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

// a whole save as the game writes it: 1 to 15 blocks, the first starting with the title frame ("SC")
static bool save_ok(const std::vector<u8>& d) {
    return !d.empty() && d.size() % BLOCK == 0 && d.size() <= 15u * BLOCK && d[0] == 'S' && d[1] == 'C';
}

// files -> card image (sorted by name, so the layout is the same every run)
static void load(int s, const std::string& dir) {
    std::vector<Save> saves;
    for (const std::string& file : list_files(dir, ".bin")) {
        Save v;
        v.name = decode(file.substr(0, file.size() - 4));
        if (v.name.empty() || v.name.size() > 20 || !read_file(dir + PATH_SEP + file, v.data)) continue;
        if (save_ok(v.data)) saves.push_back(std::move(v));
        else plog("card %d: %s is not a save (size %u), ignored\n", s + 1, file.c_str(), (unsigned)v.data.size());
    }
    std::sort(saves.begin(), saves.end(), [](const Save& a, const Save& b) { return a.name < b.name; });
    const size_t placed = build(s_card[s], saves);
    if (placed < saves.size()) plog("card %d: %d saves did not fit on the 15-block card\n", s + 1, (int)(saves.size() - placed));
}

void card_init(const std::string& root) {
    const std::string dir = root + PATH_SEP + game_code();
    load(0, dir);
    load(1, dir + PATH_SEP "card2");
}

bool card_present(int slot) { return slot >= 0 && slot < 2 && !s_card[slot].empty(); }

bool card_read_frame(int slot, int frame, u8* out) {
    if (!card_present(slot) || frame < 0 || frame >= CARD_SIZE / FRAME) return false;
    memcpy(out, &s_card[slot][frame * FRAME], FRAME);
    return true;
}

bool card_write_frame(int slot, int frame, const u8* in) {
    if (!card_present(slot) || frame < 0 || frame >= CARD_SIZE / FRAME) return false;
    memcpy(&s_card[slot][frame * FRAME], in, FRAME);
    return true;
}

// online play: everyone plays with the host's cards
const std::vector<u8>& card_image(int slot) { return s_card[slot]; }
void card_replace(int slot, const u8* data) { s_card[slot].assign(data, data + CARD_SIZE); }
