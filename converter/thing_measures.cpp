// thing_measures.cpp - see thing_measures.h
#include "thing_measures.h"
#include "disc_image.h"
#include <algorithm>

namespace converter {
namespace {

using measures::Bytes, measures::Part;

// The colours of a crate pad's squares. They are part of the ground, which is still drawn from the disc's pictures
constexpr char COLOURS_OF_PADS[] = "PADCLUTS.TIM";

void forget(const measures::Shape&) {}                           // the port has a drawing for each

void measure(Part& part) {
    if (part.ends_with(".LOD")) part.bytes = measures::of_model(part.bytes, forget);
    if (part.ends_with(COLOURS_OF_PADS)) return;
    if (part.ends_with(".TIM") || part.ends_with(".ICO")) part.bytes = measures::of_picture(part.bytes);
}

} // namespace

Bytes measures_of_model(const Bytes& entry) {
    try {
        return measures::of_model(entry, forget);
    } catch (const measures::NotAsExpected& error) {
        throw DiscError(error.what());
    }
}

Bytes with_measures(const Bytes& entry) {
    if (!measures::is_bind(entry)) return entry;
    try {
        std::vector<Part> parts = measures::parts_of(entry);
        // A level has its things in files of several, and beside those the picture of its ground, which is still drawn from
        const bool is_level = std::any_of(parts.begin(), parts.end(), [](const Part& part) { return measures::is_bind(part.bytes); });
        if (!is_level) return measures::with_parts_changed(entry, measure);
        for (Part& part : parts)
            if (measures::is_bind(part.bytes)) part.bytes = measures::with_parts_changed(part.bytes, measure);
        return measures::together(parts);
    } catch (const measures::NotAsExpected& error) {
        throw DiscError(error.what());
    }
}

} // namespace converter
