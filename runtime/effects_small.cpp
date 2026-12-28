// effects_small.cpp - the rewrite, family OURS_EFFECTS: the small effects (effects.h): marks on the ground and bursts of
// light, the glow where something meets the edge of the map, pieces that fly off, and bolts from one place to another.
#include "effects.h"
#include <algorithm>
#include <cstdlib>
#include <set>

namespace effects {
namespace {

const u32 WEST = ra(0x800C04FCu), NORTH = ra(0x800C0504u), EAST = ra(0x800C0510u), SOUTH = ra(0x800C0518u);   // the edges of the map
s32 edge(u32 which) { return (s16)mem_read16(which); }

constexpr u32 DISTANCE_TO_PICTURE = 0x1F800382u;   // s16: how wide the view is: the larger, the narrower
constexpr s32 USUAL_DISTANCE = 772;

void begin_small(u32 effect, u32 routines, u32 look, u32 size) {
    small_effect::age.set(effect, 0);
    small_effect::look.set(effect, (u16)look);
    small_effect::size.set(effect, (u16)size);
    small_effect::routines.set(effect, routines);
}

// -> 1 as long as it is not older than so many steps
u32 grow_older(u32 effect, u32 lifetime) {
    const u32 age = small_effect::age(effect);
    if (age >= lifetime) return 0;
    small_effect::age.set(effect, (u16)(age + 1));
    return 1;
}

}  // namespace

// ---------------------------------------------------------------- marks on the ground and bursts of light

u32 make_mark_at(CPU* c, u32 effect, u32 at, u32 size, s32 above) {
    if (!effect) return 0;
    copy_place(effect, at);
    small_effect::y.set(effect, (u16)(small_effect::y(effect) - above));
    begin_small(effect, BURST_ROUTINES, MARK, size);
    small_effect::chance.set(effect, (u16)random_number(c));
    return effect;
}

u32 make_burst_at(u32 effect, u32 look, u32 at, u32 size, s32 above) {
    if (!effect) return 0;
    copy_place(effect, at);
    small_effect::y.set(effect, (u16)(small_effect::y(effect) - above));
    begin_small(effect, BURST_ROUTINES, look, size);
    if (look == FADING) small_effect::age.set(effect, FADING_STEPS);
    return effect;
}

// ENG 80087178: makes the mark an explosion leaves on the ground.
// in: the small effect, -> its place, its size, how much higher it lies. out: the small effect
u32 make_mark(CPU* c) { return make_mark_at(c, c->r[4], c->r[5], (u16)c->r[6], (s32)c->r[7]); }

// ENG 800871F0: makes a burst of light.
// in: the small effect, how it looks (BurstLook), -> its place, its size; how much higher it is. out: the small effect
u32 make_burst(CPU* c) {
    return make_burst_at(c->r[4], (u16)c->r[5], c->r[6], (u16)c->r[7], (s32)stacked_argument(c, 0));
}

namespace {

constexpr u32 LASTING_STEPS = 51;

// A small burst somewhere on a ball around it, above the ground, which grows smaller with it
void throw_burst(CPU* c, u32 burst) {
    constexpr s32 WIDEST = 192, NARROWEST = 60;    // 256 is its size
    const s32 left = (s32)LASTING_STEPS - small_effect::age(burst), size = small_effect::size(burst);
    const s32 reach = size * (left * WIDEST / (s32)LASTING_STEPS + NARROWEST) >> 8;
    const s32 around = (s32)random_number(c), tilt = (s32)random_number(c);
    const Vector aside = {reach * sine(around) >> 12, -abs(reach * cosine(tilt) >> 12), (reach * cosine(around) >> 12) * sine(tilt) >> 12};

    const StackRoom room(c, PLACE_BYTES);
    copy_place(room.address(), burst);
    write_vector(room.address(), sum(vector_at(burst), aside));
    const u32 look = random_number(c) & 1 ? MARK : BURST_4, effect = take_small_effect(c);
    const u32 its_size = (u32)size * ((random_number(c) & 31) + 31) >> 8;
    make_burst_at(effect, look, room.address(), (u16)its_size, 0);
}

// Two sparks, the second from where the first began
void throw_sparks(CPU* c, u32 burst) {
    constexpr u32 SPARK_COLOUR = 0x808080;
    constexpr u8 SPARK_PICTURE = 3;
    constexpr s32 SMALLEST = 4;
    const s32 light = small_effect::size(burst) * small_effect::age(burst) * (s32)(random_number(c) & 0xFF);
    const s32 reach = (light >> 8) / 24;

    const StackRoom room(c, PLACE_BYTES);
    const u32 at = room.address();
    copy_place(at, burst);
    for (u32 i = 0; i < 2; i++) {
        const s32 around = (s32)random_number(c), tilt = (s32)random_number(c);
        const Vector aside = {reach * sine(around) >> 12, -(abs(sine(tilt)) >> 5), (reach * cosine(around) >> 12) * sine(tilt) >> 12};
        write_vector(at, sum(vector_at(at), aside));
        random_number(c);                          // the game draws one only to see that it is not below 0
        const s32 upwards = -((s32)(random_number(c) & 63) / 4);
        const u32 effect = take_effect(c), size = (u32)(reach / 4 > SMALLEST ? reach / 4 : SMALLEST);
        if (!make_spark_at(c, effect, at, {0, upwards, 0}, size)) continue;
        seen_effect::colour.set(effect, SPARK_COLOUR);
        seen_effect::look.set(effect, SPARK_PICTURE);
    }
}

}  // namespace

// ENG 80087684: a step of a mark or a burst.
// in: the small effect. out: 0 when it is over
u32 step_burst(CPU* c) {
    constexpr u32 USUAL_STEPS = 25, SHORT_STEPS = 13, LAST_THROW = 36;
    const u32 burst = c->r[4], age = small_effect::age(burst);
    switch (small_effect::look(burst)) {
    case SHORT_3: case SHORT_6: return grow_older(burst, SHORT_STEPS);
    case LASTING:
        if (age < LAST_THROW && age & 1) throw_burst(c, burst);
        return grow_older(burst, LASTING_STEPS);
    case FADING:                                   // its steps are counted down
        small_effect::age.set(burst, (u16)(age - 1));
        if (small_effect::age(burst) & 1) throw_sparks(c, burst);
        return small_effect::age(burst) != 0;
    default: return grow_older(burst, USUAL_STEPS);
    }
}

// ---------------------------------------------------------------- the glow at the edge of the map

namespace {
s32 nearer(s32 place, s32 low, s32 high) { return place < (low + high) >> 1 ? low : high; }
}

namespace {
std::set<u32> s_beside_another;                    // the glows that began so

void note_whether_beside(u32 glow) {
    s_beside_another.erase(glow);
    const Vector place = vector_at(glow);
    const s64 near_by = (s64)small_effect::size(glow) * 2;
    for (const u32 other : small_effects_there_are()) {
        if (other == glow || small_effect::routines(other) != GLOW_ROUTINES || began_beside_another(other)) continue;
        const Vector there = vector_at(other);
        const s64 x = there.x - place.x, y = there.y - place.y, z = there.z - place.z;
        if (x * x + y * y + z * z < near_by * near_by) { s_beside_another.insert(glow); return; }
    }
}
}

bool began_beside_another(u32 glow) { return s_beside_another.count(glow) != 0; }

// It goes to the nearest edge
u32 make_edge_glow_at(u32 effect, const Vector& place, u32 size) {
    if (!effect) return 0;
    const s32 west = edge(WEST), east = edge(EAST), north = edge(NORTH), south = edge(SOUTH);
    const s32 to_side = std::min(abs(place.x - west), abs(east - place.x));
    const s32 to_end = std::min(abs(place.z - north), abs(south - place.z));
    const bool at_side = to_side < to_end;
    begin_small(effect, GLOW_ROUTINES, at_side ? ALONG_Z : ALONG_X, size);
    write_vector(effect, at_side ? Vector{nearer(place.x, west, east), place.y, place.z}
                                 : Vector{place.x, place.y, nearer(place.z, north, south)});
    note_whether_beside(effect);
    return effect;
}

// ENG 80087264: makes the glow of something that meets the edge of the map.
// in: the small effect, its x, y and z; its size. out: the small effect
u32 make_edge_glow(CPU* c) {
    const Vector place = {(s16)c->r[5], (s16)c->r[6], (s16)c->r[7]};
    return make_edge_glow_at(c->r[4], place, (u16)stacked_argument(c, 0));
}

// ENG 80087474: makes such a glow anywhere.
// in: the small effect, -> its place, its size, which way it is turned (GlowSide). out: the small effect
u32 make_glow(CPU* c) {
    const u32 effect = c->r[4];
    if (!effect) return 0;
    copy_place(effect, c->r[5]);
    begin_small(effect, GLOW_ROUTINES, c->r[7], c->r[6]);
    note_whether_beside(effect);
    return effect;
}

// ENG 80087B0C: a step of a glow.
// in: the glow. out: 0 when it is over
u32 step_glow(CPU* c) {
    constexpr u32 GLOW_STEPS = 10;
    return grow_older(c->r[4], GLOW_STEPS);
}

// ---------------------------------------------------------------- a piece that flies off

// ENG 800874C0: makes a piece that flies off.
// in: the small effect, -> its place, its colour. out: the small effect
u32 make_piece(CPU* c) {
    const u32 piece = c->r[4];
    if (!piece) return 0;
    copy_place(piece, c->r[5]);
    small_effect::age.set(piece, 0);
    small_effect::colour.set(piece, c->r[6]);
    small_effect::routines.set(piece, PIECE_ROUTINES);
    small_effect::speed.set(piece, 0, (s16)((s32)(random_number(c) & 255) - 128));
    small_effect::speed.set(piece, 1, (s16)-(s32)(random_number(c) & 127));
    small_effect::speed.set(piece, 2, (s16)((s32)(random_number(c) & 255) - 128));
    small_effect::bounces.set(piece, (s16)(random_number(c) & 3));
    small_effect::look.set(piece, (u16)random_number(c));
    return piece;
}

namespace {

bool is_on_the_map(const Vector& place) {
    return place.x > edge(WEST) && place.z > edge(NORTH) && place.x < edge(EAST) && place.z < edge(SOUTH);
}

// It keeps half its speed. -> 0: it was its last time, and it leaves a mark
u32 bounce(CPU* c, u32 piece, s32 ground) {
    constexpr u32 MARK_SIZE = 600;
    small_effect::y.set(piece, (u16)ground);
    small_effect::bounces.set(piece, (s16)(small_effect::bounces(piece) - 1));
    if (small_effect::bounces(piece) == -1) {
        make_mark_at(c, take_small_effect(c), piece, MARK_SIZE, 0);
        return 0;
    }
    const Vector speed = vector_at(small_effect::speed.at(piece, 0));
    write_vector(small_effect::speed.at(piece, 0), {speed.x / 2, -speed.y / 2, speed.z / 2});
    return 1;
}

}  // namespace

// ENG 80087B34: a step of a flying piece.
// in: the piece. out: 0 when it is over
u32 step_piece(CPU* c) {
    constexpr s32 GRAVITY = 16;
    constexpr u32 GLOW_SIZE = 512;
    const u32 piece = c->r[4];
    const Vector speed = vector_at(small_effect::speed.at(piece, 0));
    write_vector(piece, sum(vector_at(piece), speed));
    small_effect::speed.set(piece, 1, (s16)(speed.y + GRAVITY));

    const Vector place = vector_at(piece);
    if (!is_on_the_map(place)) {
        make_edge_glow_at(take_small_effect(c), place, GLOW_SIZE);
        return 0;
    }
    const s32 ground = (s32)call_game(c, ROUTINE_GROUND_HEIGHT, piece);
    if (ground < place.y && !bounce(c, piece, ground)) return 0;
    small_effect::age.set(piece, (u16)(small_effect::age(piece) + 1));
    return 1;
}

// ---------------------------------------------------------------- a bolt

// ENG 80087574: makes a bolt from one place to another.
// in: the small effect, -> where it begins, -> where it ends, its width; how it looks (BoltLook), not 0: its beginning
// moves along with the first place. out: the small effect
u32 make_bolt(CPU* c) {
    const u32 bolt = c->r[4], begins_at = c->r[5], ends_at = c->r[6], width = (u16)c->r[7];
    if (!bolt) return 0;
    const bool moves_along = stacked_argument(c, 1) != 0;
    if (!moves_along) copy_place(bolt, begins_at);
    small_effect::follows.set(bolt, moves_along ? begins_at : 0);
    copy_place(small_effect::end.at(bolt, 0), ends_at);
    // drawn as wide in a view of any width
    const s32 seen_width = (s32)width * (s16)mem_read16(DISTANCE_TO_PICTURE) / USUAL_DISTANCE;
    begin_small(bolt, BOLT_ROUTINES, stacked_argument(c, 0), (u32)seen_width);
    small_effect::chance.set(bolt, (u16)random_number(c));
    return bolt;
}

namespace {

// How long a bolt lasts, by its look
constexpr u32 BOLT_ENDS_AT[BOLT_LOOKS] = {5, 21, 9, 9, 8, 2, 5, 9, 16};
constexpr u32 OTHERS_END_AT = 2;

void jump(u32 bolt) {
    constexpr u32 LITTLE = 16, ANOTHER_SHAPE = 4096;
    const bool odd = small_effect::age(bolt) & 1;
    small_effect::chance.set(bolt, (u16)(small_effect::chance(bolt) + (odd ? LITTLE : ANOTHER_SHAPE)));
}

// Smoke where it ends, red to yellow
void smoke_at_end(CPU* c, u32 bolt) {
    constexpr u8 SMOKE_PICTURE = 3;
    constexpr u32 QUARTER_OF_IT = 0x3F30;          // what of the green and the red is left when a quarter is taken
    const u32 colour = (random_number(c) & 127) << 8 | 0xC0;
    const u32 kind = random_number(c) & 1 ? EVERY_WAY : SPLASH, cloud = take_effect(c);
    const s32 size = (s32)(random_number(c) & 255) + 240;
    make_cloud_at(cloud, small_effect::end.at(bolt, 0), 0, {kind, size, SMOKE_PICTURE, colour, colour >> 2 & QUARTER_OF_IT});
}

}  // namespace

// ENG 80087CE4: a step of a bolt.
// in: the bolt. out: 0 when it is over
u32 step_bolt(CPU* c) {
    constexpr u32 SMOKES_FROM = 4;
    const u32 bolt = c->r[4], look = small_effect::look(bolt);
    small_effect::age.set(bolt, (u16)(small_effect::age(bolt) + 1));
    const u32 age = small_effect::age(bolt);
    if (look == JUMPS_2 || look == JUMPS_3) jump(bolt);
    if (look == SMOKES && age >= SMOKES_FROM) smoke_at_end(c, bolt);
    return age < (look < BOLT_LOOKS ? BOLT_ENDS_AT[look] : OTHERS_END_AT);
}

}
