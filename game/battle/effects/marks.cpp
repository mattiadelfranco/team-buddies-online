// marks.cpp - the rewrite, family OURS_SCENERY: what is seen around a thing and goes with it (marks.h).
// Each routine leaves the same memory as the game's own. They are part of the rules although they are only seen: some draw from
// the battle's random numbers, and the list they are in is as long for everyone.
//
// When the list of effects is full there is no place for a new one. The game then began it at address 0; ours do nothing.
#include "effects.h"
#include "marks.h"
#include "game/battle/physics/physics.h"
#include "game/recompiled/region.h"
#include <algorithm>

namespace marks {
namespace {

using namespace shots;

const u32 NO_KIND = ra(0x80053D9Cu);               // what an effect is of before and after it is of a kind
const u32 VIEW_NOW = ra(0x800C04B4u);              // -> the view whose turn it is (view)

constexpr u32 GOES_ON = 1, IS_OVER = 0;            // what a step answers
constexpr u32 GREY = 0x808080;                     // a picture in its own colours

bool is_gone(u32 whom) { return watcher::number(whom) == watcher::NO_NUMBER; }

// The effects' own random numbers, 0 to 4095
u32 seen_random() { return effects::seen_chance() & 0xFFF; }

void end(CPU* c, u32 mark, u32 flags) {
    seen_effect::routines.set(mark, NO_KIND);
    if (flags & effects::FREE_ITS_PLACE) effects::give_back_effect(c, mark);
}

} // namespace

// ENG 8008D320, 8008DF14, 8008E25C, 8008E384 and 8008E7AC (a mark, flags: FREE_ITS_PLACE)
void end_mark(CPU* c) { end(c, c->r[4], c->r[5]); }

// ENG 8008D454 and 8008DA6C, the same for a star
void end_star(CPU* c) {
    star::whom.set(c->r[4], 0);
    end(c, c->r[4], c->r[5]);
}

// ENG 8008E7E0: the step of what has no kind
void step_nothing(CPU*) {}

// ---------------------------------------------------------------- puffs
namespace {
// The ways a puff goes: turned so, it begins so far to the side and up from whom it is of, and goes on at that speed
struct Way { s16 turned, aside, up, speed_aside, speed_up; };
constexpr Way WAYS[] = {
    {0, -100, -350, -30, 0}, {2048, 100, -350, 30, 0},          // out to the left and to the right,
    {3584, -100, -500, -20, -20}, {2560, 100, -500, 20, -20}};  // and the same, rising
} // namespace

// ENG 8008D1DC (a mark, whom it is of, which way, by how much it grows a step) -> the mark
u32 begin_puff(CPU* c) {
    const u32 mark = c->r[4], whom = c->r[5], way = c->r[6], grows = c->r[7];
    if (!mark) return mark;
    constexpr u32 COLOUR = 0x805030;
    constexpr u8 LOOK = 9;
    effects::begin_any(mark, whom + thing::POSITION, seen_effect::ADDED, PUFF);
    seen_effect::colour.set(mark, COLOUR);
    seen_effect::look.set(mark, LOOK);
    seen_effect::size.set(mark, 0);
    puff::steps.set(mark, 0);
    puff::whom.set(mark, whom);
    puff::grows.set(mark, (u16)grows);
    if (way < std::size(WAYS)) {
        const Way& w = WAYS[way];
        seen_effect::turn.set(mark, w.turned);
        puff::aside.set(mark, w.aside);
        puff::up.set(mark, w.up);
        puff::speed_aside.set(mark, w.speed_aside);
        puff::speed_up.set(mark, w.speed_up);
    }
    return mark;
}

// ENG 8008D374 (a puff) -> 0: it is over. It grows, stays as it is for a moment and then shrinks, twice as fast.
u32 step_puff(CPU* c) {
    const u32 mark = c->r[4], whom = puff::whom(mark);
    if (is_gone(whom)) return IS_OVER;
    constexpr u32 GROWN = 7, BEGINS_TO_SHRINK = 11;
    const u32 steps = puff::steps(mark), size = seen_effect::size(mark), grows = puff::grows(mark);
    if (steps < GROWN) seen_effect::size.set(mark, (u16)(size + grows));
    else if (steps >= BEGINS_TO_SHRINK) seen_effect::size.set(mark, (u16)(size - 2 * grows));
    if ((s16)seen_effect::size(mark) < 0) return IS_OVER;

    puff::steps.set(mark, (u16)(steps + 1));
    copy_place(mark, whom + thing::POSITION);
    const s32 aside = puff::aside(mark), up = puff::up(mark);
    seen_effect::drawn_aside.set(mark, 0, (s16)aside);
    seen_effect::y.set(mark, (u16)(seen_effect::y(mark) + up));
    puff::aside.set(mark, (s16)(aside + puff::speed_aside(mark)));
    puff::up.set(mark, (s16)(up + puff::speed_up(mark)));
    return GOES_ON;
}

// ---------------------------------------------------------------- stars
namespace {

// How far the top of a body is from its feet, and from its middle
s32 height_of(u32 whom) { return abs(physics::top_of(whom + thing::BODY) - thing::y(whom)); }
s32 half_height(u32 whom) { return abs(physics::top_of(whom + thing::BODY) - body::y(whom + thing::BODY)); }

void begin_star_of(u32 mark, u32 whom, u32 kind, u32 colour, u8 look) {
    constexpr u16 SMALL = 4;
    effects::begin_any(mark, whom + thing::BODY + body::POSITION, seen_effect::ADDED, kind);
    seen_effect::colour.set(mark, colour);
    seen_effect::look.set(mark, look);
    seen_effect::size.set(mark, SMALL);
    star::whom.set(mark, whom);
    star::steps.set(mark, 0);
}

// How high above the top of whom it is of a star is that goes round the head: five eighths of half the height
void put_round_head(u32 mark) { star::up.set(mark, (s16)(-5 * half_height(star::whom(mark)) / 8)); }

// Where the head is of whom a star is of. One that is held up is on top of who holds it
s32 height_of_head(u32 whom) {
    const u32 the_body = whom + thing::BODY, holder = unit::held_by(whom);
    if (!holder) return physics::top_of(the_body);
    return body::y(holder + thing::BODY) - (physics::bottom_of(the_body) - physics::top_of(the_body));
}

u32 step_star_at(u32 mark) {
    const u32 whom = star::whom(mark);
    if (is_gone(whom)) return IS_OVER;
    constexpr u32 GROWN = 3, BEGINS_TO_SHRINK = 7, GROWS = 48, SHRINKS = 16;
    const u32 steps = star::steps(mark), size = seen_effect::size(mark);
    if (steps < GROWN) seen_effect::size.set(mark, (u16)(size + GROWS));
    else if (steps >= BEGINS_TO_SHRINK) seen_effect::size.set(mark, (u16)(size - SHRINKS));
    if ((s16)seen_effect::size(mark) < 0) return IS_OVER;

    star::steps.set(mark, (u16)(steps + 1));
    const s32 angle = star::angle(mark), away = star::away(mark);
    const Vector middle = physics::middle_of(whom + thing::BODY);
    write_vector(mark, {middle.x + (away * cosine(angle) >> 12), height_of_head(whom) + star::up(mark),
                        middle.z + (-away * sine(angle) >> 12)});
    return GOES_ON;
}

} // namespace

// ENG 8008D4AC (a mark, whom it is of) -> the mark: a star at some place around its middle
u32 begin_star(CPU* c) {
    const u32 mark = c->r[4], whom = c->r[5];
    if (!mark) return mark;
    constexpr u8 LOOK = 4;
    begin_star_of(mark, whom, STAR, GREY, LOOK);
    seen_random();                                  // the first is not used
    const u32 further = seen_random();              // up to twice as far from it as it is wide
    star::away.set(mark, (s16)((ONE + further) * (u32)physics::radius_of(whom + thing::BODY) >> 12));
    star::angle.set(mark, (s16)seen_random());
    star::up.set(mark, (s16)(sine((s32)seen_random()) * height_of(whom) >> 13));   // no more than half of it, up or down
    return mark;
}

// ENG 8008D7E8 (a star) -> 0: it is over
u32 step_star(CPU* c) { return step_star_at(c->r[4]); }

// ENG 8008DAC0 (a mark, whom it is of, at what angle) -> the mark: one of the stars that go round the head of who is stunned
u32 begin_star_round_head(CPU* c) {
    const u32 mark = c->r[4], whom = c->r[5], angle = c->r[6];
    if (!mark) return mark;
    constexpr u32 YELLOW = 0x408080;
    constexpr u8 LOOK = 5;
    begin_star(c);                                  // the game made any star of it first, which draws random numbers
    begin_star_of(mark, whom, STAR_ROUND_HEAD, YELLOW, LOOK);
    star::away.set(mark, (s16)(physics::radius_of(whom + thing::BODY) * 3 / 2));
    star::angle.set(mark, (s16)angle);
    put_round_head(mark);
    return mark;
}

// ENG 8008DD2C (a star that goes round) -> 0: it is over
u32 step_star_round_head(CPU* c) {
    constexpr s32 TURNS = 256;
    const u32 mark = c->r[4];
    star::angle.set(mark, (s16)(star::angle(mark) + TURNS));
    put_round_head(mark);
    return step_star_at(mark);
}

// ---------------------------------------------------------------- the mark over a seat
// ENG 8008DF68 (a mark, a vehicle, a unit, which seat) -> the mark: shows the player where the unit can get in, with the button
// that does it
u32 begin_seat_mark(CPU* c) {
    const u32 mark = c->r[4], the_vehicle = c->r[5], buddy = c->r[6], seat = c->r[7];
    if (!mark) return mark;
    constexpr u32 BUTTON_THAT_ACTS = 10;            // which of the game's own
    constexpr u16 CIRCLE = 0x2000;
    constexpr u8 CIRCLE_LOOK = 8, OTHER_LOOK = 98;
    constexpr u32 WORD_48 = 30;                     // nothing is known to read it
    effects::begin_any(mark, mark, effects::HIDES_WHAT_IS_BEHIND, SEAT_MARK);
    effects::put_place(mark, {0, 0, 0});            // its first step puts it over the seat
    seat_mark::vehicle.set(mark, the_vehicle);
    seat_mark::unit.set(mark, buddy);
    seat_mark::seat.set(mark, (s16)seat);
    seat_mark::height.set(mark, 0);
    seat_mark::rises.set(mark, 1);
    const u32 its_view = unit::view(buddy), buttons = its_view ? view::buttons(its_view) : 0;
    const bool circle = !buttons || mem_read16(buttons + 2 * BUTTON_THAT_ACTS) == CIRCLE;
    seen_effect::look.set(mark, circle ? CIRCLE_LOOK : OTHER_LOOK);
    seen_effect::colour.set(mark, GREY);
    seen_effect::size.set(mark, 256);
    seen_effect::turn.set(mark, 0);
    seat_mark::word_48.set(mark, WORD_48);
    return mark;
}

// ENG 8008E040 (a seat's mark) -> 0: it is over, as soon as the player would not get in there any more. It goes up and down.
u32 step_seat_mark(CPU* c) {
    const u32 mark = c->r[4], the_vehicle = seat_mark::vehicle(mark), buddy = seat_mark::unit(mark);
    const s32 seat = seat_mark::seat(mark);
    if (is_gone(the_vehicle) || is_gone(buddy)) return IS_OVER;
    if (view::unit(mem_read32(VIEW_NOW)) != buddy) return IS_OVER;
    if (vehicle::seats(the_vehicle, (u32)seat)) return IS_OVER;
    if (unit::near_vehicle(buddy) != the_vehicle || unit::near_seat(buddy) != seat) return IS_OVER;

    constexpr u32 STEP = 60, HIGHEST = 300, ABOVE_SEAT = 400;
    copy_place(mark, vehicle::seat_place(the_vehicle, (u32)seat));
    const u32 rises = seat_mark::rises(mark);
    const u32 height = (seat_mark::height(mark) + (rises ? STEP : -STEP)) & 0xFFFF;
    seat_mark::height.set(mark, (u16)height);
    if (height == 0 || height >= HIGHEST) seat_mark::rises.set(mark, 1 - rises);
    seen_effect::y.set(mark, (u16)(seen_effect::y(mark) - ABOVE_SEAT - height));
    return GOES_ON;
}

// ---------------------------------------------------------------- the mark over a head
namespace {

constexpr s32 ABOVE_THE_TOP = 256, ABOVE_THE_FEET = 750;

// What an order looks like over the thing it is about
OrderPicture picture_of(s32 order) {
    switch (order) {
    case 261: case 267: case 269: case 271: case 573: return DEFEND;
    case 263: return BUILD;
    default: return ATTACK;
    }
}

s32 over_top_of(u32 whom) { return physics::top_of(whom + thing::BODY) - ABOVE_THE_TOP; }
s32 over_head_of(u32 buddy) { return thing::y(buddy) - ABOVE_THE_FEET; }

void begin_order(u32 mark, u32 whom, s32 order) {
    constexpr u16 LASTS = 100;
    over_head_mark::steps.set(mark, LASTS);
    over_head_mark::says.set(mark, over_head_mark::SAYS_NOTHING);
    seen_effect::y.set(mark, (u16)over_top_of(whom));
    seen_effect::look.set(mark, picture_of(order));
}

void begin_bubble(CPU* c, u32 mark, u32 whom, u16 says) {
    constexpr u16 LASTS = 50, BUBBLE_SIZE = 307;
    over_head_mark::steps.set(mark, LASTS);
    over_head_mark::says.set(mark, says);
    seen_effect::size.set(mark, BUBBLE_SIZE);
    seen_effect::y.set(mark, (u16)over_head_of(whom));
    seen_effect::look.set(mark, 0);
    if (kind_of_thing(c, whom) == KIND_UNIT) unit::bubble.set(whom, mark);
}

// Up and down between the thing and the mark's highest
void swing(u32 mark) {
    constexpr s32 STEP = 32, OVER_ITS_PLACE = 256;
    const u32 rises = over_head_mark::rises(mark);
    const s16 up = (s16)(over_head_mark::swing(mark) + (rises ? STEP : -STEP));
    over_head_mark::swing.set(mark, up);
    if (up <= 0 || up >= over_head_mark::highest(mark)) over_head_mark::rises.set(mark, 1 - rises);
    seen_effect::drawn_aside.set(mark, 0, (s16)(-OVER_ITS_PLACE - up));
    seen_effect::drawn_aside.set(mark, 1, (s16)-up);
}

} // namespace

// ENG 8008C87C (a mark, -> the team whose order it is or 0, -> its place, how it mixes, and on the stack: whom it is over, how high
// it swings, an order or, below 0, the icon of what the buddy says, all its bits turned over) -> the mark
u32 begin_over_head(CPU* c) {
    const u32 mark = c->r[4], its_team = c->r[5], at = c->r[6];
    const s32 blend = std::max((s32)(s8)c->r[7], effects::HIDES_WHAT_IS_BEHIND);
    const u32 whom = effects::stacked_argument(c, 0), highest = effects::stacked_argument(c, 1);
    const s32 order = (s32)effects::stacked_argument(c, 2);
    if (!mark) return mark;
    constexpr u16 WHOLE = 256;
    effects::begin_any(mark, at, blend, OVER_HEAD);
    seen_effect::colour.set(mark, GREY);
    seen_effect::size.set(mark, WHOLE);
    seen_effect::turn.set(mark, 0);
    seen_effect::flags.set(mark, seen_effect::flags(mark) | seen_effect::GOES_ON);
    over_head_mark::team.set(mark, its_team);
    over_head_mark::whom.set(mark, whom);
    over_head_mark::swing.set(mark, 0);
    over_head_mark::highest.set(mark, (s16)highest);
    over_head_mark::rises.set(mark, 1);
    if (order >= 0) begin_order(mark, whom, order);
    else begin_bubble(c, mark, whom, (u16)~order);
    return mark;
}

// ENG 8008C7B4 (a mark over a head, flags: FREE_ITS_PLACE)
void end_over_head(CPU* c) {
    const u32 mark = c->r[4], flags = c->r[5];
    if (const u32 its_team = over_head_mark::team(mark)) team::order_mark.set(its_team, 0);
    const u32 whom = over_head_mark::whom(mark);
    const bool is_bubble = over_head_mark::says(mark) != over_head_mark::SAYS_NOTHING;
    if (is_bubble && whom && !is_gone(whom) && kind_of_thing(c, whom) == KIND_UNIT) unit::bubble.set(whom, 0);
    end(c, mark, flags);
}

// ENG 8008CAC0 (a mark over a head) -> the steps it still has, 0: it is over
u32 step_over_head(CPU* c) {
    const u32 mark = c->r[4], whom = over_head_mark::whom(mark);
    if (is_gone(whom)) {
        over_head_mark::steps.set(mark, 0);
        return IS_OVER;
    }
    copy_place(mark, whom + thing::POSITION);
    const bool is_unit = kind_of_thing(c, whom) == KIND_UNIT;
    seen_effect::y.set(mark, (u16)(is_unit ? over_head_of(whom) : over_top_of(whom)));
    const u16 steps = (u16)(over_head_mark::steps(mark) - 1);
    over_head_mark::steps.set(mark, steps);
    if (over_head_mark::says(mark) == over_head_mark::SAYS_NOTHING) swing(mark);
    return steps;
}

// ---------------------------------------------------------------- a mark that rises
// ENG 8008E2B0 (a mark) -> 0: it is over. It rises from a thing, grows and fades, as the numbers of its way say.
u32 step_rising_mark(CPU* c) {
    const u32 mark = c->r[4], way = rising_mark::way(mark), whom = rising_mark::whom(mark);
    rising_mark::steps.set(mark, (u16)(rising_mark::steps(mark) + 1));
    rising_mark::up.set(mark, (s16)(rising_mark::up(mark) - puff_course::rise(way)));
    if (is_gone(whom)) return IS_OVER;

    seen_effect::x.set(mark, (u16)(thing::x(whom) + rising_mark::aside(mark)));
    seen_effect::y.set(mark, (u16)(thing::y(whom) + rising_mark::up(mark)));
    seen_effect::z.set(mark, (u16)(thing::z(whom) + rising_mark::ahead(mark)));
    const u32 size = seen_effect::size(mark);
    if ((s16)size < puff_course::last_size(way)) seen_effect::size.set(mark, (u16)((s32)size + puff_course::size_step(way)));
    const u32 colour = seen_effect::colour(mark), fades = puff_course::colour_loss(way);
    if (fades >= colour) return IS_OVER;
    seen_effect::colour.set(mark, (colour - fades) & 0xFFFFFF);
    return GOES_ON;
}

// ---------------------------------------------------------------- glows
namespace {

// Scenery that a blow has bent takes along what glows on it, the more the higher that is
void bend_along(u32 mark, u32 whom) {
    const s32 up = glow::offset(mark, 1);
    seen_effect::x.set(mark, (u16)(seen_effect::x(mark) + (scenery::bend(whom, 0) * up >> 12)));
    seen_effect::z.set(mark, (u16)(seen_effect::z(mark) + (scenery::bend(whom, 1) * up >> 12)));
}

void put_by_offset(u32 mark, u32 whom) {
    copy_place(mark, whom + thing::POSITION);
    const Vector place = vector_at(mark), offset = get(glow::offset, mark);
    write_vector(mark, {place.x + offset.x, place.y + offset.y, place.z + offset.z});
}

void show_next_picture(u32 mark) {
    const u32 first = glow::first_look(mark), last = glow::last_look(mark);
    if (first == last || glow::look_steps(mark) != glow::steps_a_look(mark)) return;
    const u32 next = (seen_effect::look(mark) + 1) & 0xFF;
    seen_effect::look.set(mark, (u8)(next > last ? first : next));
    glow::look_steps.set(mark, 0);
}

} // namespace

void begin_glow(CPU* c, u32 mark, u32 whom, const Glow& glow, u32 offset_at) {
    if (!mark) return;
    effects::begin_any(mark, whom ? whom + thing::POSITION : offset_at, glow.blend, GLOW);
    glow::whom.set(mark, whom);
    seen_effect::look.set(mark, (u8)glow.first_look);
    glow::first_look.set(mark, (u16)(glow.first_look & 0xFF));
    glow::last_look.set(mark, (u16)(glow.last_look & 0xFF));
    glow::look_steps.set(mark, 0);
    glow::steps_a_look.set(mark, (u16)(glow.steps_a_look & 0xFF));
    glow::lasts.set(mark, (s16)glow.lasts);
    glow::age.set(mark, 0);
    seen_effect::colour.set(mark, glow.colour);
    seen_effect::size.set(mark, (u16)glow.size);
    set(glow::offset, mark, {0, 0, 0});
    if (whom) {                                     // that of no one stays where `offset_at` says
        if (offset_at) copy_place(glow::offset.at(mark, 0), offset_at);
        put_by_offset(mark, whom);
        if (kind_of_thing(c, whom) == KIND_SCENERY) bend_along(mark, whom);
    }
    if (glow.begins_anywhere && glow.first_look != glow.last_look) {
        const u32 pictures = glow::last_look(mark) - glow::first_look(mark);
        seen_effect::look.set(mark, (u8)(glow.first_look + ((random_number(c) & 0xFFF) * pictures >> 12)));
    }
    seen_effect::turn.set(mark, 0);
}

// ENG 8008E3D8 (a mark, whom it stays with or 0, its first look, its colour, and on the stack: its size, how it mixes, how long it
// lasts, its last look, steps for each look, whether it begins with any of them, -> how far from whom or 0) -> the mark
u32 make_glow(CPU* c) {
    const auto on_stack = [c](u32 number) { return mem_read32(c->r[29] + 4 * number); };
    const u32 mark = c->r[4];
    Glow glow{};
    glow.first_look = c->r[6] & 0xFF;
    glow.colour = c->r[7];
    glow.size = on_stack(4) & 0xFFFF;
    glow.blend = std::max((s32)(s8)on_stack(5), effects::HIDES_WHAT_IS_BEHIND);
    glow.lasts = (s16)on_stack(6);
    glow.last_look = on_stack(7) & 0xFF;
    glow.steps_a_look = on_stack(8) & 0xFF;
    glow.begins_anywhere = on_stack(9) != 0;
    begin_glow(c, mark, c->r[5], glow, on_stack(10));
    return mark;
}

// ENG 8008E604 (a glow) -> 0: it is over, with its time or with whom it is of
u32 step_glow(CPU* c) {
    const u32 mark = c->r[4], whom = glow::whom(mark);
    if (whom) {
        if (is_gone(whom)) return IS_OVER;
        const u32 kind = kind_of_thing(c, whom);
        if (kind == KIND_UNIT && unit::state_flags(whom) & unit::DYING) return IS_OVER;
        put_by_offset(mark, whom);
        if (kind == KIND_SCENERY) bend_along(mark, whom);
    }
    show_next_picture(mark);
    if (glow::lasts(mark) > 0 && glow::age(mark) >= glow::lasts(mark)) return IS_OVER;
    glow::age.set(mark, (u16)(glow::age(mark) + 1));
    glow::look_steps.set(mark, (u16)(glow::look_steps(mark) + 1));
    return GOES_ON;
}

} // namespace marks
