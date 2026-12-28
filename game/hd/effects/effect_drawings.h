// effect_drawings.h - how each of the port's effects looks: smoke, fire, light, sparks, waves, beams, pieces that fly. Each takes
// where it is, how large, and how far its life is, and adds its shapes (effect_shapes.h). What an effect of the battle is drawn
// as is told in scene_effects.cpp.
//
// Files: effect_drawings_clouds.cpp (smoke, explosions, waves, jets), effect_drawings_sprites.cpp (what faces the camera, stars
// and ice round a unit), effect_drawings_units.cpp (the other lights round a unit).
#pragma once
#include "effect_shapes.h"

namespace effect_drawings {

using effect_shapes::Rgb, effect_shapes::Shapes, effect_shapes::V3;

// The clock of what moves by itself, a flame or a light that runs: the picture's own, in vblanks
float share_of_time(u32 vblanks);                  // 0 to 1 again and again, once in so many

// ---------------------------------------------------------------- smoke, explosions, waves
struct Smoke {
    enum Of { CLOUD, SOOT, FIRE, GAS };            // SOOT darkens what is behind it: a damaged vehicle's
    Of of;
    Rgb hue;                                       // of GAS, its strongest part 1
    float size, gone;                              // gone: 0 as it begins, 1 when nothing is left
    bool is_grown;                                 // it has its size from the start
    int seed;                                      // its shape, the same as long as it lives
};
void add_smoke(Shapes& shapes, V3 at, const Smoke& smoke);

void add_explosion(Shapes& shapes, V3 at, float size, float gone);
// Of an explosion or a wave, on the ground. ring: how far its thin ring has got; farthest: how far it gets
struct Spread { float ring, farthest; };
void add_scorch(Shapes& ground, V3 at, float size, float gone, const Spread& spread, float ring_gone_at);

enum WaveOf { ELECTRIC, TELEPORT, POISON, COLD, WHITE };
void add_wave_ball(Shapes& shapes, V3 at, WaveOf of, float size, float gone);
void add_wave_ring(Shapes& ground, V3 at, WaveOf of, const Spread& spread, float gone);

// ---- lines
enum BeamOf { LASER, FREEZE, LIGHTNING, GREEN, PULSE };
struct Beam { V3 from, to; float width, bright; int jagged; };   // jagged: 0 straight, else the seed of its corners
void add_beam(Shapes& shapes, BeamOf of, const Beam& beam);
void add_streak(Shapes& shapes, const Beam& beam); // where a ninja's hands went
void add_flame_jet(Shapes& shapes, V3 from, V3 to, float width);
void add_beam_light(Shapes& shapes, V3 at, BeamOf of, float size);   // where a beam leaves

void add_fireball(Shapes& shapes, V3 at, V3 way, float size);

// ---- pieces
struct Shard { V3 at, speed; Rgb colour; u32 steps, chance; };   // of what blew up, with a trail that cools
void add_shard(Shapes& shapes, const Shard& shard);

// ---- on the map's edge, whose plane goes along x or along z
enum EdgePlane : u32 { ALONG_X = 0, ALONG_Z = 1, FLAT = 2 };
void add_edge_ring(Shapes& shapes, V3 at, EdgePlane plane, float radius, float gone, bool on_snow);
struct LightBand { float inner, outer; Rgb colour; bool takes_away; };
void add_light_band(Shapes& shapes, V3 at, EdgePlane plane, const LightBand& band);

// ---------------------------------------------------------------- what faces the camera
struct Sprite {
    enum Mix { HIDES, ADDED, TAKEN_AWAY };
    V3 at;
    float size;                                    // half as wide as its picture
    float turned;                                  // the other way round from a clock
    Rgb colour;                                    // as the game has it: 128 is full
    Mix mix;
    int seed;
};
void add_glow(Shapes& shapes, const Sprite& sprite);
void add_sparkle(Shapes& shapes, const Sprite& sprite);
void add_scrap(Shapes& shapes, const Sprite& sprite);       // a star of five points
void add_leaf(Shapes& shapes, const Sprite& sprite);       // of a tree that was hit
void add_drop(Shapes& shapes, const Sprite& sprite);
void add_spray(Shapes& shapes, const Sprite& sprite);
void add_heart(Shapes& shapes, const Sprite& sprite);
void add_pop(Shapes& shapes, const Sprite& sprite);
void add_burst(Shapes& shapes, const Sprite& sprite);       // light and dust thrown up from the ground
void add_buddy_bit(Shapes& shapes, const Sprite& sprite);
void add_risen(Shapes& shapes, const Sprite& sprite, hd::Power what);   // what was taken goes up
enum Figure { SKELETON, WOOL, CHOP, GLOBE };
void add_figure(Shapes& shapes, const Sprite& sprite, Figure figure);
void add_muzzle_flash(Shapes& shapes, const Sprite& sprite);

// A flame on what burns: its foot stays and its tip sways. picture: 0 to 1 through the game's eight, lived: of its life;
// is_before: before the body it is on, where it lets more of that through
struct Flame { V3 at; float size, picture, lived; int seed; bool is_before; };
void add_flame(Shapes& shapes, const Flame& flame);

// ---------------------------------------------------------------- round a unit
struct Dizzy { V3 at; float size, height, radius, share; };   // share: how large its stars are, less as it wakes
void add_stars_round(Shapes& shapes, const Dizzy& dizzy);
void add_ice_block(Shapes& shapes, V3 at, float size, float tall);
struct Shield { V3 at; float size; bool is_hit; };  // at: its foot, in the middle
void add_shield(Shapes& shapes, const Shield& shield);
void add_shield_foot(Shapes& ground, const Shield& shield);
void add_rays(Shapes& shapes, V3 at, float size, Rgb colour);   // colour: as Sprite has it
struct LightRing { V3 at, one_way, other_way; Rgb colour; };    // the ways from its middle to its edge, a quarter of a turn apart
void add_ring_of_light(Shapes& shapes, const LightRing& ring);

} // namespace effect_drawings
