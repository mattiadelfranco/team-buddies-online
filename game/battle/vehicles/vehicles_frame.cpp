// vehicles_frame.cpp - the rewrite, family OURS_VEHICLES: a vehicle found again from its wheels. Where it is, how it is turned
// and how fast it goes; what keeps its wheels on the map and the right way round; what pushes all of them; and when it has
// stood still for so long that it falls asleep.
//
// Each routine here stands for one of the game's (recomp/vehicles_ours.inc) and leaves the same memory.
#include "game/battle/maths/calculations.h"
#include "game/battle/sounds/battle_sounds.h"
#include "vehicles.h"

namespace vehicles_ours {
using shots::along;
using shots::copy_place;
using shots::cosine;
using shots::ONE;
using shots::scaled;
using shots::sine;
using shots::StackRoom;
using shots::Vector;
using shots::vector_at;
using shots::write_vector;

namespace {

// ---- the game's routines used here, with what they take
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);    // (): the record of a small effect, 0 when there are too many
const u32 ROUTINE_MAKE_RIM_SPARK = ra(0x80087264u); // (a small effect, x, y, z, its size): it lights the edge of the map
const u32 ROUTINE_GROUND_KIND = ra(0x800AC6C4u);  // (a place): the kind of ground there, with flags above it
const u32 ROUTINE_EFFECT_AT = ra(0x80084868u);    // (which, a place, 0): dust and the like

// the edges of the map, s16
const u32 MAP_LEAST_X = ra(0x800BE008u), MAP_LEAST_Z = ra(0x800BE010u), MAP_MOST_X = ra(0x800BE01Cu), MAP_MOST_Z = ra(0x800BE024u);

// The first four wheels: two in front, two behind, one of each pair on either side
enum Wheel : u32 { FRONT_LEFT = 0, FRONT_RIGHT = 1, BACK_LEFT = 2, BACK_RIGHT = 3 };

Vector place_of_wheel(u32 the_vehicle, u32 wheel) { return vector_at(vehicle::wheel_place(the_vehicle, wheel)); }
Vector minus(const Vector& a, const Vector& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vector plus(const Vector& a, const Vector& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vector in_16_bits(const Vector& v) { return {(s16)v.x, (s16)v.y, (s16)v.z}; }   // as the game keeps most of them

// ---------------------------------------------------------------- the parts of find_axes() and find_axes_of_walker()
struct Sides { Vector to_the_right, to_the_front; };
Sides sides_of_wheels(u32 the_vehicle) {
    const Vector front_left = place_of_wheel(the_vehicle, FRONT_LEFT), front_right = place_of_wheel(the_vehicle, FRONT_RIGHT);
    const Vector back_left = place_of_wheel(the_vehicle, BACK_LEFT), back_right = place_of_wheel(the_vehicle, BACK_RIGHT);
    const auto half = [](const Vector& v) { return Vector{v.x >> 1, v.y >> 1, v.z >> 1}; };
    return {half(plus(minus(front_right, front_left), minus(back_right, back_left))),
            half(plus(minus(front_right, back_right), minus(front_left, back_left)))};
}

// The console's unit that makes the square directions takes 16 bits of each number, however long a side is
void set_axes_along(u32 the_vehicle, const Vector& to_the_right, const Vector& to_the_front) {
    // square to both; not shifted down as square_to_both() does, so that short sides leave enough of it
    const auto upwards = [](const Vector& a, const Vector& b) {
        return Vector{(a.y * b.z - a.z * b.y) >> 6, (a.z * b.x - a.x * b.z) >> 6, (a.x * b.y - a.y * b.x) >> 6};
    };
    const Vector across = to_length_one(to_the_right);
    const Vector up = to_length_one(upwards(in_16_bits(to_the_right), in_16_bits(to_the_front)));
    set_axes(the_vehicle, across, {-up.x, -up.y, -up.z}, square_to_both(in_16_bits(up), in_16_bits(across)));
}

// ---------------------------------------------------------------- the parts of untangle()
// Seen from above the wheels go round one way. Once two sides of that round turn the other way, they are past each other
bool is_tangled(u32 the_vehicle) {
    constexpr s32 TURNS_BACK = -9;
    constexpr Wheel ROUND[4] = {FRONT_LEFT, FRONT_RIGHT, BACK_RIGHT, BACK_LEFT};
    const auto side = [&](u32 i) {
        return in_16_bits(minus(place_of_wheel(the_vehicle, ROUND[(i + 1) % 4]), place_of_wheel(the_vehicle, ROUND[i % 4])));
    };
    for (u32 i = 0; i < 4; i++)
        if (square_to_both(side(i), side(i + 1)).y < TURNS_BACK) return true;
    return false;
}

// ---------------------------------------------------------------- the parts of fall_asleep()
bool stands_still(u32 the_vehicle) {
    constexpr s32 UPRIGHT_FROM = 3001, STILL_BELOW = 101;
    constexpr u32 ANY_WISH_TO_MOVE = vehicle::GO | vehicle::PAD_AHEAD | vehicle::PAD_BACK | vehicle::PAD_LEFT | vehicle::PAD_RIGHT | vehicle::TAKE_OFF;
    if (!vehicle::wheels_down(the_vehicle) || vehicle::turn(the_vehicle, 4) < UPRIGHT_FROM) return false;
    if (vehicle::driver(the_vehicle) && vehicle::controls(the_vehicle) & ANY_WISH_TO_MOVE) return false;
    const auto is_slow = [](s32 speed) { return speed > -STILL_BELOW && speed < STILL_BELOW; };
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle); wheel++) {
        const Vector speed = vector_at(vehicle::wheel_speed(the_vehicle, wheel));
        if (!is_slow(speed.x) || !is_slow(speed.y) || !is_slow(speed.z)) return false;
    }
    return true;
}

}  // namespace

Vector square_to_both(const Vector& a, const Vector& b) {
    const auto one = [](s32 p, s32 q, s32 r, s32 t) { return within_16_bits(((s64)p * q - (s64)r * t) >> 12); };
    return {one(a.y, b.z, a.z, b.y), one(a.z, b.x, a.x, b.z), one(a.x, b.y, a.y, b.x)};
}

// The game measures it with only the lower half of each number
Vector to_length_one(const Vector& v) {
    const Vector low = in_16_bits(v);
    const maths::InverseRoot root = maths::inverse_root((u32)(low.x * low.x) + (u32)(low.y * low.y) + (u32)(low.z * low.z));
    return {root.of(v.x), root.of(v.y), root.of(v.z)};
}

void effect_over(CPU* c, u32 which, u32 place) {
    constexpr s32 HIGHER = 100;
    const StackRoom room(c, position::SIZE);
    copy_place(room.address(), place);
    mem_write16(room.address() + 2, (u16)(vector_at(place).y - HIGHER));
    call_game(c, ROUTINE_EFFECT_AT, which, room.address(), 0);
}

Edges edges_for_wheels() {
    constexpr s32 SHORT_OF_EDGE = 200;
    const auto edge = [](u32 at, s32 further_in) { return (s32)(s16)(mem_read16(at) + further_in); };
    return {edge(MAP_LEAST_X, SHORT_OF_EDGE), edge(MAP_MOST_X, -SHORT_OF_EDGE), edge(MAP_LEAST_Z, SHORT_OF_EDGE), edge(MAP_MOST_Z, -SHORT_OF_EDGE)};
}

void take_turning(u32 the_vehicle, std::initializer_list<Vector> axes) {
    const Vector middle = shots::get(vehicle::middle, the_vehicle), velocity = vector_at(the_vehicle + vehicle::VELOCITY);
    for (u32 wheel = 0; wheel + 1 < vehicle::wheels(the_vehicle); wheel++) {
        const u32 its_speed = vehicle::wheel_speed(the_vehicle, wheel);
        const Vector from_middle = maths::with_length_one(in_16_bits(minus(place_of_wheel(the_vehicle, wheel), middle)));
        const Vector own_speed = in_16_bits(minus(vector_at(its_speed), velocity));
        for (const Vector& axis : axes) {
            const Vector around = square_to_both(axis, from_middle);
            write_vector(its_speed, plus(vector_at(its_speed), scaled(around, (s16)-along(own_speed, around))));
        }
    }
}

void set_axes(u32 the_vehicle, const Vector& across, const Vector& down, const Vector& ahead) {
    const Vector axes[] = {across, down, ahead};
    for (u32 i = 0; i < 3; i++) {
        vehicle::turn.set(the_vehicle, i, (s16)axes[i].x);
        vehicle::turn.set(the_vehicle, 3 + i, (s16)axes[i].y);
        vehicle::turn.set(the_vehicle, 6 + i, (s16)axes[i].z);
    }
}

// ------------------------------------------------------------------ where it is and how it is turned
// FIND_TURN: its middle, its velocity and its turn, from those of its wheels.
void find_turn(CPU* c, u32 the_vehicle) {
    call_own(c, the_vehicle, FIND_AXES);
    const s32 share = vehicle::share_of_wheel(the_vehicle);
    Vector sum = {0, 0, 0}, velocity = {0, 0, 0};
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle); wheel++) {
        sum = plus(sum, place_of_wheel(the_vehicle, wheel));
        velocity = plus(velocity, scaled(vector_at(vehicle::wheel_speed(the_vehicle, wheel)), share));
    }
    write_vector(vehicle::middle.at(the_vehicle, 0), scaled(sum, share));
    const u32 its_velocity = the_vehicle + vehicle::VELOCITY;
    clear_position(its_velocity);
    write_vector(its_velocity, velocity);
    const Vector ahead = {vehicle::turn(the_vehicle, 2), vehicle::turn(the_vehicle, 5), vehicle::turn(the_vehicle, 8)};
    const s16 going = (s16)along(vector_at(its_velocity), ahead);
    vehicle::driving_speed.set(the_vehicle, going);
    vehicle::pace.set(the_vehicle, (u16)(going >> 6));
    angles_of_turn(vehicle::turn.at(the_vehicle, 0), the_vehicle + vehicle::LEANS);
}

// FIND_AXES: its turn, from where its first four wheels are.
void find_axes(u32 the_vehicle) {
    const Sides sides = sides_of_wheels(the_vehicle);
    set_axes_along(the_vehicle, sides.to_the_right, sides.to_the_front);
}

// FIND_AXES: the same for a walker and for the boss, which stay upright however their wheels are.
void find_axes_of_walker(u32 the_vehicle) {
    const Sides sides = sides_of_wheels(the_vehicle);
    const auto level = [](const Vector& v) { return Vector{v.x, 0, v.z}; };
    set_axes_along(the_vehicle, level(sides.to_the_right), level(sides.to_the_front));
}

// The three angles that make a rotation: how far it leans forwards, where it looks, how far it leans aside.
void angles_of_turn(u32 matrix, u32 angles) {
    const auto axis = [matrix](u32 which) {
        const auto number = [&](u32 row) { return (s32)(s16)mem_read16(matrix + 2 * (3 * row + which)); };
        return Vector{number(0), number(1), number(2)};
    };
    const Vector ahead = axis(2), across = axis(0);
    const s32 facing = maths::angle_of(ahead.x, ahead.z);
    // as it would be if it looked straight ahead
    const auto looking_ahead = [facing](const Vector& v) {
        const s32 s = sine(-facing), k = cosine(-facing);
        return Vector{(k * v.x + s * v.z) >> 12, v.y, (k * v.z - s * v.x) >> 12};
    };
    const Vector ahead_now = looking_ahead(ahead), across_now = looking_ahead(across);
    const s16 forwards = (s16)-maths::angle_of(ahead_now.y, ahead_now.z);
    const s32 across_y = (cosine(-forwards) * across_now.y - sine(-forwards) * across_now.z) >> 12;   // and if it did not lean forwards
    write_vector(angles, {forwards, facing, maths::angle_of(across_y, across_now.x)});
}

// Half way between its two front wheels.
Vector middle_of_front(u32 the_vehicle) {
    const Vector left = place_of_wheel(the_vehicle, FRONT_LEFT), right = place_of_wheel(the_vehicle, FRONT_RIGHT);
    return {(left.x + right.x) / 2, (left.y + right.y) / 2, (left.z + right.z) / 2};
}

// One with a fifth wheel over the other four can come down so hard that those get past each other. Then it is put
// straight, looking where it looked.
void untangle(u32 the_vehicle) {
    constexpr u32 WITH_A_FIFTH = 5;
    const u32 type = vehicle::type(the_vehicle);
    if (vehicle::wheels(the_vehicle) != WITH_A_FIFTH || !is_tangled(the_vehicle)) return;
    const s32 facing = vehicle::facing(the_vehicle), s = sine(facing), k = cosine(facing);
    set_axes(the_vehicle, {k, 0, -s}, {0, ONE, 0}, {s, 0, k});
    for (u32 wheel = 0; wheel < WITH_A_FIFTH; wheel++)
        write_vector(vehicle::wheel_place(the_vehicle, wheel),
                     shots::turned(vehicle::turn, the_vehicle, vector_at(vehicle_type::wheel_at(type, wheel)), shots::get(vehicle::middle, the_vehicle)));
}

// ------------------------------------------------------------------ what moves it besides
// A push at some place of it moves all its wheels, and turns it around its middle.
void push_all(u32 the_vehicle, const Vector& push, const Vector& from) {
    constexpr s32 HOW_MUCH_IT_TURNS = 2400;
    const Vector middle = shots::get(vehicle::middle, the_vehicle);
    const Vector turns_it = {within_16_bits(from.y * push.z - from.z * push.y), within_16_bits(from.z * push.x - from.x * push.z),
                             within_16_bits(from.x * push.y - from.y * push.x)};
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle); wheel++) {
        const u32 its_speed = vehicle::wheel_speed(the_vehicle, wheel);
        const Vector around = scaled(square_to_both(turns_it, minus(place_of_wheel(the_vehicle, wheel), middle)), HOW_MUCH_IT_TURNS);
        write_vector(its_speed, plus(plus(vector_at(its_speed), push), around));
    }
}

// KICKS_BACK: the shot of its own gun pushes it away from where the gunner looks.
void kick_back(u32 the_vehicle) {
    constexpr s32 HEIGHT = -200;                         // where it is pushed, over its middle
    constexpr u16 SHAKES_FOR = 13;
    const u32 type = vehicle::type(the_vehicle);
    const s32 kick = (s16)vehicle::kick(the_vehicle);
    if (vehicle_type::gun_part(type) < 0 || vehicle::weapon_manned(the_vehicle) != vehicle::weapon(the_vehicle) || !kick) return;
    const s32 looks_at = vehicle::seat_facing(the_vehicle, (u32)(s32)vehicle_type::gunner_seat(type));
    const auto in_world = [the_vehicle](const Vector& v) { return in_16_bits(shots::turned(vehicle::turn, the_vehicle, v, {0, 0, 0})); };
    push_all(the_vehicle, in_world({-(sine(looks_at) * kick) >> 12, 0, -(cosine(looks_at) * kick) >> 12}), in_world({0, HEIGHT, 0}));
    vehicle::recoil_steps.set(the_vehicle, SHAKES_FOR);
}

// ------------------------------------------------------------------ the map
// STAY_ON_MAP: a wheel stops at the edge of the map, which lights up when it gets there.
void stay_on_map(CPU* c, u32 the_vehicle) {
    constexpr u32 LIGHT_SIZE = 600;
    const Edges edges = edges_for_wheels();
    struct Side { u32 offset; s32 least, most; };        // of a place: 0 its x, 4 its z
    const Side sides[] = {{0, edges.least_x, edges.most_x}, {4, edges.least_z, edges.most_z}};
    const auto number = [](u32 at) { return (s32)(s16)mem_read16(at); };
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle); wheel++) {
        const u32 its_place = vehicle::wheel_place(the_vehicle, wheel);
        for (const Side& side : sides) {
            const s32 now = number(its_place + side.offset), before = number(vehicle::wheel_last_place(the_vehicle, wheel) + side.offset);
            const bool too_low = now <= side.least;
            if (!too_low && now < side.most) continue;
            if (too_low ? before > side.least : before < side.most) {
                const Vector place = vector_at(its_place);
                call_game(c, ROUTINE_MAKE_RIM_SPARK, {call_game(c, ROUTINE_NEW_SPARK), (u32)place.x, (u32)place.y, (u32)place.z, LIGHT_SIZE});
            }
            mem_write16(vehicle::wheel_speed(the_vehicle, wheel) + side.offset, 0);
            mem_write16(its_place + side.offset, (u16)(too_low ? side.least : side.most));
        }
    }
}

// Its wheels throw up what they run through, when they are fast.
void trail_of_wheels(CPU* c, u32 the_vehicle) {
    constexpr s32 FAST = 61;
    constexpr u32 KIND_MASK = 31, NOTHING = 0, EFFECT_OF_KIND[] = {NOTHING, NOTHING, 16, 5, NOTHING, 6};
    if (vehicle::species(the_vehicle) == vehicle::SAUCER) return;
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle); wheel++) {
        const Vector speed = vector_at(vehicle::wheel_speed(the_vehicle, wheel));
        const u32 squared = (u32)((s32)((u32)(speed.x * speed.x) + (u32)(speed.y * speed.y) + (u32)(speed.z * speed.z)) >> 6);
        if (!(vehicle::wheel_flags(the_vehicle, wheel) & vehicle::ON_GROUND) || squared < (u32)FAST) continue;
        const u32 its_place = vehicle::wheel_place(the_vehicle, wheel), kind = call_game(c, ROUTINE_GROUND_KIND, its_place) & KIND_MASK;
        const u32 effect = kind < sizeof EFFECT_OF_KIND / sizeof *EFFECT_OF_KIND ? EFFECT_OF_KIND[kind] : NOTHING;
        if (effect == NOTHING) continue;
        effect_over(c, effect, its_place);
    }
}

// How many wheels stand where it is too steep without holding, by the marks its model has for them.
void count_steep_wheels(u32 the_vehicle, u32 one_side, u32 other_side, u32 front, u32 back) {
    const u32 type = vehicle::type(the_vehicle);
    const auto count = [](u32 at) { mem_write8(at, (u8)(mem_read8(at) + 1)); };
    for (const u32 at : {one_side, other_side, front, back}) mem_write8(at, 0);
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle); wheel++) {
        if (vehicle::wheel_flags(the_vehicle, wheel) != vehicle::ON_STEEP) continue;
        const u32 marks = vehicle_type::wheel_marks(type, wheel);
        if (marks & vehicle_type::IN_FRONT) count(front);
        else if (marks & vehicle_type::AT_BACK) count(back);
        if (marks & vehicle_type::ON_ONE_SIDE) count(one_side);
        else if (marks & vehicle_type::ON_OTHER_SIDE) count(other_side);
    }
}

// ------------------------------------------------------------------ asleep
// One that has stood still for three steps falls asleep: nothing acts on it until something wakes it.
void fall_asleep(u32 the_vehicle) {
    constexpr u16 STEPS_UNTIL_ASLEEP = 3, AWAKE = 1;
    constexpr u32 WAKING_SOUND = 18;    // of FLINGS_CRATES
    if (vehicle::moves(the_vehicle) == vehicle::JUST_WOKEN) {
        vehicle::moves.set(the_vehicle, AWAKE);
        return;
    }
    const u16 still = stands_still(the_vehicle) ? vehicle::still_steps(the_vehicle) + 1 : 0;
    vehicle::still_steps.set(the_vehicle, still < STEPS_UNTIL_ASLEEP ? still : STEPS_UNTIL_ASLEEP);
    if (still >= STEPS_UNTIL_ASLEEP) {
        vehicle::moves.set(the_vehicle, 0);
        return;
    }
    const bool was_asleep = !vehicle::moves(the_vehicle);
    if (was_asleep && vehicle::number(the_vehicle) == vehicle::FLINGS_CRATES)
        sounds::play_of_vehicle(WAKING_SOUND, the_vehicle + vehicle::POSITION);
    vehicle::moves.set(the_vehicle, AWAKE);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/vehicles_ours.inc)
// a direction in three s32
constexpr Fields<s32> LONG_VECTOR{0, 3};
void set_length_to_one(CPU* c) {                                                 // GAME 800F3854
    const Vector v = to_length_one({LONG_VECTOR(c->r[5], 0), LONG_VECTOR(c->r[5], 1), LONG_VECTOR(c->r[5], 2)});
    LONG_VECTOR.set(c->r[5], 0, v.x);
    LONG_VECTOR.set(c->r[5], 1, v.y);
    LONG_VECTOR.set(c->r[5], 2, v.z);
}
void find_turn(CPU* c) { find_turn(c, c->r[4]); }                                                           // GAME 800F92C8
void find_axes(CPU* c) { find_axes(c->r[4]); }                                                              // GAME 800F94EC
void fall_asleep(CPU* c) { fall_asleep(c->r[4]); }                                                          // GAME 800F9774
void stay_on_map(CPU* c) { stay_on_map(c, c->r[4]); }                                                       // GAME 800F98EC
void angles_of_turn(CPU* c) { angles_of_turn(c->r[5], c->r[6]); }                                           // GAME 800F9B1C
void trail_of_wheels(CPU* c) { trail_of_wheels(c, c->r[4]); }                                               // GAME 800FAB40
void middle_of_front(CPU* c) { write_vector(c->r[6], middle_of_front(c->r[4])); }                           // GAME 800FAC88
void count_steep_wheels(CPU* c) { count_steep_wheels(c->r[4], c->r[5], c->r[6], c->r[7], mem_read32(c->r[29] + 16)); }   // GAME 800FACEC
void kick_back(CPU* c) { kick_back(c->r[4]); }                                                              // GAME 800FB354
void push_all(CPU* c) { push_all(c->r[4], vector_at(c->r[5]), vector_at(c->r[6])); }                        // GAME 800FB4EC
void untangle(CPU* c) { untangle(c->r[4]); }                                                                // GAME 800FB6C8
void find_axes_of_walker(CPU* c) { find_axes_of_walker(c->r[4]); }                                          // GAME 800FE254 and 80102C80

}  // namespace vehicles_ours
