// emblem_colours.cpp - see emblem_colours.h
#include "emblem_colours.h"
#include "tile_look.h"
#include <cmath>
#include <vector>

namespace ground {
namespace {

constexpr int ANY = 99;                        // whatever the emblem's frame is
constexpr int LAST = TILE - 1;

// Where in its picture each part of an emblem is
struct Place { int across, down; };
struct Parts { EmblemKind what; int frame; std::vector<Place> places; };
const std::vector<Parts> PARTS = {
    {E_BIRD, -1, {{32, 5}}}, {E_HEAD, -1, {{32, 5}}}, {E_BOAT, -1, {{32, 5}}},                             // the frame of a carved sign
    {E_BUTTON, ANY, {{5, 32}, {20, 20}, {40, 40}, {51, 40}, {30, 13}, {15, 30}, {38, 46}}},                 // frame, two of its face, low edge, two of its top, light
    {E_LAMP, ANY, {{32, 4}}}, {E_LAMP_CORNER, ANY, {{10, 10}}},                                             // rim; the glass when it is off
    {E_PIPES, ANY, {{32, 17}}}, {E_BARREL, ANY, {{32, 17}}}, {E_NUMBER, ANY, {{32, 17}}}, {E_RAIL, ANY, {{32, 17}}}, // the coloured pipe along a wall
    {E_ALIEN, ANY, {{8, 17}}}, {E_RAIL_END, ANY, {{40, 17}}}, {E_RAIL_CORNER, ANY, {{41, 41}}}, {E_RAIL_SLANT, ANY, {{41, 41}}},
    {E_SLANT_PIPES, ANY, {{9, 9}}}, {E_SLANT_BARREL, ANY, {{9, 9}}},
    {E_RING, ANY, {{32, 7}, {32, 32}, {1, 1}}},                                                             // ring, hole, ground
    {E_ARROW, ANY, {{8, 30}, {24, 26}, {20, 12}, {39, 22}, {1, 1}}},                                        // outline, inside, light, side, ground
    {E_STONE_STEPS, ANY, {{40, 3}, {40, 25}, {40, 16}}},                                                    // top, low, edge
    {E_HOUSE, 2, {{24, 16}, {62, 11}}}, {E_HOUSE, 5, {{32, 32}}},                                           // earth and paving; a path
    {E_COUNTRY, 0, {{32, 28}}}, {E_COUNTRY, 1, {{32, 40}}}, {E_COUNTRY, 2, {{40, 28}}}, {E_COUNTRY, 3, {{6, 44}}},   // the stones
};

const std::vector<Place>& places_of(const Emblem& e) {
    static const std::vector<Place> NONE;
    for (const Parts& parts : PARTS) if (parts.what == e.what && (parts.frame == ANY || parts.frame == e.frame)) return parts.places;
    return NONE;
}

float light_of(Rgb c) { return c.r + c.g + c.b; }

class Reader {
public:
    explicit Reader(const Tile& tile) : tile_(tile), colours_(palette_of(tile)) {}

    Rgb at(int across, int down) const { return colours_[number_at(across, down)]; }
    Rgb rich_at(int across, int down) const { return rich(at(across, down)); }

    // Five rings, the first `reach` from the middle of the lamp, which is at the left end of a row of the picture or in its middle
    std::array<Rgb, 5> lamp(int middle, int row, float size) const {
        static const float REACH[] = {24.2f, 19.3f, 14.3f, 9.3f, 4.6f}, WIDE[] = {3.7f, 3.7f, 3.7f, 3.5f, 4.6f};
        std::array<Rgb, 5> rings = {};
        for (size_t i = 0; i < rings.size(); i++) {
            float most = -1;
            for (float from = REACH[i] - WIDE[i] + 0.6f; from < REACH[i]; from += 0.6f) {
                const int across = middle + (int)std::lround(from * size);
                if (across > LAST) continue;
                if (const Rgb c = rich_at(across, row); c.r + c.g > most) { most = c.r + c.g; rings[i] = c; }
            }
        }
        return rings;
    }

    // Cut stone: its face at one place, and the picture's own shades nearest to its side and to its joints
    void read_stone(EmblemKind what, int frame, EmblemColours& to) const {
        static const Place FACE[] = {{10, 54}, {42, 36}, {42, 36}, {36, 14}, {42, 36}, {10, 10}, {20, 50}, {10, 54}}, TOP[] = {{32, 50}, {8, 32}, {4, 58}, {4, 58}};
        const Place face = what == E_STONES ? FACE[frame] : what == E_COPING ? TOP[frame] : Place{40, 30};
        to.stone = what == E_STONES && frame == 0 ? most_below(44) : rich_at(face.across, face.down);

        const Emblem wall = {0, what, frame, 0};
        const int corner = ground_corner(wall);
        const int right = corner & 1, low = corner >> 1;
        const auto dot = [&](int across, int down) { return number_at(right ? LAST - across : across, low ? LAST - down : down); };
        int same = 0;
        for (int k = 0; k < 36; k++) same += dot(k % 6, k / 6) == dot(1, 1);
        const bool on_one_colour = half_ground(wall) && same > 30;     // else it is cobbles, whose colours are those of the joints
        const Rgb ground = colours_[dot(1, 1)];
        const auto of_ground = [&](Rgb c) { return apart(mul(c, light_of(ground) / std::max(1.f, light_of(c))), ground) < 90; }; // or it in the shade
        const bool has_gold = what == E_STONES && frame == 7;          // the skull on it

        std::array<int, 16> count = {};
        for (const auto& row : tile_.dots) for (const uint8_t i : row) count[i & 15]++;
        const auto shade = [&](float part_of_face, int least) {
            const float wanted = light_of(to.stone) * part_of_face;
            Rgb best = mul(to.stone, part_of_face);
            float off = 1e9f;
            for (size_t i = 0; i < colours_.size(); i++) {
                const Rgb c = colours_[i];
                if (count[i] < least || (on_one_colour && of_ground(c)) || (has_gold && c.r > c.b + 50)) continue;
                if (const float o = std::fabs(light_of(c) - wanted); o < off) { off = o; best = c; }
            }
            return best;
        };
        to.joint = shade(0.22f, 80);
        to.side = shade(0.56f, 60);
        to.dent = shade(0.6f, 20);
    }

    std::array<Rgb, 3> bricks() const {
        constexpr float DARKEST = 200, WARM = 100, PALE = 480;
        std::array<Rgb, 3> sum = {};
        std::array<float, 3> count = {};
        for (int down = 0; down < TILE; down++) for (int across = 0; across < TILE; across++) {
            const Rgb c = at(across, down);
            if (light_of(c) <= DARKEST) continue;
            const size_t which = c.r > c.b + WARM ? 0 : light_of(c) > PALE ? 1 : 2;
            sum[which] = {sum[which].r + c.r, sum[which].g + c.g, sum[which].b + c.b};
            count[which]++;
        }
        for (size_t i = 0; i < sum.size(); i++) sum[i] = richer(mul(sum[i], 1 / std::max(1.f, count[i])), 1.15f, 0);
        return sum;
    }

    void read_ground(int corner, EmblemColours& to) const {
        constexpr int PART = 8;
        std::array<int, 16> count = {};
        for (int down = 0; down < PART; down++) for (int across = 0; across < PART; across++) count[number_at(corner & 1 ? LAST - across : across, corner & 2 ? LAST - down : down)]++;
        for (size_t i = 0; i < colours_.size(); i++) {
            const Rgb part = mul(colours_[i], (float)count[i] / (PART * PART));
            to.cobbles = {to.cobbles.r + part.r, to.cobbles.g + part.g, to.cobbles.b + part.b};
        }
        to.on_cobbles = *std::max_element(count.begin(), count.end()) <= 52;
    }

private:
    size_t number_at(int across, int down) const { return tile_.dots[(size_t)down][(size_t)across] & 15; }
    static Rgb rich(Rgb c) { return richer(c, 1.1f, 0); }

    Rgb most_below(int down) const {           // what there is most of from that row on, but for the black of an opening
        std::array<int, 16> count = {};
        for (; down < TILE; down++) for (int across = 0; across < TILE; across++) count[number_at(across, down)] += light_of(at(across, down)) > 30;
        return rich(colours_[(size_t)(std::max_element(count.begin(), count.end()) - count.begin())]);
    }

    const Tile& tile_;
    std::array<Rgb, 16> colours_;
};

} // namespace

int half_ground(const Emblem& e) {
    const int f = e.frame;
    switch (e.what) {
    case E_SLANT_PIPES: case E_SLANT_BARREL: case E_METAL_HALF: return 14;
    case E_STONES: return f == 1 || f == 2 ? 13 : f == 3 ? 2 : 0;
    case E_COPING: return f == 0 ? 3 : f == 1 ? 2 : f == 2 ? 11 : 9;
    case E_CLAY: return f & 1 ? 14 : 0;
    case E_HOUSE: return f == 1 ? 14 : f == 4 ? 3 : 0;
    case E_GOLD: return f == 1 ? 13 : 0;
    case E_COUNTRY: return f == 2 ? 7 : f == 3 ? 11 : 3;
    case E_SNOW_BRIDGE: return f == 4 ? 11 : f == 5 ? 13 : 0;
    default: return 0;
    }
}

int ground_corner(const Emblem& e) {
    const int corners = half_ground(e);
    return corners == 14 ? 3 : corners == 13 ? 2 : corners == 11 || corners == 2 ? 1 : 0;
}

EmblemColours emblem_colours(const Emblem& e, const Tile& tile) {
    const Reader picture(tile);
    EmblemColours colours;
    const std::vector<Place>& places = places_of(e);
    for (size_t i = 0; i < places.size(); i++) colours.part[i] = picture.rich_at(places[i].across, places[i].down);

    switch (e.what) {
    case E_LAMP: colours.lamp = picture.lamp(TILE / 2, TILE / 2, 1); break;
    case E_LAMP_CORNER: colours.lamp = picture.lamp(0, 1, 1.04f); break;
    case E_STONES: case E_COPING: case E_OCTAGON: picture.read_stone(e.what, e.frame, colours); break;
    case E_SKULL: picture.read_stone(E_STONES, 7, colours); break;
    case E_STONE_FACE: case E_STONE_GRIN: case E_STONE_MOUTH: picture.read_stone(E_STONES, 0, colours); break;
    case E_PIG: case E_COW: case E_DOG: case E_PENGUIN: case E_HOUSE: colours.bricks = picture.bricks(); break;
    default: break;
    }
    if (half_ground(e)) picture.read_ground(ground_corner(e), colours);
    const Rgb beside = picture.rich_at(LAST - 1, LAST - 1);
    colours.on_white = std::min({beside.r, beside.g, beside.b}) > 230;
    return colours;
}

std::vector<Rgb*> colours_used(const Emblem& e, EmblemColours& colours) {
    std::vector<Rgb*> used;
    for (size_t i = 0; i < places_of(e).size(); i++) used.push_back(&colours.part[i]);
    switch (e.what) {
    case E_LAMP: case E_LAMP_CORNER: for (Rgb& ring : colours.lamp) used.push_back(&ring); break;
    case E_STONES: case E_COPING: case E_OCTAGON: case E_SKULL: case E_STONE_FACE: case E_STONE_GRIN: case E_STONE_MOUTH:
        used.insert(used.end(), {&colours.stone, &colours.side, &colours.dent, &colours.joint}); break;
    case E_PIG: case E_COW: case E_DOG: case E_PENGUIN: case E_HOUSE: for (Rgb& brick : colours.bricks) used.push_back(&brick); break;
    default: break;
    }
    if (colours.on_cobbles) used.push_back(&colours.cobbles);
    return used;
}

} // namespace ground
