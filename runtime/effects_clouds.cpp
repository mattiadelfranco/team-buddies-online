// effects_clouds.cpp - the rewrite, family OURS_EFFECTS: the clouds, the effect that the battle shows most: smoke, dust,
// splashes, fire. The fourteen kinds differ in how fast they start, how they fall and how long they last.
#include "effects.h"

namespace effects {
namespace {

const u32 CLOUD_ROUTINES = ra(0x80053B34u);

// A number by chance from `least` on, `reach` (a power of 2) different ones
s16 from(s32 least, u32 reach) { return (s16)(least + (s32)(seen_chance() & (reach - 1))); }
// and one up to `most`: these are drawn downwards
s16 up_to(s32 most, u32 reach) { return (s16)(most - (s32)(seen_chance() & (reach - 1))); }
// as far one way as the other, nearly
s16 around_0(u32 reach) { return from(-(s32)(reach / 2), reach); }

struct Course { s32 gravity, lifetime, fades_from; };
void set_course(u32 cloud, const Course& course) {
    seen_effect::gravity.set(cloud, (s16)course.gravity);
    cloud_effect::lifetime.set(cloud, (u16)course.lifetime);
    cloud_effect::fades_from.set(cloud, (u16)course.fades_from);
}

// Which of the three is drawn first is not the same for all kinds, and with another order every number after it is another
void set_speed(u32 cloud, s16 x, s16 y, s16 z) {
    seen_effect::speed.set(cloud, 0, x);
    seen_effect::speed.set(cloud, 1, y);
    seen_effect::speed.set(cloud, 2, z);
}
constexpr Course LONG = {4, 26, 10}, SHORT = {0, 7, 5};

// Up out of one point, `reach` wide and at least 64 fast
void begin_fountain(u32 cloud, u32 reach) {
    const s16 x = around_0(reach), z = around_0(reach), y = up_to(-64, reach);
    set_speed(cloud, x, y, z);
    set_course(cloud, LONG);
}

void begin_narrow_fountain(u32 cloud) {
    const u32 both = seen_chance();
    const s16 x = (s16)((both & 15) - 8), z = (s16)((both >> 16 & 15) - 8), y = up_to(-54, 32);
    set_speed(cloud, x, y, z);
    set_course(cloud, LONG);
}

// With a speed of its own the game counts that twice: here, and once more as for every kind
void begin_rising(u32 cloud, u32 speed) {
    if (speed) {
        const Vector given = vector_at(speed);
        const s16 x = around_0(32), y = around_0(32), z = around_0(32);
        set_speed(cloud, (s16)(given.x + x), (s16)(given.y + y), (s16)(given.z + z));
    } else {
        const s16 x = around_0(64), y = from(63, 32), z = around_0(64);
        set_speed(cloud, x, y, z);
    }
    set_course(cloud, {-8, 5, 1});
}

// All of them along a ring, and they hide what is behind them
void begin_ring(u32 cloud) {
    const s32 angle = (s32)seen_chance();
    set_speed(cloud, (s16)(sine(angle) >> 7), -32, (s16)(cosine(angle) >> 7));
    set_course(cloud, {0, 26, 10});
    seen_effect::primitive.set(cloud, seen_effect::PICTURE);
    seen_effect::blend.set(cloud, 0);
}

void begin_kind(u32 cloud, u32 kind, u32 speed) {
    switch (kind) {
    case JUMPS_UP:
        set_speed(cloud, 0, -100, 0);
        set_course(cloud, {8, 13, 5});
        seen_effect::y.set(cloud, (u16)(seen_effect::y(cloud) - 300));
        break;
    case FOUNTAIN: begin_fountain(cloud, 64); break;
    case LOW_FOUNTAIN: case BURNS: begin_fountain(cloud, 32); break;
    case NARROW_FOUNTAIN: begin_narrow_fountain(cloud); break;
    case EVERY_WAY: {
        const s16 x = around_0(64), y = around_0(64), z = around_0(64);
        set_speed(cloud, x, y, z);
        set_course(cloud, SHORT);
        break;
    }
    case SPRINKLE: {
        const s16 x = around_0(64), y = from(0, 32), z = around_0(64);
        set_speed(cloud, x, y, z);
        set_course(cloud, {4, 7, 5});
        break;
    }
    case SPLASH: {
        const s16 x = around_0(64), y = up_to(0, 128), z = around_0(64);
        set_speed(cloud, x, y, z);
        set_course(cloud, {15, 10, 7});
        break;
    }
    case RISES_FASTER: begin_rising(cloud, speed); break;
    case HOPS: case DARK_HOPS: {
        if (kind == DARK_HOPS) seen_effect::blend.set(cloud, seen_effect::HALF_OF_EACH);
        const s16 x = around_0(32), y = up_to(0, 64), z = around_0(32);
        set_speed(cloud, x, y, z);
        set_course(cloud, {10, 6, 2});
        break;
    }
    case FLIPS_THROUGH:
        set_speed(cloud, 0, 0, 0);
        set_course(cloud, SHORT);
        break;
    case DARK_RING: begin_ring(cloud); break;
    case SINKS:
        set_speed(cloud, 0, 0, 0);
        set_course(cloud, {3, 14, 6});
        break;
    }
}

// Pictures 24 to 31 are fire: 16 steps each, and then again from the first
void show_next_flame(u32 cloud) {
    constexpr u32 FIRST_FLAME = 24, FLAMES = 8, STEPS_EACH = 16;
    u32 flame = (FIRST_FLAME + cloud_effect::age(cloud) / STEPS_EACH) & 0xFF;
    if (flame >= FIRST_FLAME + FLAMES) {
        flame = FIRST_FLAME;
        cloud_effect::age.set(cloud, 0);
    }
    seen_effect::look.set(cloud, (u8)flame);
}

}  // namespace

u32 make_cloud_at(u32 cloud, u32 at, u32 speed, const CloudLook& look) {
    if (!cloud) return 0;
    begin_any(cloud, at, seen_effect::ADDED, CLOUD_ROUTINES);
    seen_effect::size.set(cloud, (u16)look.size);
    seen_effect::colour.set(cloud, look.colour);
    seen_effect::turn.set(cloud, 0);
    seen_effect::look.set(cloud, look.picture);
    cloud_effect::age.set(cloud, 0);
    cloud_effect::kind.set(cloud, look.kind);
    cloud_effect::colour_loss.set(cloud, look.colour_loss);
    begin_kind(cloud, look.kind, speed);
    if (speed) write_vector(seen_effect::speed.at(cloud, 0), sum(vector_at(seen_effect::speed.at(cloud, 0)), vector_at(speed)));
    return cloud;
}

// ENG 80086228: makes a cloud.
// in: the effect, -> its place, -> a speed that is added to its own or 0, its kind; then its size, its picture, its
// colour, and how much of it is lost in each step once it fades. out: the effect
u32 make_cloud(CPU* c) {
    const CloudLook look = {c->r[7], (s16)stacked_argument(c, 0), (u8)stacked_argument(c, 1), stacked_argument(c, 2), stacked_argument(c, 3)};
    return make_cloud_at(c->r[4], c->r[5], c->r[6], look);
}

// ENG 80086B84: a step of a cloud.
// in: the cloud. out: 0 when it is over
u32 step_cloud(CPU* c) {
    constexpr u32 COLOUR = 0xFFFFFF;
    const u32 cloud = c->r[4], kind = cloud_effect::kind(cloud), age = cloud_effect::age(cloud);
    seen_effect::speed.set(cloud, 1, (s16)(seen_effect::speed(cloud, 1) + seen_effect::gravity(cloud)));
    write_vector(cloud, sum(vector_at(cloud), vector_at(seen_effect::speed.at(cloud, 0))));

    if (age > cloud_effect::lifetime(cloud)) return 0;
    if (age > cloud_effect::fades_from(cloud))
        seen_effect::colour.set(cloud, seen_effect::colour(cloud) - cloud_effect::colour_loss(cloud));
    if (kind == FLIPS_THROUGH) seen_effect::look.set(cloud, (u8)(seen_effect::look(cloud) + 1));
    if (kind == BURNS) show_next_flame(cloud);
    cloud_effect::age.set(cloud, (u16)(cloud_effect::age(cloud) + 1));
    seen_effect::colour.set(cloud, seen_effect::colour(cloud) & COLOUR);
    return 1;
}

}
