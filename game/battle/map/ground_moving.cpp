// ground_moving.cpp - what moves on the ground by itself (ground.h): the squares that show one
// picture after another, a crate pad's too, and the bubbles of lava.
#include "ground.h"
#include "ground_look.h"
#include "game/battle/camera/view_routines.h"
#include "game/battle/crates/big_pad_routines.h"
#include "game/battle/pictures/thing_pictures.h"
#include "game/battle/effects/effects.h"
#include "game/battle/buddies/units.h"
#include "game/battle/maths/matrices.h"
#include "game/battle/map/scenery.h"
#include "game/battle/physics/physics.h"
#include "shared/team_colours.h"
#include <vector>

namespace terrain {
namespace {

void show_frame(u32 the_square, u32 frame) {
    for (u32 i = 0; i < ground_square::CORNERS; i++) ground_square::picture_at.set(the_square, i, ground_square::picture_at(frame, i));
    ground_square::colours.set(the_square, ground_square::colours(frame));
    ground_square::sheet.set(the_square, ground_square::sheet(frame));
}

// The first frame of the next round. When it turns round, the last one was seen already
u32 next_round(u32 one, u32 the_square, u32 now) {
    using namespace moving_square;
    const u32 how = mode(one);
    if (how & TURNS_ROUND) now = (now ^ BACKWARDS) - FRAME;
    now = (u16)(now + (frames(one) - 1) * FRAME);
    if (now & BACKWARDS) return now;
    now += how & WAITS_BY_CHANCE ? moving_square::wait(one) * (random_number() % 4096) >> 12 : moving_square::wait(one);
    if (how & GOES_ON) return now;
    ground_square::shape.set(the_square, (u16)(ground_square::shape(the_square) & ~ground_square::MOVES));
    return 0;
}

void step_square(u32 one) {
    using namespace moving_square;
    const u32 the_square = mem_read32(SQUARES) + moving_square::square(one) * ground_square::SIZE;
    if (!(ground_square::shape(the_square) & ground_square::MOVES)) return;
    u32 at = now(one);
    if (at & STEPS) {
        now.set(one, (u16)(at - 1));
        return;
    }
    at = at & FRAMES ? at - FRAME : next_round(one, the_square, at);
    at = (u16)(at + step(one));
    const u32 left = (at & FRAMES) / FRAME;
    show_frame(the_square, frame_numbered(first_frame(one) + (at & BACKWARDS ? left : frames(one) - 1 - left)));
    now.set(one, (u16)at);
}

u32 s_pad_colours;                                     // the row of the first team's colour (team_colours.h), the others' after it

// Sixteen shades of it, from the darkest to itself
thing_pictures::Row shades_of(u32 colour) {
    thing_pictures::Row shades;
    for (u32 i = 0; i < thing_pictures::IN_ROW; i++) {
        const auto shade = [&](u32 whole) { return whole * (i + 1) / thing_pictures::IN_ROW >> 3; };   // of 8 bits, 5
        shades[i] = (u16)(shade(team_colours::red(colour)) | shade(team_colours::green(colour)) << 5 | shade(team_colours::blue(colour)) << 10);
    }
    return shades;
}

} // namespace

void step_moving_squares() {
    const s32 count = (s32)mem_read32(MOVING_COUNT);
    for (s32 i = 0; i < count; i++) step_square(mem_read32(MOVING_SQUARES) + (u32)i * moving_square::SIZE);
}

void make_pad_colours() {
    std::vector<thing_pictures::Row> rows;
    for (const team_colours::TeamColour& its : team_colours::ALL) rows.push_back(shades_of(its.plain));
    s_pad_colours = thing_pictures::add_rows(rows);
}

// Its squares are two by two, and all of them move; a wide pad of the port's has three by three (big_pad.cpp)
void colour_pad(u32 pad, u32 colour) {
    const u32 colours = s_pad_colours + colour;
    const Cell first = square_with(pad::x(pad), pad::z(pad));
    const auto is_in = [](u32 place, u32 first_place) {
        const u32 of_two = big_pad_tile(place, first_place);
        return of_two == first_place || of_two == first_place + 1;
    };
    const s32 count = (s32)mem_read32(MOVING_COUNT);
    for (s32 i = 0; i < count; i++) {
        const u32 one = mem_read32(MOVING_SQUARES) + (u32)i * moving_square::SIZE, number = moving_square::square(one);
        if (!is_in(number % MAP_W, (u32)first.column) || !is_in(number / MAP_W, (u32)first.row)) continue;
        for (u32 frame = 0; frame < moving_square::frames(one); frame++)
            ground_square::colours.set(frame_numbered(moving_square::first_frame(one) + frame), (u16)colours);
    }
}

std::optional<int> colour_of_pad(u32 colours) {
    const bool is_a_pads = colours >= s_pad_colours && colours - s_pad_colours < (u32)team_colours::COLOURS;
    return is_a_pads ? std::optional<int>((int)(colours - s_pad_colours)) : std::nullopt;
}

void step_lava(CPU* c) {                               // ENG 800A9034
    const u32 blocks = view_blocks::count();
    if (!blocks) return;
    constexpr u32 BLOCK = 8 * SQUARE;
    const u32 block = view_blocks::number_of(random_number() / 16 % 256 % blocks);
    const auto somewhere_in = [&](u32 of_block, u32 half_the_map) { return (s16)(of_block * BLOCK - half_the_map + random_number() % BLOCK); };
    Vector place = {0, 0, 0};
    place.x = somewhere_in(block % MAP_BW, MAP_HX);
    place.z = somewhere_in(block / MAP_BW, MAP_HZ);
    if (kind_at(place) != LAVA) return;

    place.y = height_at(place.x, place.z);
    const StackRoom room(c, effects::PLACE_BYTES);
    write_vector(room.address(), place);
    constexpr u32 PUFFS = 4, PUFF = 6, RED = 0xC0;     // red with more or less green
    for (u32 i = 0; i < PUFFS; i++) {
        const u32 colour = RED + (random_number() % 128 << 8);
        const u32 effect = effects::take_effect(c);
        const u32 size = 120 + random_number() % 128;
        show_cloud(effect, room.address(), 0, {PUFF, size, colour, colour >> 2 & shots::QUARTERED});
    }
}

// There are ten, kept after the level's own scenery; the eleventh takes the place of the first
void drop_gravestone(CPU* c, s32 colour, const Vector& place) {
    const u32 FIRST_SCENERY = ra(0x800BB40Cu), SCENERY_COUNT = ra(0x800BE000u);
    const u32 NEXT = ra(0x800C04C4u);
    constexpr s32 ABOVE = 3600;                        // it falls from so high
    const u32 number = mem_read32(NEXT);
    const u32 one = mem_read32(FIRST_SCENERY) + (number + (u32)(s32)(s16)mem_read16(SCENERY_COUNT)) * scenery::SIZE;
    mem_write32(NEXT, (s32)number + 1 < (s32)scenery::GRAVESTONES ? number + 1 : 0);

    if (scenery::flags(one) & scenery::GRAVESTONE) {
        effects::make_mark_at(effects::take_small_effect(c), one + thing::POSITION, 500, 250);
        physics::make_single(one);
    }
    scenery::flags.set(one, scenery::flags(one) | scenery::GRAVESTONE | scenery::FALLS);
    write_vector(one + thing::POSITION, {place.x, place.y - ABOVE, place.z});
    write_vector(one + thing::ANGLES, {0, (s32)(random_number() % 4096), 0});
    maths::write_matrix(scenery::turned.at(one, 0), maths::turning(vector_at(one + thing::ANGLES)));
    thing::skeleton.set(one, mem_read32(GRAVESTONE_MODEL));
    scenery_ours::measure_body(c, one);
    scenery::shown_colour.set(one, (s16)colour);
    scenery::own_colour.set(one, (s16)colour);
    thing::speed.set(one, 1, 0);
    scenery_ours::start_moving(one);
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
void step_moving_squares(CPU*) { step_moving_squares(); }                                                   // ENG 800A921C
void colour_pad(CPU* c) { colour_pad(c->r[4], c->r[5]); }                                                // ENG 800A7AB0
void drop_gravestone(CPU* c) {                                                                              // ENG 800A7BA4
    const s32 colour = (s32)c->r[4];                   // a team's, -1 none
    drop_gravestone(c, colour == -1 ? 0 : colour, vector_at(c->r[5]));
}

} // namespace terrain
