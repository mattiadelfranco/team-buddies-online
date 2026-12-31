// undrawn.cpp - the renderer of the tests that run without a graphics card (TB_RENDERER=software): it draws nothing, and every
// picture it shows is black.
#include "game/console/psx.h"
#include <vector>

namespace {

struct Undrawn : Renderer {
    std::vector<u32> black;

    void make_black(int, int, int, int) override {}
    void darken(int, int, int, int, u8, const GpuDrawState&) override {}
    void present(const DisplayInfo& d) override {
        black.assign((size_t)d.w * d.h, 0xFF000000u);
        platform_present_image(black.data(), d.w, d.h, d.w, d.enabled); // which also keeps the pace and reads the input
    }
};

} // namespace

Renderer* renderer_create_undrawn() { return new Undrawn; }
