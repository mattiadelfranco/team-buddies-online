// scene_effects.cpp - the effects of a battle, from the game's records to the port's drawings (scene_effects.h).
//
// The game has two lists (effects.h). An effect is a picture that faces the camera: which of the port's drawings stands for it is
// told by its picture (seen_effect::look) and, for a few, by its kind. A small effect has a drawing for each kind and look.
// What the game leaves out because it is too near the camera is left out here too.
#include "scene_effects.h"
#include "effect_drawings.h"
#include "effects.h"
#include "hd_paint.h"
#include "marks.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace scene {
namespace {

using namespace effect_drawings;
using effect_shapes::TAU, effect_shapes::Watcher, effect_shapes::ease, effect_shapes::lin, effect_shapes::len, effect_shapes::unit;

constexpr float NEAREST = 500;                     // the game draws no effect nearer than that to the camera
constexpr float FULL_TURN = 4096;

V3 upwards(const shots::Vector& place) { return {(float)place.x, (float)-place.y, (float)place.z}; }   // up is more in the drawings
V3 place_at(u32 address) { return upwards(shots::vector_at(address)); }
Rgb colour_of(u32 word) { return {(float)(word & 255), (float)(word >> 8 & 255), (float)(word >> 16 & 255)}; }
float strongest(Rgb colour) { return std::max({colour.r, colour.g, colour.b}); }
float weakest(Rgb colour) { return std::min({colour.r, colour.g, colour.b}); }
int seed_of(u32 record) { return (int)(record >> 2 & 255) + 3; }   // a drawing's shape: another for each place in the list

// The pictures of the effects, by their numbers in the game (seen_effect::look)
enum Look : u8 {
    SMOKE_1 = 0, SMOKE_2 = 1, SOFT_LIGHT = 3, SPARK = 4, FIVE_POINTS = 5, POP = 6, TEAR = 9, SPRAY = 10,
    FIREBALL_FIRST = 24, FIREBALL_LAST = 31, LEAF = 32, FLAME_FIRST = 33, FLAME_LAST = 40, EARTH = 41, BONES = 42,
    RISES_FIRST = 71, BULLET_PICTURE = 73, RISES_LAST = 84, HEART_PICTURE = 85, BUDDY_BIT = 87, GROUND_BURST = 88, SHEEP_WOOL = 89, MEAT = 90
};

// ---------------------------------------------------------------- one view's effects
class Effects {
public:
    Effects(const Scene& scene, Drawing& drawing) : scene_(scene), drawing_(drawing), watcher_(scene.camera) {
        for (const Thing& thing : scene.things) kinds_[thing.at] = thing.kind;
    }
    void add_all() {
        for (const u32 effect : scene_.effects) if (!hd_over_has(effect)) add_effect(effect);
        for (const u32 effect : scene_.small_effects) add_small_effect(effect);
        add_what_is_round_units();
    }
private:
    // ---- the drawing of one effect, handed over with where it is
    template <class Draw> void add(u32 record, V3 middle, const Draw& draw, u32 first_part = 0) {
        Shapes shapes(watcher_);
        draw(shapes);
        for (Triangles& triangles : shapes.all)
            if (!triangles.corners.empty()) drawing_.see_through({record, first_part++}, {middle.x, -middle.y, middle.z}, std::move(triangles));
    }
    template <class Draw> void add_on_ground(u32 record, const Draw& draw) {
        Shapes shapes(watcher_);
        draw(shapes);
        constexpr u32 GROUND_PARTS = 64;           // numbers that no part in the air has
        u32 part = GROUND_PARTS;
        for (Triangles& triangles : shapes.all)
            if (!triangles.corners.empty()) drawing_.on_ground({record, part++}, std::move(triangles));
    }
    bool is_too_near(V3 place) const { return watcher_.ahead(place) < NEAREST; }
    bool is_seen(u32 thing) const { return kinds_.count(thing) != 0; }

    void add_effect(u32 effect);
    void add_flame_on(u32 effect, u32 whom);
    void add_with_its_picture(u32 effect, const Sprite& sprite);
    void add_smoke_of(u32 effect);
    void add_flash(u32 effect);
    void add_small_effect(u32 effect);
    void add_wave(u32 wave);
    void add_glow_at_edge(u32 glow);
    void add_bolt(u32 bolt);
    void add_what_is_round_units();

    const Scene& scene_;
    Drawing& drawing_;
    const Watcher watcher_;
    std::map<u32, ThingKind> kinds_;               // of the things in the view
    std::map<u32, u32> stars_of_;                  // of each stunned unit: -> one of the game's stars round its head
    std::set<u32> in_ice_;                         // units
};

// ---------------------------------------------------------------- the effects
Sprite sprite_of(u32 effect, const Watcher& watcher) {
    constexpr u8 AS_BRIGHT_BY_A_QUARTER = 3;       // that blend adds a quarter of the colour
    constexpr float FLAT_DOTS = 1.5f;              // the game's dots are wider than high: it draws less aside downwards
    Sprite sprite{};
    sprite.at = place_at(effect);
    sprite.size = (float)(s16)seen_effect::size(effect) / 2;
    sprite.turned = (float)(u16)seen_effect::turn(effect) * TAU / FULL_TURN;
    const u8 blend = seen_effect::blend(effect);
    sprite.colour = colour_of(seen_effect::colour(effect));
    if (blend == AS_BRIGHT_BY_A_QUARTER) sprite.colour = {sprite.colour.r / 4, sprite.colour.g / 4, sprite.colour.b / 4};
    const bool is_see_through = seen_effect::primitive(effect) & seen_effect::SEE_THROUGH;
    sprite.mix = !is_see_through ? Sprite::HIDES : blend == seen_effect::TAKEN_AWAY ? Sprite::TAKEN_AWAY : Sprite::ADDED;
    sprite.seed = seed_of(effect);
    const float right = seen_effect::drawn_aside(effect, 0), down = (float)seen_effect::drawn_aside(effect, 1) / FLAT_DOTS;
    if (right != 0 || down != 0) {
        const Watcher::Card card = watcher.card_at(sprite.at);
        sprite.at = sprite.at + card.right * right - card.up * down;
    }
    return sprite;
}

// What the pictures of things that rise from a pad or from who takes them show, from RISES_FIRST on; POWERS: not a thing of these
hd::Power risen(u8 look) {
    static const hd::Power WHAT[] = {hd::AMMO_CACHE, hd::BASE_REPAIR, hd::POWERS, hd::JET_PACK, hd::ROUND, hd::PUMPED_UP, hd::RANDOM, hd::ROCKET_BOOTS,
                                     hd::SHIELD, hd::POWERS, hd::TELEPORTER, hd::SUPER_VISION, hd::GUN_FRENZY, hd::AMMO};
    return look >= RISES_FIRST && look <= RISES_LAST ? WHAT[look - RISES_FIRST] : hd::POWERS;
}

V3 way_of(u32 the_shot) {                          // that it flies
    const V3 heading = upwards({shot::heading(the_shot, 0), shot::heading(the_shot, 1), shot::heading(the_shot, 2)});
    return len(heading) > 1 ? unit(heading) : V3{0, 1, 0};
}

void Effects::add_effect(u32 effect) {
    const V3 place = place_at(effect);
    if (is_too_near(place)) return;
    const u32 kind = seen_effect::routines(effect);
    const u8 look = seen_effect::look(effect);
    const bool goes_with_thing = kind == marks::GLOW && glow::whom(effect);
    if (kind == marks::STAR_ROUND_HEAD) { stars_of_[star::whom(effect)] = effect; return; }   // drawn once for each unit, not star by star
    if (kind == marks::STAR) { in_ice_.insert(star::whom(effect)); return; }
    if (look >= FLAME_FIRST && look <= FLAME_LAST) { add_flame_on(effect, goes_with_thing ? glow::whom(effect) : 0); return; }
    if (look == SMOKE_1 || look == SMOKE_2) { add_smoke_of(effect); return; }
    if (look == SPARK && kind == effects::FLASH_ROUTINES) { add_flash(effect); return; }

    const bool is_on_shot = goes_with_thing && kinds_.count(glow::whom(effect)) && kinds_[glow::whom(effect)] == KIND_SHOT;
    const V3 way = is_on_shot ? way_of(glow::whom(effect)) : V3{0, -1, 0};
    const float size = (float)(s16)seen_effect::size(effect);
    if (look == BULLET_PICTURE) {
        add(effect, place, [&](Shapes& shapes) {
            shapes.begin(Blend::PLAIN);
            effect_shapes::add_solid_along(shapes, hd::BULLET, place, size * .8f, way);
        });
        return;
    }
    if (look >= FIREBALL_FIRST && look <= FIREBALL_LAST) { add(effect, place, [&](Shapes& shapes) { add_fireball(shapes, place, way, size * .42f); }); return; }
    if (look == SOFT_LIGHT && is_on_shot) {
        constexpr u32 THROWN[] = {19, 42};         // the types of shot that are thrown and shine; of the others a ball of fire has its light already
        const u32 type = shot_type::number(shot::type(glow::whom(effect)));
        if (std::find(std::begin(THROWN), std::end(THROWN), type) == std::end(THROWN)) return;
    }

    const Sprite sprite = sprite_of(effect, watcher_);
    const auto draw_by = [&](void (*drawing)(Shapes&, const Sprite&)) { add(effect, sprite.at, [&](Shapes& shapes) { drawing(shapes, sprite); }); };
    const auto draw_figure = [&](Figure figure) { add(effect, sprite.at, [&](Shapes& shapes) { add_figure(shapes, sprite, figure); }); };
    switch (look) {
    case SOFT_LIGHT: draw_by(add_glow); return;
    case SPARK: draw_by(add_sparkle); return;
    case FIVE_POINTS: draw_by(add_scrap); return;
    case POP: draw_by(add_pop); return;
    case TEAR: draw_by(add_drop); return;
    case LEAF: draw_by(add_leaf); return;
    case SPRAY: draw_by(add_spray); return;
    case HEART_PICTURE: draw_by(add_heart); return;
    case BUDDY_BIT: draw_by(add_buddy_bit); return;
    case GROUND_BURST: draw_by(add_burst); return;
    case EARTH: draw_figure(GLOBE); return;        // all things a pad can build
    case BONES: draw_figure(SKELETON); return;     // of one struck by lightning
    case SHEEP_WOOL: draw_figure(WOOL); return;
    case MEAT: draw_figure(CHOP); return;
    default: break;
    }
    if (const hd::Power what = risen(look); what != hd::POWERS) add(effect, sprite.at, [&](Shapes& shapes) { add_risen(shapes, sprite, what); });
    else add_with_its_picture(effect, sprite);
}

// One the port has no drawing for keeps the picture it has in video memory, as the game lays it on (ENG 8008E858)
void Effects::add_with_its_picture(u32 effect, const Sprite& sprite) {
    const u32 PICTURES = ra(0x80049964u), PALETTES = ra(0x8004815Cu);
    constexpr u32 PAGE_WORDS = 64, PIXELS_A_WORD = 4, BLEND_AT = 5;   // the pictures of all effects have 16 colours
    const u32 its_picture = PICTURES + seen_effect::look(effect) * named_picture::SIZE;
    const u32 its_palette = PALETTES + (u32)named_picture::palette(its_picture) * palette::SIZE;
    const u32 left = (u32)named_picture::x(its_picture) % PAGE_WORDS * PIXELS_A_WORD, top = (u8)named_picture::y(its_picture);
    const u32 right = left + named_picture::wide(its_picture) * PIXELS_A_WORD - 1, bottom = top + named_picture::high(its_picture) - 1;
    const Watcher::Card card = watcher_.card_at(sprite.at, sprite.turned);
    const u32 colour = seen_effect::colour(effect);
    const auto corner = [&](float across, float up, u32 u, u32 v) {
        const V3 at = sprite.at + card.right * (across * sprite.size) + card.up * (up * sprite.size);
        return PicturedCorner{{at.x, -at.y, at.z}, {(u8)colour, (u8)(colour >> 8), (u8)(colour >> 16)}, (u8)u, (u8)v};
    };
    const PicturedCorner corners[4] = {corner(-1, 1, left, top), corner(1, 1, right, top), corner(-1, -1, left, bottom), corner(1, -1, right, bottom)};
    Pictured pictured;
    for (const u32 one : {0u, 1u, 2u, 1u, 3u, 2u}) pictured.corners.push_back(corners[one]);
    pictured.page = (u16)(named_picture::page(its_picture) | seen_effect::blend(effect) << BLEND_AT);
    pictured.palette = palette::number(its_palette);
    pictured.is_half_seen = seen_effect::primitive(effect) & seen_effect::SEE_THROUGH;
    drawing_.pictured({effect, 0}, {sprite.at.x, -sprite.at.y, sprite.at.z}, std::move(pictured));
}

// One of the flames of who burns, or of a thing on fire
void Effects::add_flame_on(u32 effect, u32 whom) {
    constexpr float PICTURES = FLAME_LAST - FLAME_FIRST + 1;
    constexpr u8 BRIGHT = 0x70;                    // the game's wide flames over a buddy's head are darker than that, and stay behind it: the face is seen
    Flame flame{};
    flame.at = place_at(effect);
    flame.size = (float)(s16)seen_effect::size(effect);
    flame.picture = (float)(seen_effect::look(effect) - FLAME_FIRST) / PICTURES;
    flame.lived = (float)glow::age(effect) / (float)std::max<s32>(1, glow::lasts(effect));
    flame.seed = (int)(effect >> 3 & 15);
    flame.is_before = true;
    if (whom) {
        const V3 middle = place_at(whom + thing::POSITION), to_eye = watcher_.eye - middle, aside = flame.at - middle;
        const auto kind = kinds_.find(whom);
        const bool is_buddy = kind != kinds_.end() && kind->second == KIND_UNIT && body::shape(whom + thing::BODY) == body::PILLAR;
        flame.is_before = ((seen_effect::colour(effect) & 255) >= BRIGHT || !is_buddy) && aside.x * to_eye.x + aside.z * to_eye.z > 0;
    }
    add(effect, flame.at, [&](Shapes& shapes) { add_flame(shapes, flame); });
}

void Effects::add_smoke_of(u32 effect) {
    const Rgb colour = colour_of(seen_effect::colour(effect));
    const float most = strongest(colour);
    Smoke smoke{};
    smoke.is_grown = seen_effect::routines(effect) == effects::CLOUD_ROUTINES;
    smoke.seed = seed_of(effect);
    if (seen_effect::blend(effect) == seen_effect::TAKEN_AWAY) smoke.of = Smoke::SOOT;
    else if (colour.r > 2 * colour.b) smoke.of = Smoke::FIRE;
    else if (most > 2 * weakest(colour)) { smoke.of = Smoke::GAS; smoke.hue = {colour.r / most, colour.g / most, colour.b / most}; }
    else smoke.of = Smoke::CLOUD;
    const bool is_soot = smoke.of == Smoke::SOOT;
    smoke.size = (float)(s16)seen_effect::size(effect) * (smoke.is_grown ? .7f : is_soot ? .60f : .36f);
    smoke.gone = 1 - std::min(1.f, most / (is_soot ? 80 : 128));   // it fades as its colour does
    const V3 place = place_at(effect);
    add(effect, place, [&](Shapes& shapes) { add_smoke(shapes, place, smoke); });
}

// ---------------------------------------------------------------- bolts
// What each look of a bolt is drawn as, and how many steps it takes to be gone
enum BoltDrawing { BEAM, FLAME_JET, STREAK };
const struct { BoltDrawing drawing; BeamOf of; float steps; bool is_jagged; float reaches_after; } BOLTS[effects::BOLT_LOOKS] = {   // reaches_after: so many steps it is on its way, 0 none
    {BEAM, LASER, 6, false, 0}, {BEAM, FREEZE, 20, false, 16}, {BEAM, LIGHTNING, 8, true, 0}, {BEAM, GREEN, 8, true, 0}, {FLAME_JET, LASER, 1, false, 0},
    {BEAM, FREEZE, 4, false, 0}, {STREAK, LASER, 5, false, 0}, {BEAM, PULSE, 8, true, 0}, {BEAM, FREEZE, 14, false, 6}};

V3 beginning_of(u32 bolt) { return place_at(small_effect::follows(bolt) ? small_effect::follows(bolt) : bolt); }

void Effects::add_bolt(u32 bolt) {
    const u32 look = small_effect::look(bolt), age = small_effect::age(bolt);
    if (look >= effects::BOLT_LOOKS || age == 0) return;
    const auto& how = BOLTS[look];
    Beam beam{};
    beam.from = beginning_of(bolt);
    beam.to = place_at(small_effect::end.at(bolt, 0));
    if (how.reaches_after > 0) beam.to = beam.from + (beam.to - beam.from) * std::min(1.f, (float)age / how.reaches_after);
    beam.width = (float)small_effect::size(bolt) * .4f;
    const float gone = (float)age / how.steps, late = std::max(0.f, gone - .5f);
    beam.bright = how.drawing == STREAK ? std::max(0.f, 1 - (float)(age - 1) / 6) : std::max(.15f, 1 - late * late * 4);
    if (how.is_jagged) beam.jagged = (int)(bolt >> 5 & 63) + (int)age * 7 + 1;   // other corners in each step
    add(bolt, (beam.from + beam.to) * .5f, [&](Shapes& shapes) {
        switch (how.drawing) {
        case FLAME_JET: add_flame_jet(shapes, beam.from, beam.to, beam.width); break;
        case STREAK: add_streak(shapes, beam); break;
        case BEAM: add_beam(shapes, how.of, beam); break;
        }
    });
}

// The flash before a weapon. Where a beam leaves, it is a light of the beam's colours
void Effects::add_flash(u32 effect) {
    constexpr float BESIDE = 300;
    constexpr float FULL_COLOUR = 0x60;
    Sprite sprite = sprite_of(effect, watcher_);
    sprite.at = place_at(effect);
    sprite.turned = 0;
    sprite.size *= .84f * std::min(1.f, strongest(colour_of(seen_effect::colour(effect))) / FULL_COLOUR);
    const auto leaves_here = [&](u32 one) {
        return small_effect::routines(one) == effects::BOLT_ROUTINES && small_effect::age(one) && small_effect::look(one) < effects::BOLT_LOOKS &&
               BOLTS[small_effect::look(one)].drawing == BEAM && len(beginning_of(one) - sprite.at) < BESIDE;
    };
    const auto beam = std::find_if(scene_.small_effects.begin(), scene_.small_effects.end(), leaves_here);
    add(effect, sprite.at, [&](Shapes& shapes) {
        if (beam == scene_.small_effects.end()) add_muzzle_flash(shapes, sprite);
        else add_beam_light(shapes, sprite.at, BOLTS[small_effect::look(*beam)].of, sprite.size);
    });
}

// ---------------------------------------------------------------- explosions and waves
// How each look of a burst is drawn. ball: how wide the ball in its middle is, of its size; heart: how much of that is
// filled; reach: how far its ring gets, of its size
const struct { bool explodes; WaveOf of; float steps, ball, heart, reach; } BURSTS[] = {
    {true, WHITE, 25, .5f, 1, 0}, {false, ELECTRIC, 14, .5f, 1, .68f}, {false, TELEPORT, 25, 1.25f, .4f, 1.88f}, {false, WHITE, 13, 0, 0, 0},
    {true, WHITE, 25, .5f, 1, 0}, {false, WHITE, 33, 1, .6f, 1}, {false, POISON, 16, .5f, 1, 0}, {false, COLD, 25, .65f, 1, 1.04f}};

// How far the ring of an explosion has got, which are the game's own radii (ENG 800889C4): a large one has a second wave that runs
// out to twice its size, or, of BURST_4, to 1.2 times it
Spread spread_of_explosion(u32 look, float size, float age, float gone) {
    constexpr float LARGE = 772;
    const float runs = std::max(0.f, age - 2);
    if (size < LARGE) return {size * lin(.18f, .68f, ease(gone * 1.25f)), size * .68f};
    if (look == effects::BURST_4) return {size * (100 + runs * 12) / 256 + std::max(0.f, 20 - age) * 16, size * 1.19f};
    return {size * (164 + runs * 16) / 256, size * 1.95f};
}
float ring_of_explosion_is_gone_at(u32 look, float size) { return size < 772 ? .75f : look == effects::BURST_4 ? .77f : .92f; }

void Effects::add_wave(u32 wave) {
    const u32 look = small_effect::look(wave);
    const V3 place = place_at(wave);
    if (look >= std::size(BURSTS) || is_too_near(place)) return;
    const auto& how = BURSTS[look];
    const float size = (float)small_effect::size(wave), counted = small_effect::age(wave);
    const float age = look == effects::FADING ? std::max(0.f, how.steps - counted) : counted, gone = std::min(1.f, (age + 1) / (how.steps + 1));
    const float ball = size * how.ball;
    const bool is_on_ground = place.y - effect_shapes::ground_under(place.x, place.z) < ball || look == effects::SHORT_3;   // one in the air leaves no mark there
    if (how.explodes) {
        const Spread spread = spread_of_explosion(look, size, age, gone);
        add(wave, place, [&](Shapes& shapes) { add_explosion(shapes, place, ball, gone); });
        if (is_on_ground) add_on_ground(wave, [&](Shapes& ground) { add_scorch(ground, place, ball, gone, spread, ring_of_explosion_is_gone_at(look, size)); });
        return;
    }
    // two have rings of a size of their own, so much wider each step
    const float farthest = size * how.reach;
    const Spread spread = look == effects::SHORT_3 ? Spread{(age + 1) * 192 + 200, 13 * 192 + 300}
                        : look == effects::SHORT_6 ? Spread{age * 48 + 170, 12 * 48 + 170} : Spread{farthest * lin(.185f, 1, ease(gone)), farthest};
    add(wave, place, [&](Shapes& shapes) { add_wave_ball(shapes, place, how.of, ball * how.heart, gone); });
    if (is_on_ground) add_on_ground(wave, [&](Shapes& ground) { add_wave_ring(ground, place, how.of, spread, gone); });
}

// ---------------------------------------------------------------- where something meets the edge of the map
// The game has one band there that grows and fades. The port's own maps show a thin ring in its place; the virtual ones, whose
// look stays the game's, and a glow that lies on the ground, show the band
void Effects::add_glow_at_edge(u32 glow) {
    const u32 IS_VIRTUAL = ra(0x8004D8DCu);        // u32: the map is one of those
    constexpr u32 COLOUR = 128, COLOUR_LOSS = 12;  // to begin with, and in a step
    const V3 place = place_at(glow);
    const u32 side = small_effect::look(glow), age = small_effect::age(glow);
    if (side > effects::FLAT || is_too_near(place)) return;
    const EdgePlane plane = (EdgePlane)side;
    const float size = small_effect::size(glow), inner = size * (float)age / 8;
    if (side != effects::FLAT && hd_back_on() && !hd_back_own()) {
        if (effects::began_beside_another(glow)) return;
        const float gone = std::min(1.f, (float)age * COLOUR_LOSS / COLOUR);
        add(glow, place, [&](Shapes& shapes) { add_edge_ring(shapes, place, plane, inner + size / 4, gone, hd_back_world() == HD_SNOW); });
        return;
    }
    const float left = (float)COLOUR - (float)(age * COLOUR_LOSS);
    LightBand band{inner, inner + size / 2, {left, left, left}, false};
    if (side != effects::FLAT) {
        if (mem_read32(IS_VIRTUAL)) band.colour = {left, 0, left};
        else band = {band.inner, band.outer, {0, 2 * left, 0}, true};
    }
    add(glow, place, [&](Shapes& shapes) { add_light_band(shapes, place, plane, band); });
}

void Effects::add_small_effect(u32 effect) {
    const u32 kind = small_effect::routines(effect);
    if (kind == effects::BURST_ROUTINES) add_wave(effect);
    else if (kind == effects::GLOW_ROUTINES) add_glow_at_edge(effect);
    else if (kind == effects::BOLT_ROUTINES) add_bolt(effect);
    else if (kind == effects::PIECE_ROUTINES) {
        const V3 speed = place_at(small_effect::speed.at(effect, 0));
        const Shard shard = {place_at(effect), speed, colour_of(small_effect::colour(effect)), small_effect::age(effect), small_effect::look(effect)};
        add(effect, shard.at, [&](Shapes& shapes) { add_shard(shapes, shard); });
    }
}

// ---------------------------------------------------------------- what the effects tell of a unit
void Effects::add_what_is_round_units() {
    enum Part : u32 { STARS = 1000, ICE = 1100 };  // of a unit: numbers that nothing else drawn of it has
    constexpr float BUDDY = 135, WIDE_ONE = 175;   // the size of a buddy's stars, and of those of an animal or a vehicle
    constexpr float WAKES_IN = 12;                 // steps: in its last ones the stars grow smaller
    constexpr float TALL = 3.75f;                  // the block of ice, of its size
    for (const auto& [unit, one_star] : stars_of_) {
        if (!is_seen(unit)) continue;
        const bool is_box = body::shape(unit + thing::BODY) == body::BOX;
        const V3 place = place_at(unit + thing::POSITION);
        Dizzy dizzy{place, is_box ? WIDE_ONE : BUDDY, 0, 0, std::clamp((float)unit::stunned_steps(unit) / WAKES_IN, .1f, 1.f)};
        dizzy.height = is_box ? place_at(one_star).y - place.y : 3.65f * dizzy.size;
        dizzy.radius = is_box ? (float)star::away(one_star) * .85f : 1.02f * dizzy.size;
        add(unit, place + V3{0, dizzy.height, 0}, [&](Shapes& shapes) { add_stars_round(shapes, dizzy); }, STARS);
    }
    for (const Thing& thing : scene_.things)       // those whose first spark has not come yet
        if (thing.kind == KIND_UNIT && unit::body_flags(thing.at) & unit::IN_ICE && thing::warmth(thing.at) < 0) in_ice_.insert(thing.at);
    for (const u32 unit : in_ice_) {
        if (!is_seen(unit)) continue;
        const u32 its_body = unit + thing::BODY;
        const V3 place = place_at(unit + thing::POSITION);
        float size = BUDDY, tall = 1;
        if (body::shape(its_body) == body::BOX) {
            size = std::max(1.f, (float)std::max(body::box_width(its_body), body::box_depth(its_body)) * .36f);
            tall = (float)body::box_height(its_body) * 1.1f / (TALL * size);
        }
        add(unit, place + V3{0, TALL / 2 * size * tall, 0}, [&](Shapes& shapes) { add_ice_block(shapes, place, size, tall); }, ICE);
    }
}

} // namespace

void add_effects(const Scene& scene, Drawing& drawing) { Effects(scene, drawing).add_all(); }

}
