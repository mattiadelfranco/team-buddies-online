// scene_check_packets.h - scene_check_packets.cpp: test harness, whether what the port draws of a thing (scene_model.h) has
// the faces that the game's own drawing writes of it: where their corners are seen, and with which picture and palette
#pragma once
#include "game/hd/scene/scene_camera.h"
#include "game/hd/scene/scene_model.h"
#include <string>

struct FacesCompared {
    u32 alike = 0;
    std::vector<std::string> missing;          // those of the game that are none of the port's
};
FacesCompared compare_packets(u32 first_packet, u32 end_of_packets, const std::vector<scene::PlacedMesh>& meshes, const SceneCamera& camera);
