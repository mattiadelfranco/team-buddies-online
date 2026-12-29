// thing_measures.cpp - see thing_measures.h
#include "thing_measures.h"
#include "disc_image.h"

namespace converter {
namespace {

using measures::Bytes, measures::Part;

// The colours that a crate pad's squares take from their team. The port draws the pads without them, but a level's own picture for one
// has its name from the colours it takes the place of (game/renderer/texpack.h)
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
        return measures::with_parts_changed(entry, measure);
    } catch (const measures::NotAsExpected& error) {
        throw DiscError(error.what());
    }
}

} // namespace converter
