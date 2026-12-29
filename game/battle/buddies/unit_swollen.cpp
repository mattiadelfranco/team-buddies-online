// unit_swollen.cpp - the rewrite's units family: a unit that was pumped up, while the air goes out of it again.
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/maths/random_numbers.h"
#include "game/battle/memory/stack_room.h"
#include "units.h"
#include <algorithm>

namespace {

const u32 ROUTINE_HEIGHT_UNDER = ra(0x800A91BCu);    // (-> a place) -> the ground's height there
const u32 ROUTINE_BODY_SIZE = ra(0x8007EBD0u);       // (a body, its three sides): of a box

constexpr u32 WHOLE = 4096;                          // of unit::swollen: as much again
constexpr u32 AIR_LOST_IN_A_STEP = 25;
constexpr s32 HOVERS_AT = 768;                       // how far over the ground
constexpr s32 DRIFT = 75;                            // how hard the air moves it about, in 1024ths or 256ths
constexpr s32 FAST_SQUARED = 100;                    // of its speed in 64ths

s32 larger(s32 size, u32 swollen) { return (s32)((swollen + WHOLE) * (u32)size) >> 12; }

// Its body is as much larger as it is itself. A pillar begins to grow in height only when it is twice as wide, and then
// half as fast
void swell_pillar(u32 body, u32 type, u32 swollen) {
    const u16 radius = (u16)larger(unit_type::body_size(type, 0), swollen);
    body::radius.set(body, radius);
    body::radius_squared.set(body, (u32)radius * radius);
    const s32 height = unit_type::body_size(type, 1);
    body::pillar_height.set(body, (u16)(swollen > WHOLE ? larger(height, swollen / 2 - WHOLE / 2) : height));
}

void swell_box(CPU* c, u32 body, u32 type, u32 swollen) {
    const StackRoom room(c, position::SIZE);
    const u32 sides = room.address();
    position::x.set(sides, (s16)larger(unit_type::body_size(type, 0), swollen));
    position::y.set(sides, (s16)larger(unit_type::body_size(type, 1), swollen));
    position::z.set(sides, (s16)body::radius(body));   // of a box that is how deep it is, and it stays so
    call_game(c, ROUTINE_BODY_SIZE, body, sides);
}

void push_it(u32 buddy, Flat push) {
    unit::thrown_x.set(buddy, (u16)(unit::thrown_x(buddy) + push.x));
    unit::thrown_z.set(buddy, (u16)(unit::thrown_z(buddy) + push.z));
}

// An angle near the one it moves at, up to half of `spread` to each side
u32 angle_about(u32 buddy, u32 spread) {
    const u32 chance = maths::random_number();
    const u32 moves_at = maths::angle_of(unit::speed_x(buddy), unit::speed_z(buddy));
    return chance % spread + moves_at - spread / 2;
}

// It drifts: slowed down when it is fast, moved on when it is slow, anywhere when it is at rest
void drift(u32 buddy) {
    const s32 along_x = unit::speed_x(buddy) >> 6, along_z = unit::speed_z(buddy) >> 6;
    if (along_x * along_x + along_z * along_z > FAST_SQUARED) {
        const Flat way = direction_at(angle_about(buddy, 1024));
        push_it(buddy, {-(way.x * DRIFT >> 10), -(way.z * DRIFT >> 10)});
        return;
    }
    const bool at_rest = !unit::speed_x(buddy) && !unit::speed_z(buddy);
    const Flat way = direction_at(at_rest ? maths::random_number() : angle_about(buddy, 512));
    push_it(buddy, {way.x * DRIFT >> 8, way.z * DRIFT >> 8});
}

// It has no ground under its feet, and is drawn to a certain height over it
void hover(CPU* c, u32 buddy) {
    const s32 ground = (s32)call_game(c, ROUTINE_HEIGHT_UNDER, buddy + unit::POSITION);
    unit::body_flags.set(buddy, (unit::body_flags(buddy) & ~unit::ON_THING) | unit::IN_AIR | unit::JUMPED | unit::KNOCKED_OFF);
    const s32 too_low = (s16)(unit::y(buddy) - ground + HOVERS_AT);
    unit::thrown_y.set(buddy, (u16)(unit::thrown_y(buddy) - (too_low * 15 >> 4)));
}

}  // namespace

// One step of a unit that is swollen. Whom another unit holds loses no air
void unit_swollen_step(CPU* c, u32 buddy) {
    const u32 body = buddy + unit::BODY, type = unit::type(buddy), swollen = unit::swollen(buddy);
    if (body::shape(body) == body::PILLAR) swell_pillar(body, type, swollen);
    if (body::shape(body) == body::BOX) swell_box(c, body, type, swollen);
    if (unit::state_flags(buddy) & unit::CAUGHT) return;
    const u32 left = swollen > AIR_LOST_IN_A_STEP ? swollen - AIR_LOST_IN_A_STEP : 0;
    unit::swollen.set(buddy, (u16)left);
    if (!left) {
        unit::body_flags.set(buddy, unit::body_flags(buddy) & ~unit::KNOCKED_OFF);
        return;
    }
    unit::push.set(buddy, 0);
    hover(c, buddy);
    drift(buddy);
}

// ---------------------------------------------------------------- still called by their addresses
void unit_swollen_step(CPU* c) { unit_swollen_step(c, c->r[4]); }   // ENG 800552BC
