// bodies_tunnels.cpp - the rewrite, family OURS_BODIES (bodies.h): a unit on its way from one end of a tunnel to the other.
// A level names its tunnels (tunnel, level_ways.cpp), and each kind takes a unit through in a way of its own: a door it
// walks through, a hole it falls in, lightning that lifts it over, a pad that throws it. The teleport power-up is one more
// way, with no tunnel. While it is on its way (unit::TELEPORTS) a unit takes no other step, and unit::leaving_steps says
// how far it has come.
#include "bodies.h"
#include "puffs.h"
#include <algorithm>

namespace bodies {
namespace {

enum TunnelKind : u32 { DOOR = 0, HOLE = 1, LIGHTNING = 2, BOLT_FROM_SKY = 3, THROWS = 4, LIFTS = 5, ONE_WAY_DOOR = 64 };

const u32 ROUTINE_MIDDLE = ra(0x800830C4u);          // (a tunnel's end, -> where to write its middle)
const u32 ROUTINE_MOUTH = ra(0x80082FB8u);           // (a tunnel's end, -> where to write the middle of its mouth)
const u32 ROUTINE_SQUARE_ROOT = ra(0x80023180u);     // (a number)
const u32 ROUTINE_BOLT = ra(0x80087574u);            // (a small effect, -> from where, -> to where, its width, how it looks, 0)
const u32 ROUTINE_RING_OF_LIGHT = ra(0x80087474u);   // (a small effect, -> a place, its size, which)

constexpr u32 SOUND_OF_DOOR = 30, SOUND_OF_FLIGHT = 31;
constexpr s32 SKY = 4096;                            // so high over a place

u32 place_of(u32 one) { return one + thing::POSITION; }
void play_sound(CPU* c, u32 sound, u32 one) { call_game(c, ROUTINE_SOUND, sound, place_of(one), LOUDEST); }
void put_on_ground(CPU* c, u32 one, s32 lower = 0) { thing::y.set(one, (s16)(ground_height(c, place_of(one)) + lower)); }

u32 other_end_of(u32 end) { return mem_read32(ra(0x800BFEE8u)) + tunnel::other_end(end) * tunnel::SIZE; }

// A place in room on the game's stack, for its routines
class Place : public StackRoom {
public:
    explicit Place(CPU* c) : StackRoom(c, effects::PLACE_BYTES) {}
    Vector get() const { return vector_at(address()); }
    void set(const Vector& place) { write_vector(address(), place); }
};
Vector middle_of(CPU* c, u32 end) {
    const Place place(c);
    call_game(c, ROUTINE_MIDDLE, end, place.address());
    return place.get();
}
Vector mouth_of(CPU* c, u32 end) {
    const Place place(c);
    call_game(c, ROUTINE_MOUTH, end, place.address());
    return place.get();
}

// It goes half of the way there in each step
s16 half_way(s32 from, s32 to) { return (s16)((from + to) / 2); }
void draw_near(u32 one, const Vector& there) {
    thing::x.set(one, half_way(thing::x(one), there.x));
    thing::z.set(one, half_way(thing::z(one), there.z));
}

// It is out, and has not been let go long enough to step into a tunnel again
void leave_tunnel(u32 one) {
    clear_flag(unit::effect_flags, one, unit::TELEPORTS);
    set_flag(unit::effect_flags, one, unit::JUST_SENT);
}

// ---------------------------------------------------------------- what is seen of it
constexpr u8 PUFF_PICTURE = 3;
constexpr u32 QUARTER = 0x3F3F3F;                    // of each part of a colour

u32 show_puff(CPU* c, u32 one, s32 least_size, u32 colour, u32 colour_loss) {
    const u32 effect = effects::take_effect(c);
    const s32 size = (s32)(random_number(c) & 63) + least_size;
    return effects::make_cloud_at(effect, place_of(one), 0, {effects::SPLASH, size, PUFF_PICTURE, colour, colour_loss});
}

// It vanishes in these
void show_grey_puffs(CPU* c, u32 one) {
    constexpr u32 PUFFS = 10, GREY = 0xA0A0A0, GREY_LOSS = 0x282828, HIGHER = 511;
    for (u32 i = 0; i < PUFFS; i++)
        if (const u32 puff = show_puff(c, one, 120, GREY, GREY_LOSS))
            seen_effect::y.set(puff, (u16)(seen_effect::y(puff) - (random_number(c) & HIGHER)));
}

// Blue or red, more or less
void show_coloured_puffs(CPU* c, u32 one) {
    constexpr u32 PUFFS = 4, BLUE = 0xB00000, RED = 0x0000B0, UP_TO = 127;
    for (u32 i = 0; i < PUFFS; i++) {
        random_number(c);                            // the game draws one it does not look at
        const bool is_blue = random_number(c) & 1;
        const u32 other_part = random_number(c) & UP_TO;
        const u32 colour = is_blue ? BLUE | other_part : RED | other_part << 16;
        show_puff(c, one, 70, colour, colour >> 2 & QUARTER);
    }
}

void show_bolt(CPU* c, u32 from, u32 to, u32 width, u32 look) {
    call_game(c, ROUTINE_BOLT, {effects::take_small_effect(c), from, to, width, look, 0});
}
void show_bolt_from_sky(CPU* c, u32 one) {
    constexpr u32 WIDTH = 320, LOOK = 8;
    Place sky(c);
    sky.set({thing::x(one), thing::y(one) - SKY, thing::z(one)});
    show_bolt(c, sky.address(), place_of(one), WIDTH, LOOK);
}

// ---------------------------------------------------------------- the teleport power-up
void appear(CPU* c, u32 one) {
    puffs_at(c, place_of(one));
    set_flag(unit::state_flags, one, unit::ALL_SHOWN);
}

// Anywhere among the zones where crates come down, a little over the ground
void put_in_a_crate_zone(CPU* c, u32 one) {
    const u32 ZONE_COUNT = ra(0x80119C24u), ZONES = ra(0x80119C28u);
    constexpr s32 OVER_GROUND = 768;
    if (const u32 count = mem_read16(ZONE_COUNT))
        copy_place(place_of(one), mem_read32(ZONES) + random_number(c) % count * zone::SIZE + zone::POSITION);
    put_on_ground(c, one, -OVER_GROUND);
}

void step_by_powerup(CPU* c, u32 one, u32 step) {
    const u32 ROUTINE_END_POWERUP = ra(0x80061020u); // (a unit)
    constexpr u32 VANISHES = 10, IS_SENT = 20, APPEARS = 35;
    if (step < VANISHES) {
        show_coloured_puffs(c, one);
    } else if (step == VANISHES) {
        clear_flag(unit::state_flags, one, unit::ALL_SHOWN);
        show_grey_puffs(c, one);
    } else if (step == IS_SENT) {
        put_in_a_crate_zone(c, one);
    } else if (step >= APPEARS) {
        appear(c, one);
        call_game(c, ROUTINE_END_POWERUP, one);
        stand_still(one);
        leave_tunnel(one);
        set_flag(thing::body_flags, one, unit::IN_AIR | unit::JUMPED);
    }
}

// ---------------------------------------------------------------- THROWS: a pad throws it over to the other
constexpr u32 SUPERBUDDY = 5, OTHER_SUPERBUDDY = 39;       // types of unit: heavy ones, which must be let down again
bool is_heavy(u32 one) {
    const u32 number = unit_type::number(unit::type(one));
    return number == SUPERBUDDY || number == OTHER_SUPERBUDDY;
}

struct Way { s32 x, z, height, length_squared; };          // from it to the other end; twice the height

// As fast upwards as it goes along, just enough to come down there
void throw_off(CPU* c, u32 one, const Way& way, s32 length) {
    constexpr u32 RING_SIZE = 1000, RING = 2;
    call_game(c, ROUTINE_RING_OF_LIGHT, effects::take_small_effect(c), place_of(one), RING_SIZE, RING);
    play_sound(c, SOUND_OF_FLIGHT, one);
    stand_still(one);
    set_flag(thing::body_flags, one, unit::IN_AIR | unit::JUMPED);
    const Direction there = direction_at(call_game(c, ROUTINE_ANGLE_OF, (u32)way.x, (u32)way.z));
    const s32 rise = (length + way.height) >> 4;
    const s32 square = rise ? (way.length_squared >> 4) * 7 / rise : 0;
    const s32 pace = (s32)call_game(c, ROUTINE_SQUARE_ROOT, (u32)square);
    thing::speed.set(one, 0, (s16)(there.x * pace >> SPEED_SHIFT));
    thing::speed.set(one, 1, (s16)(-pace << SPEED_SHIFT));
    thing::speed.set(one, 2, (s16)(there.z * pace >> SPEED_SHIFT));
    thing::pace.set(one, (u16)pace);
}

// A heavy one takes its own steps through the air, and drops when it is over the other end. out: true, it is there
bool heavy_one_arrives(CPU* c, u32 one, u32 end, const Way& way) {
    constexpr s32 NEAR_SQUARED = 512 * 512;
    constexpr s16 DROPS = 1920, SINKS = -128;
    const Vector start = middle_of(c, end);
    const s32 back_x = (s16)(start.x - thing::x(one)), back_z = (s16)(start.z - thing::z(one));
    const bool is_past = back_x * way.x + back_z * way.z > 0;     // both ends lie on the same side of it
    if (way.length_squared < NEAR_SQUARED && is_past) {
        thing::speed.set(one, 1, DROPS);
        clear_flag(unit::effect_flags, one, unit::TELEPORTS);
        end_launch(c, one);
        set_flag(unit::effect_flags, one, unit::JUST_SENT);
        return true;
    }
    thing::speed.set(one, 1, std::min(thing::speed(one, 1), SINKS));
    return false;
}

// out: false when it has taken its whole step already
bool step_thrown(CPU* c, u32 one, u32 end) {
    const u32 ROUTINE_UNIT_STEP = ra(0x80056AB4u);   // (a unit)
    const Vector there = middle_of(c, other_end_of(end));
    Way way = {(s16)(there.x - thing::x(one)), (s16)(there.z - thing::z(one)), (s16)((there.y - thing::y(one)) * 2), 0};
    way.length_squared = way.x * way.x + way.z * way.z;
    const s32 length = (s32)call_game(c, ROUTINE_SQUARE_ROOT, (u32)way.length_squared);
    if (!(thing::body_flags(one) & unit::LAUNCHED)) throw_off(c, one, way, length);
    set_flag(thing::body_flags, one, unit::LAUNCHED);
    if (!is_heavy(one)) {
        clear_flag(unit::effect_flags, one, unit::TELEPORTS);
        return true;
    }
    if (heavy_one_arrives(c, one, end, way)) return true;
    call_game(c, ROUTINE_UNIT_STEP, one);
    call_game(c, ROUTINE_CHANGE_SECTOR, one, 0);
    return false;
}

// ---------------------------------------------------------------- LIGHTNING and LIFTS: up, over through the sky, and down
void step_lifted(CPU* c, u32 one, u32 end, u32 step) {
    constexpr u32 IS_UP = 16, IS_OVER = 32, UP_A_STEP = 256, SHOW_SPARKS = 7;
    constexpr s16 DOWN = 6400;
    const u32 ROUTINE_SHOW = ra(0x80084868u);        // (which of the ready-made effects, -> a place, 0)
    const bool has_lightning = tunnel::kind(end) == LIGHTNING;
    Place start(c);
    if (step <= IS_UP) {
        start.set(middle_of(c, end));
        start.set({start.get().x, ground_height(c, start.address()), start.get().z});
        draw_near(one, start.get());
        put_on_ground(c, one, -(s32)(step * UP_A_STEP));
        if (has_lightning) {
            call_game(c, ROUTINE_SHOW, SHOW_SPARKS, start.address());
            call_game(c, ROUTINE_SHOW, SHOW_SPARKS, place_of(one));
        }
    } else if (step < IS_OVER) {
        const Vector from = middle_of(c, end), to = middle_of(c, other_end_of(end));
        const s32 done = (s32)(step - IS_UP), left = (s32)(IS_OVER - step);
        thing::x.set(one, (s16)((from.x * left + to.x * done) >> 4));
        thing::z.set(one, (s16)((from.z * left + to.z * done) >> 4));
    } else if (step == IS_OVER) {
        call_game(c, ROUTINE_MIDDLE, other_end_of(end), place_of(one));
        stand_still(one);
        thing::speed.set(one, 1, DOWN);
        put_on_ground(c, one, -SKY);
    } else {
        const s32 speed = thing::speed(one, 1);
        add_to(thing::y, one, speed >> SPEED_SHIFT);
        thing::speed.set(one, 1, (s16)(speed + GRAVITY));
        const s32 ground = ground_height(c, place_of(one));
        if (thing::y(one) > ground) {
            thing::y.set(one, (s16)ground);
            thing::speed.set(one, 1, 0);
            unit::tunnel.set(one, 0);
            leave_tunnel(one);
            clear_flag(thing::body_flags, one, unit::COMES_DOWN);
        }
    }
    if (step != 1) return;
    play_sound(c, SOUND_OF_FLIGHT, one);
    set_flag(thing::body_flags, one, unit::COMES_DOWN);
    if (!has_lightning) return;
    Place over_it(c);
    over_it.set({start.get().x, start.get().y - SKY, start.get().z});
    show_bolt(c, start.address(), over_it.address(), 200, 1);
}

// ---------------------------------------------------------------- BOLT_FROM_SKY: a bolt strikes it, and it is over there
void step_struck(CPU* c, u32 one, u32 end, u32 step) {
    constexpr u32 STRUCK = 1, VANISHES = 9, IS_SENT = 15, STRUCK_AGAIN = 25, APPEARS = 33;
    switch (step) {
    case STRUCK: case STRUCK_AGAIN: show_bolt_from_sky(c, one); break;
    case VANISHES:
        play_sound(c, SOUND_OF_DOOR, one);
        clear_flag(unit::state_flags, one, unit::ALL_SHOWN);
        show_grey_puffs(c, one);
        break;
    case IS_SENT:
        call_game(c, ROUTINE_MIDDLE, other_end_of(end), place_of(one));
        put_on_ground(c, one);
        break;
    case APPEARS:
        appear(c, one);
        stand_still(one);
        leave_tunnel(one);
        set_flag(thing::body_flags, one, unit::IN_AIR | unit::JUMPED);
        break;
    }
}

// ---------------------------------------------------------------- HOLE: it sinks in and is thrown out at the other end
// Where people watch, on the maps of one of the worlds, sand flies up as it goes in and comes out
void show_sand(CPU* c, u32 one) {
    constexpr u32 WORLD = 28, SANDY_WORLD = 8;       // four maps to a world
    constexpr s32 OVER_GROUND = 100;
    Place at(c);
    copy_place(at.address(), place_of(one));
    at.set({at.get().x, ground_height(c, at.address()) - OVER_GROUND, at.get().z});
    if ((mem_read16(MISSION) & WORLD) != SANDY_WORLD || !view_blocks::holds(place_of(one))) return;
    for (u32 i = 0; i < 2; i++) effects::make_cloud_at(effects::take_effect(c), at.address(), 0, {effects::HOPS, 280, 10, 0x60FFFF, 0});
}

void step_through_hole(CPU* c, u32 one, u32 end, u32 step, bool only_sand) {
    constexpr u32 IS_IN = 8, SAND_AGAIN = 19, COMES_OUT = 21, IS_OUT = 25;
    constexpr s32 DEEP = 500, RISES = 100, SINKS = 10;
    constexpr s16 THROWN_OUT = -6400;
    if (step < IS_IN || step >= SAND_AGAIN) show_sand(c, one);
    if (only_sand) return;
    if (step < IS_IN) {
        draw_near(one, middle_of(c, end));
        put_on_ground(c, one, (s32)(step * step) * SINKS);
    } else if (step == IS_IN) {
        clear_flag(thing::body_flags, one, unit::SHOWN);
        const Place there(c);
        call_game(c, ROUTINE_MIDDLE, other_end_of(end), there.address());
        copy_place(place_of(one), there.address());
        put_on_ground(c, one, DEEP);
    } else if (step >= COMES_OUT) {
        set_flag(thing::body_flags, one, unit::SHOWN);
        put_on_ground(c, one, DEEP - (s32)(step - COMES_OUT + 1) * RISES);
        if (step != IS_OUT) return;
        stand_still(one);
        thing::speed.set(one, 1, THROWN_OUT);
        unit::tunnel.set(one, 0);
        leave_tunnel(one);
        set_flag(thing::body_flags, one, unit::IN_AIR | unit::JUMPED);
    }
}

// ---------------------------------------------------------------- DOOR: it walks in at one and out at the other
void step_through_door(CPU* c, u32 one, u32 end, u32 step) {
    constexpr u32 AT_DOOR = 5, IS_IN = 8, COMES_OUT = 21, IS_OUT = 28;
    const u32 other_end = other_end_of(end);
    const Direction out_here = direction_at(tunnel::mouth(end)), out_there = direction_at(tunnel::mouth(other_end));
    if (step == 1) play_sound(c, SOUND_OF_DOOR, one);
    const Place mouth(c);
    call_game(c, ROUTINE_MOUTH, step < IS_IN ? end : other_end, mouth.address());
    Vector at = vector_at(mouth.address());
    if (step < IS_IN) {
        at.x = (s16)(at.x - (out_here.x * (s32)step >> 6));
        at.z = (s16)(at.z - (out_here.z * (s32)step >> 6));
        thing::facing.set(one, (u16)((tunnel::mouth(end) + HALF_A_TURN) & ANGLE_MASK));
        if (step < AT_DOOR) {
            draw_near(one, at);
            thing::y.set(one, half_way(thing::y(one), at.y));
            return;
        }
    } else if (step < COMES_OUT) {
        constexpr s32 INSIDE = 8;                    // an eighth of 4096, behind the mouth
        clear_flag(thing::body_flags, one, unit::SHOWN);
        at.x -= out_there.x / INSIDE;
        at.z -= out_there.z / INSIDE;
        thing::facing.set(one, (u16)tunnel::mouth(other_end));
    } else {
        constexpr s32 A_STEP = 64;
        set_flag(thing::body_flags, one, unit::SHOWN);
        add_to(thing::x, one, out_there.x / A_STEP);
        add_to(thing::z, one, out_there.z / A_STEP);
        thing::y.set(one, (s16)at.y);
        if (step != IS_OUT) return;
        unit::tunnel.set(one, 0);
        stand_still(one);
        leave_tunnel(one);
        clear_flag(thing::body_flags, one, unit::IN_AIR | unit::JUMPED);
    }
    write_vector(mouth.address(), at);
    copy_place(place_of(one), mouth.address());
}
}  // namespace

void step_in_tunnel(CPU* c, u32 one) {
    const u32 step = unit::leaving_steps(one) + 1, end = unit::tunnel(one);
    unit::leaving_steps.set(one, step);
    if (!end) {
        step_by_powerup(c, one, step);
    } else {
        switch (tunnel::kind(end)) {
        case DOOR: step_through_door(c, one, end, step); break;
        case HOLE: step_through_hole(c, one, end, step, false); break;
        case LIGHTNING: case LIFTS: step_lifted(c, one, end, step); break;
        case BOLT_FROM_SKY: step_struck(c, one, end, step); break;
        case THROWS: if (!step_thrown(c, one, end)) return; break;
        }
    }
    if (kind_of_thing(c, one) != KIND_VEHICLE) {
        call_game(c, ROUTINE_MATRIX_OF_ANGLES, one + thing::ANGLES, thing::turned.at(one, 0));
        call_game(c, ROUTINE_MATRIX_OF_ANGLES, one + thing::ANGLES, unit::body_turn.at(one, 0));
        step_warmth(c, one);
    }
    call_game(c, ROUTINE_CHANGE_SECTOR, one, 0);
    call_game(c, ROUTINE_BODY_FOLLOWS, one);
    copy_place(one + thing::LAST_PLACE, place_of(one));
}

// ENG 80076A60: a step of a unit's way through a tunnel, or by the teleport power-up. in: the unit
void tunnel_step(CPU* c) { step_in_tunnel(c, c->r[4]); }

// ENG 80078534: a step of its way through a hole. in: the unit; not 0: only the sand that flies up
void hole_step(CPU* c) {
    const u32 one = c->r[4];
    step_through_hole(c, one, unit::tunnel(one), unit::leaving_steps(one), c->r[5] != 0);
}

// ---------------------------------------------------------------- stepping into one
namespace {
u32 half_square(s32 place, u32 map_half) {
    constexpr s32 HALF_SQUARE = 256;
    return (u32)((place + (s32)map_half) / HALF_SQUARE) & 0xFFFF;
}

// On the ground, on foot
bool can_enter(CPU* c, u32 one) {
    constexpr s32 HARDLY_OVER = 50;
    if (kind_of_thing(c, one) == KIND_UNIT) return !unit::vehicle(one) && thing::y(one) + HARDLY_OVER >= ground_height(c, place_of(one));
    const u32 flags = thing::body_flags(one);
    return !(flags & (unit::IN_AIR | unit::JUMPED)) || flags & unit::ON_THING;
}

bool walks_into(u32 one, u32 door) {
    constexpr s32 LEAST = 1153, MOST = LEAST + 1790;  // of the angle between where it looks and where one comes out
    const s32 between = (thing::facing(one) - (s32)tunnel::mouth(door)) & (s32)ANGLE_MASK;
    return between >= LEAST && between <= MOST;
}
}  // namespace

bool enter_tunnel(CPU* c, u32 one) {
    const u32 ROUTINE_TUNNEL_AT = ra(0x80082B88u);   // (x, z in half squares, 0): the end of a tunnel there, 0 none
    if (!can_enter(c, one)) return false;
    const u32 end = call_game(c, ROUTINE_TUNNEL_AT, half_square(thing::x(one), MAP_HX), half_square(thing::z(one), MAP_HZ), 0);
    if (!end || kind_of_thing(c, one) != KIND_UNIT) {
        if (!(unit::effect_flags(one) & unit::MAY_GO_IN)) {
            set_flag(unit::effect_flags, one, unit::MAY_GO_IN);
            unit::tunnel.set(one, 0);
        }
        return false;
    }
    if (tunnel::kind(end) == DOOR || tunnel::kind(end) == ONE_WAY_DOOR) {
        if (!walks_into(one, end)) return false;
        set_flag(unit::effect_flags, one, unit::MAY_GO_IN);
    }
    if (!(unit::effect_flags(one) & unit::MAY_GO_IN)) return false;
    clear_flag(unit::effect_flags, one, unit::MAY_GO_IN);
    set_flag(unit::effect_flags, one, unit::TELEPORTS);
    unit::tunnel.set(one, end);
    unit::leaving_steps.set(one, 0);
    stand_still(one);
    return true;
}

// ENG 800782C4: a unit that stands on the end of a tunnel sets out through it. in: the unit. out: 1 it does
u32 enter_tunnel_here(CPU* c) { return enter_tunnel(c, c->r[4]); }

// ENG 80077B48: the step of a unit or a vehicle: on its way through a tunnel, or else over the ground. in: the thing
void whole_step(CPU* c) {
    constexpr u32 ONE_LESS = 0x10;                   // unit::JUST_SENT counts seven steps
    const u32 one = c->r[4], flags = unit::effect_flags(one);
    if (flags & unit::TELEPORTS) return step_in_tunnel(c, one);
    if (flags & unit::JUST_SENT) unit::effect_flags.set(one, flags - ONE_LESS);
    else enter_tunnel(c, one);
    step_body(c, one);
    if (const u8 left = unit::takes_nothing(one)) unit::takes_nothing.set(one, (u8)(left - 1));
}
}  // namespace bodies
