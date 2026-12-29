// neon_look.cpp - see neon_look.h
#include "neon_look.h"
#include "known_tiles.h"
#include "tile_look.h"

namespace ground {
namespace {

const TileKind KINDS[] = {
    {0x0AFF75FC81EF3338ull, 'H'}, {0x141322BD0338D11Dull, 'g'}, {0x18D1BFDC1F225E00ull, 'g'}, {0x2AFA5B93BCD2D999ull, 'g'},
    {0x2DEC3E642CFE541Dull, 'E'}, {0x430C2CBCBFCFAD07ull, '^'}, {0x55AD671F18330A39ull, 'R'}, {0x5BCCDCCEBEC42B27ull, 'c'},
    {0x6A89D9EC0273430Dull, 'B'}, {0x7C754759586402E7ull, 'd'}, {0x849144C44E9893EDull, 'E'}, {0x968937451F4890E1ull, 'D'},
    {0xACBAC182F5A54105ull, 'g'}, {0xC55CCC5B5DD608B8ull, 'd'}, {0xCD9E813003AF1EDCull, 'N'}, {0xD5A743739ACB168Full, '1'},
    {0xDA6EC0F68DA77D0Eull, 'c'}, {0xDFCAC21726985C8Bull, '2'}, {0xE10F74EE501D4BF4ull, 'G'}, {0xE8A2106FE87C7325ull, 'F'},
    {0xE9AE7611397436ECull, 'd'}, {0xE9C1F65754AD5F69ull, 'g'}, {0xF2F2186879DBE815ull, 'B'}, {0xFB668173F52E7860ull, 'D'},
};

class Reader {
public:
    explicit Reader(const Tile& tile) : tile_(tile), colours_(palette_of(tile)) {}

    Rgb mean(int left, int right, int top, int bottom) const {
        Rgb sum = {};
        for (int down = top; down < bottom; down++) for (int across = left; across < right; across++) {
            const Rgb& c = colours_[number_at(across, down)];
            sum = {sum.r + c.r, sum.g + c.g, sum.b + c.b};
        }
        return mul(sum, 1.f / (float)((right - left) * (bottom - top)));
    }

    // From the border on the lower side up, where the picture has the dots of two steps mixed: four rows around each
    Glow glow(int left, int right) const {
        constexpr int ROWS = 4;
        Glow steps;
        for (int i = 0; i < GLOW_STEPS; i++) {
            const int top = std::clamp(TILE - i * ROWS - ROWS / 2, 0, TILE - ROWS);
            steps[(size_t)i] = mean(left, right, top, top + ROWS);
        }
        steps.front() = {252, 252, 252};
        return steps;
    }

    template <class In> Rgb most(In in) const {    // the colour there is most of in that part: that between the lines
        std::array<int, 16> count = {};
        for (int down = 0; down < TILE; down++) for (int across = 0; across < TILE; across++) if (in(across, down)) count[number_at(across, down)]++;
        return colours_[(size_t)(std::max_element(count.begin(), count.end()) - count.begin())];
    }

    template <class In> std::vector<Rgb> all(In in) const {    // from dark to light
        std::array<bool, 16> is_in = {};
        for (int down = 0; down < TILE; down++) for (int across = 0; across < TILE; across++) if (in(across, down)) is_in[number_at(across, down)] = true;
        std::vector<Rgb> colours;
        for (size_t i = 0; i < is_in.size(); i++) if (is_in[i]) colours.push_back(colours_[i]);
        std::sort(colours.begin(), colours.end(), [](Rgb a, Rgb b) { return a.r + a.g + a.b < b.r + b.g + b.b; });
        return colours;
    }

private:
    size_t number_at(int across, int down) const { return tile_.dots[(size_t)down][(size_t)across] & 15; }

    const Tile& tile_;
    std::array<Rgb, 16> colours_;
};

} // namespace

char neon_kind(uint64_t hash) {
    for (const TileKind& known : KINDS) if (known.hash == hash) return known.kind;
    return 0;
}

NeonLook neon_look_of(const Tile& tile) {
    const KnownTile* const known = known_tile(hash_of(tile.dots), hash_of(tile.colours));
    return known ? neon_look_of(*known) : measured_neon_look_of(tile);
}

NeonLook measured_neon_look_of(const Tile& tile) {
    const Reader picture(tile);
    const auto everywhere = [](int, int) { return true; };
    NeonLook look;
    look.kind = neon_kind(hash_of(tile.dots));
    switch (look.kind) {
    case '1': look.side.fill(picture.most([](int across, int down) { return across - down > 30; })); break;
    case '2': look.side.fill(picture.most([](int, int down) { return down < 14; })); break;
    case 'D': look.side = {picture.most([](int across, int down) { return down - across > 24; }), picture.most([](int across, int down) { return across - down > 24; })}; break;
    case 'H': look.side.fill(picture.most([](int across, int down) { return across + down < 44; })); break;
    default: look.side.fill(picture.most(everywhere));
    }
    if (look.kind == 'B' || look.kind == 'E') {
        look.fill = picture.glow(6, 26);
        look.grid = picture.glow(31, 33);
        look.fill.back() = picture.mean(8, 26, 14, 26);        // far from the border
        look.grid.back() = picture.mean(31, 33, 14, 26);
    }
    if (look.kind == 'N') look.water = picture.all(everywhere);
    if (look.kind == 'H') look.water = picture.all([](int across, int down) { return across + down > 70; });
    return look;
}

} // namespace ground
