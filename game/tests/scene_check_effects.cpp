// scene_check_effects.cpp - see scene_check_effects.h
#include "scene_check_effects.h"
#include "game/battle/effects/effects.h"
#include "game/battle/effects/marks.h"
#include "game/battle/weapons/shots.h"

namespace {

EffectCompared of_effect(u32 effect, const char* what, u32 routines, u32 look) {
    char text[80];
    snprintf(text, sizeof text, "%08X, routines %08X, look %u", effect, routines, look);
    const shots::Vector at = shots::vector_at(effect);
    return {what, text, {at.x, at.y, at.z}, false, false};
}

} // namespace

std::vector<EffectCompared> compare_effects(const scene::Scene& scene, const EffectsWritten& written) {
    std::set<u32> left = written.all();
    std::vector<EffectCompared> compared;
    const auto add_of_scene = [&](EffectCompared one, u32 effect) {
        one.is_in_scene = true;
        one.is_written = left.erase(effect) != 0;
        compared.push_back(one);
    };
    for (const u32 one : scene.effects) add_of_scene(of_effect(one, "effect", seen_effect::routines(one), seen_effect::look(one)), one);
    for (const u32 one : scene.small_effects)
        add_of_scene(of_effect(one, "small effect", small_effect::routines(one), small_effect::look(one)), one);
    for (const u32 one : left) {                 // which of the two lists it is in is not known: both kinds begin with their place
        EffectCompared missing = of_effect(one, "effect of either kind", 0, 0);
        missing.is_written = true;
        compared.push_back(missing);
    }
    return compared;
}
