// undrawn.cpp - the renderer of the tests that run without a graphics card (TB_RENDERER=software): it keeps video memory as the game
// writes it, since the game reads some of it back, and draws nothing. Every picture it shows is black.
#include "game/console/psx.h"
#include <vector>

namespace {

struct Undrawn : Renderer {
    u16* const vram;
    std::vector<u32> black;

    explicit Undrawn(u16* video_memory) : vram(video_memory) {}

    u16& at(int x, int y) { return vram[(y & 511) * 1024 + (x & 1023)]; }

    void triangle(const Vertex*, int, const GpuDrawState&) override {}
    void rect(s32, s32, s32, s32, u8, u8, u8, u8, u8, int, const GpuDrawState&, bool, bool) override {}
    void line(const Vertex&, const Vertex&, int, const GpuDrawState&) override {}

    void fill(int x, int y, int w, int h, u32 color) override {
        const u16 pixel = (u16)((color & 0xFF) >> 3 | ((color >> 11) & 0x1F) << 5 | ((color >> 19) & 0x1F) << 10);
        for (int row = 0; row < h; row++)
            for (int column = 0; column < w; column++) at(x + column, y + row) = pixel;
    }

    void vram_write(int x, int y, int w, int h, const u16* data, const GpuDrawState& st) override {
        const u16 mask = st.set_mask ? 0x8000 : 0;
        for (int row = 0; row < h; row++)
            for (int column = 0; column < w; column++) {
                u16& pixel = at(x + column, y + row);
                if (!st.check_mask || !(pixel & 0x8000)) pixel = data[row * w + column] | mask;
            }
    }

    void vram_copy(int sx, int sy, int dx, int dy, int w, int h, const GpuDrawState& st) override {
        std::vector<u16> copy((size_t)w * h);
        for (int row = 0; row < h; row++)
            for (int column = 0; column < w; column++) copy[(size_t)row * w + column] = at(sx + column, sy + row);
        vram_write(dx, dy, w, h, copy.data(), st);
    }

    void vram_read(int, int, int, int) override {}

    void present(const DisplayInfo& d) override {
        black.assign((size_t)d.w * d.h, 0xFF000000u);
        platform_present_image(black.data(), d.w, d.h, d.w, d.enabled); // which also keeps the pace and reads the input
    }
};

} // namespace

Renderer* renderer_create_undrawn(u16* vram) { return new Undrawn(vram); }
