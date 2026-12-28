// scene_check_effects.h - scene_check_effects.cpp: test harness, whether the scene (scene.h) has the effects that the game's own
// drawing of the same view writes
#pragma once
#include "game/hd/scene/scene.h"
#include <set>
#include <string>
#include <vector>

// The effects and small effects of which the game writes something in a view, by address. next_packet: where the next one goes
class EffectsWritten {
public:
    void begins(u32 record, u32 next_packet) { record_ = record; first_packet_ = next_packet; }
    void ends(u32 next_packet) {
        if (record_ && next_packet != first_packet_) all_.insert(record_);
        record_ = 0;
    }
    const std::set<u32>& all() const { return all_; }
private:
    std::set<u32> all_;
    u32 record_ = 0, first_packet_ = 0;          // the one being written, 0 none, and where its packets begin
};

struct EffectCompared {
    std::string what, text;                      // which kind of effect, and what tells it from others
    s32 place[3];                                // where its middle is
    bool is_in_scene, is_written;
};
std::vector<EffectCompared> compare_effects(const scene::Scene& scene, const EffectsWritten& written);
