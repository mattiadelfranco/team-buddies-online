// ground_load.cpp - the rewrite, family OURS_GROUND: how a level's ground, and what stands on it, is read from its file when a battle
// is loaded (ground.h). The level editor's docs/FORMATS.md describes the files.
#include "ground_load.h"
#include "scenery.h"
#include "game/battle/buddies/units.h"
#include <algorithm>

namespace terrain {
namespace {

// ---------------------------------------------------------------- the terrain's file
// Its records come one after the other: this is where the next is
struct Reader {
    u32 at;
    u32 number() { return mem_read16(pass(2)); }
    u32 pass(u32 bytes) { const u32 here = at; at += bytes; return here; }
};

using scenery_ours::at_place;
const u32 FIRST_SCENERY = scenery_ours::FIRST, SCENERY_COUNT = scenery_ours::COUNT;
const u32 PLACED_VEHICLES = ra(0x800BB410u), PLACED_VEHICLE_COUNT = ra(0x800BB408u);
const u32 NEXT_GRAVESTONE = ra(0x800C04C4u), MODEL_OF_GRAVESTONE = ra(0x800C04C0u);

s32 along_x(s32 in_file) { return in_file * 64 - (s32)MAP_HX; }
s32 along_z(s32 in_file) { return (s32)MAP_HZ - in_file * 64; }
u32 angle_kept(u32 angle) { return angle & 0xFFF; }

// What draws a model, by the model's name
u32 figure_of(CPU* c, u32 name) {
    const u32 ROUTINE_NEW_FIGURE = ra(0x800ADA68u);    // () -> a figure
    const u32 ROUTINE_FIND_MODEL = ra(0x800AD874u);    // (-> its name) -> a model
    const u32 the_figure = shots::call_game(c, ROUTINE_NEW_FIGURE);
    figure::model.set(the_figure, 0);
    figure::bones.set(the_figure, 0);
    figure::model.set(the_figure, shots::call_game(c, ROUTINE_FIND_MODEL, name));
    return the_figure;
}

// The picture "Sediment", if the level has one
void find_sediment(CPU* c) {
    const u32 ROUTINE_FIND_PICTURE = ra(0x8004126Cu);  // (its name, 1: it may be lacking) -> it, 0 none
    const u32 ROUTINE_SET_PICTURE = ra(0x8009F4ECu);   // (where, a picture, its colours): that can be drawn from there
    const u32 NAME = ra(0x80054280u), SEDIMENT = ra(0x800C04C8u);
    const u32 its_picture = shots::call_game(c, ROUTINE_FIND_PICTURE, NAME, 0);
    if (its_picture) shots::call_game(c, ROUTINE_SET_PICTURE, SEDIMENT, its_picture, palette_of(c, its_picture));
}

void empty_scenery(CPU* c) {
    const u32 ROUTINE_NEW_SCENERY = ra(0x8008F8A8u);   // (one, 1)
    constexpr u32 COUNT_BYTES = 8;                     // before the first: how many there is room for
    const u32 places = scenery_ours::count() + scenery::GRAVESTONES;
    mem_write32(FIRST_SCENERY, 0);
    const u32 room = take(c, places * scenery::SIZE + COUNT_BYTES, TO_STAY);
    mem_write32(room, places);
    for (u32 i = 0; i < places; i++) shots::call_game(c, ROUTINE_NEW_SCENERY, room + COUNT_BYTES + i * scenery::SIZE, 1);
    mem_write32(FIRST_SCENERY, room + COUNT_BYTES);
    mem_write32(NEXT_GRAVESTONE, 0);
}

// It stands upright: one that the file has upside down is turned half round instead
void place_scenery(CPU* c, u32 one, u32 in_file, u32 names) {
    namespace piece = scenery_in_file;
    constexpr s32 UPSIDE_DOWN = 500, HALF_ROUND = 2048;
    const u32 turn = abs(piece::tilt(in_file)) > UPSIDE_DOWN ? angle_kept(HALF_ROUND - piece::turned(in_file)) : piece::turned(in_file);
    write_vector(one + thing::POSITION, {along_x(piece::x(in_file)), -(piece::y(in_file) * 64), along_z(piece::z(in_file))});
    write_vector(one + thing::ANGLES, {0, (s32)angle_kept(0 - turn), 0});

    // its matrix is of the angle the other way round, as the drawing wants it
    const u32 ROUTINE_MATRIX_OF_ANGLES = ra(0x800B1000u);   // (-> three angles, -> the 3 x 3 matrix to make of them)
    const StackRoom angles(c, 8);
    write_vector(angles.address(), {0, (s32)turn, 0});
    shots::call_game(c, ROUTINE_MATRIX_OF_ANGLES, angles.address(), scenery::turned.at(one, 0));

    thing::skeleton.set(one, figure_of(c, names + piece::model(in_file) * piece::NAME_BYTES));
    const u32 ROUTINE_BECOME_TYPE = ra(0x8008FA7Cu);   // (a piece of scenery, the number of its type)
    shots::call_game(c, ROUTINE_BECOME_TYPE, one, (u32)(s32)piece::type(in_file));
}

// The models' names, then the pieces. On a map with more teams than its own the port adds some (six.cpp)
void read_scenery(CPU* c, Reader& file, u32 name_count) {
    const u32 names = file.pass(name_count * scenery_in_file::NAME_BYTES);
    empty_scenery(c);
    for (u32 i = 0; i < mem_read16(SCENERY_COUNT); i++) {
        u32 in_file = g_six || six_hill() ? six_added_scenery(i) : 0;
        if (!in_file) in_file = file.pass(scenery_in_file::SIZE);
        place_scenery(c, at_place(i), in_file, names);
    }
}

// Where the level wants vehicles and turrets: ENG 800A8780 puts them there when the battle begins
void read_placed_vehicles(CPU* c, Reader& file) {
    namespace piece = scenery_in_file;
    const u32 count = file.number();
    mem_write32(PLACED_VEHICLE_COUNT, count);
    mem_write32(PLACED_VEHICLES, count ? take(c, count * placed_vehicle_row::SIZE, TO_STAY) : 0);
    for (u32 i = 0; i < count; i++) {
        const u32 in_file = file.pass(piece::SIZE), row = mem_read32(PLACED_VEHICLES) + i * placed_vehicle_row::SIZE;
        placed_vehicle_row::x.set(row, (s16)along_x(piece::x(in_file)));
        placed_vehicle_row::z.set(row, (s16)along_z(piece::z(in_file)));
        // the file of a custom level can name the base it belongs to, and a vehicle that no type has (placed_tank.cpp)
        const u32 its_base = pack_on() ? placed_base(piece::base(in_file)) : 0;
        placed_vehicle_row::turned.set(row, (u16)(angle_kept(0 - piece::turned(in_file)) | its_base << placed_vehicle_row::BASE_SHIFT));
        const u32 its_type = mem_read32(scenery_ours::TYPES) + (u16)piece::type(in_file) * scenery_type::SIZE;
        const u32 its_vehicle = toy::number(scenery_gift::toy(scenery_type::gift(its_type, 0)));   // the first of its gifts
        placed_vehicle_row::number.set(row, (s16)its_vehicle);
        placed_vehicle(piece::vehicle(in_file), placed_vehicle_row::number.at(row), its_vehicle);
    }
}

// ---------------------------------------------------------------- the pictures of the squares
// They are parts of one big picture, the file "TILES" that is loaded with the level
struct Tiles {
    s32 x;                                             // where it begins in the console's video memory
    u32 page_bits;                                     // of ground_square::page, those that all of its parts have
    s32 palette_x, palette_y;
};
Tiles tiles_of(CPU* c, u32 number) {
    const u32 its_picture = ra(0x80049964u) + number * named_picture::SIZE;
    const u32 its_palette = palette_of(c, its_picture);
    const u32 y = (u32)(s32)named_picture::y(its_picture);
    return {named_picture::x(its_picture), (y & 0x100) >> 4 | (y & 0x200) << 2, palette::x(its_palette), palette::y(its_palette)};
}

// A picture in the file: where it begins, which colours, and how far from there the corners are, 0 to 255 along each side
void read_square_picture(u32 one, u32 in_file, const Tiles& tiles) {
    using namespace square_in_file;
    if (picture_x(in_file) == NO_PICTURE) return;
    const u32 x = picture_x(in_file), y = picture_y(in_file);
    const auto place = [](u32 across, u32 down) { return (u16)((across & 0xFF) | (down & 0xFF) << 8); };
    const s32 far_x_across = side(in_file, 0), far_x_down = side(in_file, 1), far_z_across = side(in_file, 2), far_z_down = side(in_file, 3);
    ground_square::picture_at.set(one, 0, place(x, y));
    ground_square::picture_at.set(one, 1, place(x + far_x_across, y + far_x_down));
    ground_square::picture_at.set(one, 2, place(x + far_z_across, y + far_z_down));
    ground_square::picture_at.set(one, 3, place(x + far_x_across + far_z_across, y + far_x_down + far_z_down));

    constexpr u32 PIXELS_IN_A_WORD = 4, WORDS_IN_A_PAGE = 64, VIDEO_MEMORY_WIDE = 1024;
    const u32 its_word = (u32)(tiles.x + (s32)(x / PIXELS_IN_A_WORD)) % VIDEO_MEMORY_WIDE;
    ground_square::page.set(one, (u16)(its_word / WORDS_IN_A_PAGE | tiles.page_bits));
    ground_square::palette.set(one, (u16)((u32)(tiles.palette_y + (s32)palette_row(in_file)) << 6 | ((u32)tiles.palette_x >> 4 & 0x3F)));
}

// ---------------------------------------------------------------- the squares
void read_heights(Reader& file, u32 count) {
    const u32 corners = mem_read32(CORNERS);
    for (u32 i = 0; i < count; i++) {
        const u32 one = corners + i * ground_corner_point::SIZE;
        ground_corner_point::height.set(one, (s16)(-64 * (s32)(s16)file.number()));
        ground_corner_point::flags.set(one, 0);
    }
}

void read_squares(CPU* c, Reader& file, const Tiles& tiles) {
    const u32 ROUTINE_SET_LIGHTS = ra(0x800B1AB4u);    // (): the console's geometry unit gets the level's lights (light_corners)
    shots::call_game(c, ROUTINE_SET_LIGHTS);
    const u32 squares = mem_read32(SQUARES);
    for (u32 i = 0; i < MAP_W * MAP_H; i++) {
        const u32 one = squares + i * ground_square::SIZE, in_file = file.pass(square_in_file::SIZE);
        ground_square::shape.set(one, square_in_file::shape(in_file));
        read_square_picture(one, in_file, tiles);
    }
}

// The pictures of the squares that move, then the squares. The pads that the port adds for more teams are such squares too: there is
// room for them after the level's own (six.cpp)
void read_moving_squares(CPU* c, Reader& file, const Tiles& tiles) {
    const u32 NAME_OF_FRAMES = ra(0x8005424Cu), NAME_OF_SQUARES = ra(0x80054264u);
    mem_write32(MOVING_SQUARES, 0);
    mem_write32(MOVING_COUNT, 0);
    mem_write32(FRAMES_OF_ALL, 0);
    const s32 frames = std::max<s32>((s16)file.number(), 0);
    if (frames) mem_write32(FRAMES_OF_ALL, take(c, (u32)frames * ground_square::SIZE, TO_STAY, NAME_OF_FRAMES));
    for (s32 i = 0; i < frames; i++) read_square_picture(frame_numbered((u32)i), file.pass(square_in_file::FRAME_SIZE), tiles);

    const u32 count = file.number();
    mem_write32(MOVING_COUNT, count);
    if (!count || !frames) return;
    constexpr u32 ADDED_BY_PORT = 24;
    const u32 added = g_six || six_hill() ? ADDED_BY_PORT : 0;
    const u32 squares = take(c, count * moving_square::SIZE + added * moving_square::SIZE, TO_STAY, NAME_OF_SQUARES);
    mem_write32(MOVING_SQUARES, squares);
    for (u32 i = 0; i < count * moving_square::SIZE; i += 2) mem_write16(squares + i, (u16)file.number());
    for (u32 i = 0; i < count; i++) {
        const u32 one = squares + i * moving_square::SIZE, the_square = mem_read32(SQUARES) + moving_square::square(one) * ground_square::SIZE;
        moving_square::mode.set(one, moving_square::GOES_ON);
        moving_square::now.set(one, 0);
        ground_square::shape.set(the_square, (u16)(ground_square::shape(the_square) | ground_square::MOVES));
    }
}

void read_net(CPU* c, Reader& file, u32 tiles_number) {
    const u32 NAME_OF_CORNERS = ra(0x80054214u), NAME_OF_HIGHEST = ra(0x8005421Cu), NAME_OF_LOWEST = ra(0x80054228u);
    const u32 NAME_OF_SQUARES = ra(0x80054234u), NAME_OF_DIRECTIONS = ra(0x80054240u);
    const u32 squares = MAP_W * MAP_H, corners = (MAP_W + 1) * (MAP_H + 1), blocks = MAP_BW * MAP_BH;
    mem_write32(CORNERS, take(c, corners * ground_corner_point::SIZE, TO_STAY, NAME_OF_CORNERS));
    mem_write32(HIGHEST_OF_BLOCKS, take(c, blocks * 2, TO_STAY, NAME_OF_HIGHEST));
    mem_write32(LOWEST_OF_BLOCKS, take(c, blocks * 2, TO_STAY, NAME_OF_LOWEST));
    read_heights(file, corners);
    measure_all_blocks(mem_read32(HIGHEST_OF_BLOCKS), mem_read32(LOWEST_OF_BLOCKS), mem_read32(CORNERS));

    mem_write32(SQUARES, take(c, squares * ground_square::SIZE, TO_STAY, NAME_OF_SQUARES));
    for (u32 i = 0; i < squares * ground_square::SIZE; i += 4) mem_write32(mem_read32(SQUARES) + i, 0);
    mem_write32(CORNER_DIRECTIONS, take(c, corners * CORNER_DIRECTION_BYTES, FOR_LOADING, NAME_OF_DIRECTIONS));
    const Tiles tiles = tiles_of(c, tiles_number);
    read_squares(c, file, tiles);
    fold_squares(c);
    direct_squares(c);
    file.pass(squares * 4);                            // four bytes for each square that nothing reads
    read_moving_squares(c, file, tiles);
}

// The bodies of the houses and of all that stands on the ground, which physics_level.cpp makes in one room of its own
void make_bodies(CPU* c) {
    const u32 ROUTINE_BEGIN = ra(0x80081480u), ROUTINE_SHRINK = ra(0x8008152Cu);   // (): their room is taken; what is left is given back
    const u32 ROUTINE_KEEP = ra(0x8003D868u), ROUTINE_LET_GO_AGAIN = ra(0x8003D89Cu);   // (which end of the memory): what is taken stays, or not
    const u32 ROUTINE_MEASURE_SCENERY = ra(0x8008FC98u);    // (one): its body is made from its model
    shots::call_game(c, ROUTINE_BEGIN);
    shots::call_game(c, ROUTINE_KEEP, TO_STAY);
    if (g_six || six_hill()) six_ground();
    scenery_ours::for_each([&](u32 one) { shots::call_game(c, ROUTINE_MEASURE_SCENERY, one); });
    shots::call_game(c, ROUTINE_LET_GO_AGAIN, TO_STAY);
    shots::call_game(c, ROUTINE_SHRINK);
}

// ENG 800A89C4: craters neither darken nor dig into lava and mud
void keep_lava_and_mud() {
    constexpr u32 MUD = 3, KEEPS = ground_corner_point::KEEPS_COLOUR | ground_corner_point::KEEPS_HEIGHT;
    const u32 kinds = mem_read32(KINDS), in_a_row = MAP_W * 2;
    for (u32 row = 0; row < MAP_H * 2; row++)
        for (u32 column = 0; column < in_a_row; column++) {
            const u32 kind = mem_read8(kinds + row * in_a_row + column);
            if (kind != MUD && kind != LAVA) continue;
            for (const u32 corner_row : {row / 2, (row + 1) / 2})
                for (const u32 corner_column : {column / 2, (column + 1) / 2}) {
                    const u32 one = corner({(s32)corner_column, (s32)corner_row});
                    ground_corner_point::flags.set(one, (u16)(ground_corner_point::flags(one) | KEEPS));
                }
        }
}

} // namespace

u32 palette_of(CPU* c, u32 its_picture) {
    const u32 ROUTINE_PALETTE = ra(0x800413A4u);       // (a picture) -> its colours
    return shots::call_game(c, ROUTINE_PALETTE, its_picture);
}

u32 take(CPU* c, u32 bytes, MemoryEnd end, u32 name) { return shots::call_game(c, ROUTINE_TAKE_MEMORY, bytes, end, name); }
void copy_words(u32 to, u32 from, u32 count) {
    for (u32 i = 0; i < count; i++) mem_write32(to + i * 4, mem_read32(from + i * 4));
}

// ENG 800A8EA8, 800A940C, 800A9744 and 800AB218 are parts of it
void load_terrain(CPU* c, u32 terrain_file, u32 tiles_number) {
    constexpr u32 FORMAT = 4;                          // the file begins with the name of its format
    const u32 LEVEL = ra(0x800BE004u), MODEL_COUNT = ra(0x800C04D0u), WIDE = ra(0x800C0508u), DEEP = ra(0x800C050Cu);
    Reader file = {terrain_file};
    map_size_level(file.at);
    const u32 NAME_OF_GRAVESTONE = ra(0x8005420Cu);
    mem_write32(MODEL_OF_GRAVESTONE, figure_of(c, NAME_OF_GRAVESTONE));
    find_sediment(c);
    use_part(c, 0, 0, MAP_BW, MAP_BH);

    file.pass(FORMAT);
    const u32 models = file.number(), pieces = file.number();
    mem_write16(MODEL_COUNT, (u16)models);
    mem_write16(SCENERY_COUNT, (u16)pieces);
    const u32 corners_in_a_row = file.number(), rows = file.number();
    mem_write16(WIDE, (u16)(corners_in_a_row - 1));
    mem_write16(DEEP, (u16)(rows - 1));
    if (g_six || six_hill_level()) six_objects(file.at, models);
    read_scenery(c, file, models);
    read_placed_vehicles(c, file);
    read_net(c, file, tiles_number);
    make_bodies(c);

    constexpr u32 LEVEL_FORMAT = 8;                    // the level's own file is read from after the name of its format on
    const u32 ROUTINE_READ_TIMED_POWERUPS = ra(0x80083C14u);   // (), timed_powerups.cpp
    mem_write32(LEVEL, mem_read32(LEVEL) + LEVEL_FORMAT);
    shots::call_game(c, ROUTINE_READ_TIMED_POWERUPS);
}

const u32 WAYS_OF_AREAS = ra(0x800C04D4u);             // for each of the areas -> its area_ways, 0 when it has none

void load_kinds(CPU* c, u32 file, u32 bytes) {
    const u32 kinds = take(c, bytes, TO_STAY);
    copy_words(kinds, file, bytes / 4);
    mem_write32(KINDS, kinds);
    u32 list = kinds + MAP_W * MAP_H * 4;
    for (u32 i = 0; i < area_ways::AREAS; i++) {
        const u32 count = area_ways::count(list);
        mem_write32(WAYS_OF_AREAS + i * 4, count ? list : 0);
        list += area_ways::FIRST + count * area_ways::SIZE;
    }
    keep_lava_and_mud();
}

// ENG 800A7FBC (-> the terrain's file, the number of the picture of its squares)
void read_terrain(CPU* c) { load_terrain(c, c->r[4], c->r[5] & 0xFFFF); }
// ENG 800A8AB0 (-> the file of the kinds of ground, its bytes)
void read_kinds(CPU* c) { load_kinds(c, c->r[4], c->r[5]); }

// ENG 800A8B6C (an area, another) -> the one to go through from the first to the second, NO_AREA: there is no way
u32 area_between(CPU* c) {
    constexpr u32 NO_AREA = 0xFFFF;
    const u32 from = c->r[4] & 0xFF, to = c->r[5] & 0xFF;
    const u32 ways = mem_read32(WAYS_OF_AREAS + from * 4);
    if (!ways) return NO_AREA;
    for (u32 i = 0; i < area_ways::count(ways); i++) {
        const u32 way = ways + area_ways::FIRST + i * area_ways::SIZE;
        if (area_ways::to(way) == to) return area_ways::through(way);
    }
    return NO_AREA;
}

} // namespace terrain
