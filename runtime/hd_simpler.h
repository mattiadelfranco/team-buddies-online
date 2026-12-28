// hd_simpler.h - simpler versions of a model with a picture on it, to be drawn when it is seen small.
//
// They have fewer triangles between the model's own points: no point is moved or made, so on the graphics card a version is only
// a list of corners more. Each says how far it is off the model; whoever draws it takes the simplest one that shows no difference.
#pragma once
#include "hd_kept.h"

struct HdSimpler {
    std::vector<u32> corners;          // three for each triangle: numbers of places in the list of corners it was made from
    float off = 0;                     // how far its surface, or the picture on it, lies from the model's about at most, in the model's units
};

// Of the faces of `solid` (hd_textured.h), each version with about half the triangles of the one before; the first is already a
// simpler one. Takes a second for some 200,000 triangles: for a thread of its own. Reads nothing but what it is given.
std::vector<HdSimpler> hd_simpler_versions(const std::vector<HdBodyPoint>& points, const std::vector<u32>& corners);
