// marks.cpp - the rewrite, family OURS_SCENERY: what is seen around a thing and goes with it (marks.h).
// Each routine leaves the same memory as the game's own. They are part of the rules although they are only seen: some draw from
// the battle's random numbers, and the list they are in is as long for everyone.
//
// When the list of effects is full there is no place for a new one. The game then began it at address 0; ours do nothing.
#include "marks.h"
#include "physics.h"
#include "region.h"

namespace marks {
namespace {

using namespace shots;

// The tables of routines, one for each kind of mark: how it ends, how it is drawn, its step
const u32 NO_KIND = ra(0x80053D9Cu);               // what an effect is of before and after it is of a kind
const u32 STAR_ROUND_HEAD = ra(0x80053CC4u), PUFF = ra(0x80053C9Cu), STAR = ra(0x80053CECu);
const u32 SEAT_MARK = ra(0x80053D14u), RISING_MARK = ra(0x80053D3Cu), GLOW = ra(0x80053D64u);

const u32 ROUTINE_GIVE_PLACE_BACK = ra(0x80084440u);   // (an effect): its place in the list is free
const u32 VIEW_NOW = ra(0x800C04B4u);              // -> the view whose turn it is (view)
const u32 SEEN_RANDOM = ra(0x800BC8C8u);           // the last random number of those that only effects draw

constexpr u32 GOES_ON = 1, IS_OVER = 0;            // what a step answers
constexpr u32 GREY = 0x808080;                     // a picture in its own colours

bool is_gone(u32 whom) { return watcher::number(whom) == watcher::NO_NUMBER; }

// What every mark begins with
void begin(u32 mark, u32 kind, s32 mixing) {
    using namespace seen_effect;
    constexpr u8 PLAIN = 0x2C;
    half_22.set(mark, 0);
    aside.set(mark, 0);
    look_flags.set(mark, mixing < 0 ? PLAIN : PLAIN | SEE_THROUGH);
    seen_effect::mixing.set(mark, (u8)(mixing < 0 ? 0 : mixing));
    byte_27.set(mark, 1);
    routines.set(mark, kind);
}

// The effects' own random numbers
u32 seen_random() {
    const u32 next = mem_read32(SEEN_RANDOM) * 6251 + 0x27BCF;
    mem_write32(SEEN_RANDOM, next);
    return next & 0xFFF;
}

void end(CPU* c, u32 mark, u32 flags) {
    seen_effect::routines.set(mark, NO_KIND);
    if (flags & FREE_ITS_PLACE) call_game(c, ROUTINE_GIVE_PLACE_BACK, mark);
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
    begin(mark, PUFF, 1);
    copy_place(mark, whom + thing::POSITION);
    seen_effect::colour.set(mark, COLOUR);
    seen_effect::look.set(mark, LOOK);
    seen_effect::size.set(mark, 0);
    puff::steps.set(mark, 0);
    puff::whom.set(mark, whom);
    puff::grows.set(mark, (u16)grows);
    if (way < std::size(WAYS)) {
        const Way& w = WAYS[way];
        seen_effect::turned.set(mark, w.turned);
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
    seen_effect::aside.set(mark, (s16)aside);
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
    begin(mark, kind, 1);
    copy_place(mark, whom + thing::BODY + body::POSITION);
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
    begin(mark, SEAT_MARK, -1);
    for (u32 at = 0; at < position::SIZE; at += 4) mem_write32(mark + at, 0);   // its first step puts it over the seat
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
    seen_effect::turned.set(mark, 0);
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

// ---------------------------------------------------------------- a mark that rises
// ENG 8008E2B0 (a mark) -> 0: it is over. It rises from a thing, grows and fades, as the numbers of its way say.
u32 step_rising_mark(CPU* c) {
    const u32 mark = c->r[4], way = rising_mark::way(mark), whom = rising_mark::whom(mark);
    rising_mark::steps.set(mark, (u16)(rising_mark::steps(mark) + 1));
    rising_mark::up.set(mark, (s16)(rising_mark::up(mark) - rising_way::rises(way)));
    if (is_gone(whom)) return IS_OVER;

    seen_effect::x.set(mark, (s16)(thing::x(whom) + rising_mark::aside(mark)));
    seen_effect::y.set(mark, (u16)(thing::y(whom) + rising_mark::up(mark)));
    seen_effect::z.set(mark, (s16)(thing::z(whom) + rising_mark::ahead(mark)));
    const u32 size = seen_effect::size(mark);
    if ((s16)size < rising_way::largest(way)) seen_effect::size.set(mark, (u16)(size + rising_way::grows(way)));
    const u32 colour = seen_effect::colour(mark), fades = rising_way::fades(way);
    if (fades >= colour) return IS_OVER;
    seen_effect::colour.set(mark, (colour - fades) & 0xFFFFFF);
    return GOES_ON;
}

// ---------------------------------------------------------------- glows
namespace {

// Scenery that a blow has bent takes along what glows on it, the more the higher that is
void bend_along(u32 mark, u32 whom) {
    const s32 up = glow::offset(mark, 1);
    seen_effect::x.set(mark, (s16)(seen_effect::x(mark) + (scenery::bend(whom, 0) * up >> 12)));
    seen_effect::z.set(mark, (s16)(seen_effect::z(mark) + (scenery::bend(whom, 1) * up >> 12)));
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
    begin(mark, GLOW, glow.mixing);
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
    if (!whom) {
        copy_place(mark, offset_at);                // it is of no one: that is where it stays
    } else {
        if (offset_at) copy_place(glow::offset.at(mark, 0), offset_at);
        put_by_offset(mark, whom);
        if (kind_of_thing(c, whom) == KIND_SCENERY) bend_along(mark, whom);
    }
    if (glow.begins_anywhere && glow.first_look != glow.last_look) {
        const u32 pictures = glow::last_look(mark) - glow::first_look(mark);
        seen_effect::look.set(mark, (u8)(glow.first_look + ((random_number(c) & 0xFFF) * pictures >> 12)));
    }
    seen_effect::turned.set(mark, 0);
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
    glow.mixing = (s8)on_stack(5);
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
