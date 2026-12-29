// effects_steam.cpp - the rewrite, family OURS_EFFECTS: the lines of a level that steam rises from (steam_source), as the
// level's file has them: in each step two puffs from somewhere on the line, and a hiss in its middle.
#include "game/battle/camera/view_routines.h"
#include "game/battle/map/ground.h"
#include "game/battle/sounds/battle_sounds.h"
#include "effects.h"

namespace effects {
namespace {

constexpr u32 HISS = 27;
constexpr s32 LOUDNESS = 1400, LOUDNESS_WITH_MORE_VIEWS = 400;

constexpr s32 ONE = shots::ONE, QUARTER_TURN = 1024;
constexpr s32 RISE = -12;                          // up is negative

Vector middle_of(u32 source) {
    const Vector a = vector_at(steam_source::one_end.at(source, 0)), b = vector_at(steam_source::other_end.at(source, 0));
    return {(a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2};
}

// Somewhere on the line, as high as its first end
Vector any_place_on(u32 source) {
    const Vector a = vector_at(steam_source::one_end.at(source, 0)), b = vector_at(steam_source::other_end.at(source, 0));
    const s32 share = (s32)(seen_chance() & (ONE - 1));
    return {(a.x * share + b.x * (ONE - share)) >> 12, a.y, (a.z * share + b.z * (ONE - share)) >> 12};
}

void puff(u32 at, u32 speed_at, const Vector& speed, s32 size) {
    put_place(speed_at, speed);
    make_cloud_at(take_effect(), at, speed_at, {SINKS, size, 0, 0x606060, 0x0C0C0C});
}

}  // namespace

void give_off_steam(CPU* c, u32 source) {
    const StackRoom room(c, 2 * PLACE_BYTES);
    const u32 at = room.address(), speed_at = at + PLACE_BYTES;
    put_place(at, middle_of(source));
    if (!view_blocks::holds(at)) return;

    put_place(at, any_place_on(source));
    seen_chance();                                 // the game draws one for nothing here
    const s32 angle = (s32)(seen_chance() & (QUARTER_TURN - 1));
    const s32 aside = cosine(angle);               // the game takes the cosine for both ways, so they all drift along one line
    const Vector drifts = {steam_source::drift(source, 0) * aside >> 18, RISE - (sine(angle) >> 6), steam_source::drift(source, 1) * aside >> 18};
    puff(at, speed_at, drifts, 240);
    puff(at, speed_at, {0, RISE, 0}, 300);
}

void begin_hissing(CPU* c, u32 source) {
    const StackRoom room(c, PLACE_BYTES);
    put_place(room.address(), middle_of(source));
    const s32 loudness = mem_read16(VIEWS) >= 2 ? LOUDNESS_WITH_MORE_VIEWS : LOUDNESS;
    steam_source::sound.set(source, sounds::play(HISS, room.address(), loudness));
}

void stop_hissing(u32 source) { sounds::stop(steam_source::sound(source)); }

void read_source(CPU* c, u32 source, u32 line) {
    steam_source::one_end.set(source, 0, (s16)steam_in_file::one_x(line));
    steam_source::one_end.set(source, 2, (s16)steam_in_file::one_z(line));
    const s16 ground = (s16)terrain::height_at(steam_source::one_end(source, 0), steam_source::one_end(source, 2));
    steam_source::one_end.set(source, 1, ground);
    steam_source::other_end.set(source, 0, (s16)steam_in_file::other_x(line));
    steam_source::other_end.set(source, 1, ground);
    steam_source::other_end.set(source, 2, (s16)steam_in_file::other_z(line));
    const s32 angle = (s32)steam_in_file::drifts_to(line);
    steam_source::drift.set(source, 0, (s16)sine(angle));
    steam_source::drift.set(source, 1, (s16)cosine(angle));
    steam_source::word_20.set(source, steam_in_file::word_20(line));
    begin_hissing(c, source);
}

// ---- still called by their addresses (recomp/effects.inc)
u32  read_source(CPU* c) { const u32 source = c->r[4]; read_source(c, source, c->r[5]); return source; } // ENG 80083D5C
void step_source(CPU* c) { give_off_steam(c, c->r[4]); }                                                 // ENG 80083E58
void begin_steam_sound(CPU* c) { begin_hissing(c, c->r[4]); }                                            // ENG 80084130
void stop_steam_sound(CPU* c) { stop_hissing(c->r[4]); }                                                 // ENG 8008410C

}
