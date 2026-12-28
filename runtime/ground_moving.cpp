// ground_moving.cpp - the rewrite, family OURS_GROUND: what moves on the ground by itself (ground.h): the squares that show one
// picture after another, a crate pad's too, and the bubbles of lava.
#include "ground.h"
#include "effects.h"
#include "units.h"

namespace terrain {
namespace {

const u32 MOVING_SQUARES = ra(0x800BB400u), MOVING_COUNT = ra(0x800BB404u);   // -> the first; how many there are
const u32 FRAMES_OF_ALL = ra(0x800BB3FCu);                                    // -> the first (ground_square)
u32 frame_numbered(u32 number) { return mem_read32(FRAMES_OF_ALL) + number * ground_square::SIZE; }

void show_frame(u32 the_square, u32 frame) {
    for (u32 i = 0; i < ground_square::CORNERS; i++) ground_square::picture_at.set(the_square, i, ground_square::picture_at(frame, i));
    ground_square::palette.set(the_square, ground_square::palette(frame));
    ground_square::page.set(the_square, ground_square::page(frame));
}

// The first frame of the next round. When it turns round, the last one was seen already
u32 next_round(CPU* c, u32 one, u32 the_square, u32 now) {
    using namespace moving_square;
    const u32 how = mode(one);
    if (how & TURNS_ROUND) now = (now ^ BACKWARDS) - FRAME;
    now = (u16)(now + (frames(one) - 1) * FRAME);
    if (now & BACKWARDS) return now;
    now += how & WAITS_BY_CHANCE ? moving_square::wait(one) * (random_number(c) % 4096) >> 12 : moving_square::wait(one);
    if (how & GOES_ON) return now;
    ground_square::shape.set(the_square, (u16)(ground_square::shape(the_square) & ~ground_square::MOVES));
    return 0;
}

void step_square(CPU* c, u32 one) {
    using namespace moving_square;
    const u32 the_square = mem_read32(SQUARES) + moving_square::square(one) * ground_square::SIZE;
    if (!(ground_square::shape(the_square) & ground_square::MOVES)) return;
    u32 at = now(one);
    if (at & STEPS) {
        now.set(one, (u16)(at - 1));
        return;
    }
    at = at & FRAMES ? at - FRAME : next_round(c, one, the_square, at);
    at = (u16)(at + step(one));
    const u32 left = (at & FRAMES) / FRAME;
    show_frame(the_square, frame_numbered(first_frame(one) + (at & BACKWARDS ? left : frames(one) - 1 - left)));
    now.set(one, (u16)at);
}

} // namespace

// ENG 800A921C (): a step of the squares whose picture moves
void step_moving_squares(CPU* c) {
    const s32 count = (s32)mem_read32(MOVING_COUNT);
    for (s32 i = 0; i < count; i++) step_square(c, mem_read32(MOVING_SQUARES) + (u32)i * moving_square::SIZE);
}

// ENG 800A7AB0 (a crate pad, a colour): the squares of the pad are drawn in the colour of a team. They are two by two, and all of
// them move; a wide pad of the port's has three by three (big_pad.cpp)
void colour_pad(CPU* c) {
    const u32 pad = c->r[4], colour = c->r[5];
    const u32 FIRST_PALETTE = ra(0x800C04BCu);          // that of colour 0
    constexpr u32 PALETTES_APART = 64;
    const u32 palette = mem_read16(FIRST_PALETTE) + colour * PALETTES_APART;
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
            ground_square::palette.set(frame_numbered(moving_square::first_frame(one) + frame), (u16)palette);
    }
}

// ENG 800A9034 (): now and then a bubble bursts somewhere in the lava in view
void step_lava(CPU* c) {
    const u32 blocks = view_blocks::count();
    if (!blocks) return;
    constexpr u32 BLOCK = 8 * SQUARE;
    const u32 block = view_blocks::number_of(random_number(c) / 16 % 256 % blocks);
    const auto somewhere_in = [&](u32 of_block, u32 half_the_map) { return (s16)(of_block * BLOCK - half_the_map + random_number(c) % BLOCK); };
    Vector place = {0, 0, 0};
    place.x = somewhere_in(block % MAP_BW, MAP_HX);
    place.z = somewhere_in(block / MAP_BW, MAP_HZ);
    if (kind_at(place) != LAVA) return;

    const StackRoom room(c, effects::PLACE_BYTES);
    write_vector(room.address(), place);
    place.y = (s32)shots::call_game(c, effects::ROUTINE_GROUND_HEIGHT, room.address());
    write_vector(room.address(), place);
    constexpr u32 PUFFS = 4, PUFF = 6, RED = 0xC0;     // red with more or less green
    for (u32 i = 0; i < PUFFS; i++) {
        const u32 colour = RED + (random_number(c) % 128 << 8);
        const u32 effect = effects::take_effect(c);
        const u32 size = 120 + random_number(c) % 128;
        show_cloud(c, effect, room.address(), 0, {PUFF, size, colour, colour >> 2 & shots::QUARTERED});
    }
}

// ENG 800A7BA4 (the colour of a team, -1 none, -> a place): what comes down where a unit died, a gravestone (unit_dying.cpp). There
// are ten, kept after the level's own scenery; the eleventh takes the place of the first
void drop_gravestone(CPU* c) {
    const u32 FIRST_SCENERY = ra(0x800BB40Cu), SCENERY_COUNT = ra(0x800BE000u);
    const u32 NEXT = ra(0x800C04C4u), MODEL = ra(0x800C04C0u);
    constexpr u32 GRAVESTONES = 10;
    constexpr s32 ABOVE = 3600;                        // it falls from so high
    const s32 colour = (s32)c->r[4] == -1 ? 0 : (s32)c->r[4];
    const Vector place = vector_at(c->r[5]);
    const u32 number = mem_read32(NEXT);
    const u32 one = mem_read32(FIRST_SCENERY) + (number + (u32)(s32)(s16)mem_read16(SCENERY_COUNT)) * scenery::SIZE;
    mem_write32(NEXT, (s32)number + 1 < (s32)GRAVESTONES ? number + 1 : 0);

    if (scenery::flags(one) & scenery::GRAVESTONE) {
        const u32 ROUTINE_SHOW_FLASH = ra(0x80087178u);     // (an effect, -> a place, its size, how much smaller it gets)
        const u32 ROUTINE_MAKE_BODY_SINGLE = ra(0x80081BE0u);
        shots::call_game(c, ROUTINE_SHOW_FLASH, effects::take_small_effect(c), one + thing::POSITION, 500, 250);
        shots::call_game(c, ROUTINE_MAKE_BODY_SINGLE, one);
    }
    scenery::flags.set(one, scenery::flags(one) | scenery::GRAVESTONE | scenery::FALLS);
    write_vector(one + thing::POSITION, {place.x, place.y - ABOVE, place.z});
    write_vector(one + thing::ANGLES, {0, (s32)(random_number(c) % 4096), 0});
    const u32 ROUTINE_MATRIX_OF_ANGLES = ra(0x800B1000u);   // (-> three angles, -> the 3 x 3 matrix to make of them)
    shots::call_game(c, ROUTINE_MATRIX_OF_ANGLES, one + thing::ANGLES, scenery::turned.at(one, 0));
    thing::skeleton.set(one, mem_read32(MODEL));
    const u32 ROUTINE_MEASURE_SCENERY = ra(0x8008FC98u);    // (one): its body is made from its model
    shots::call_game(c, ROUTINE_MEASURE_SCENERY, one);
    scenery::shown_colour.set(one, (s16)colour);
    scenery::own_colour.set(one, (s16)colour);
    mem_write16(one + thing::SPEED + 2, 0);
    const u32 ROUTINE_START_MOVING = ra(0x80091A50u);       // (a piece of scenery): it takes a step with the others from now on
    shots::call_game(c, ROUTINE_START_MOVING, one);
}

} // namespace terrain
