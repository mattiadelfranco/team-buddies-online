// vector_art.h - small drawings (icons, plates, letters) painted at any size with smooth edges (vector_art.cpp)
#pragma once
#include "game/console/psx.h"
#include <string>
#include <vector>

struct VecPic { // premultiplied RGBA (r in the low byte)
    std::vector<u32> px;
    int w = 0, h = 0;
    void size(int nw, int nh) { w = nw < 0 ? 0 : nw; h = nh < 0 ? 0 : nh; px.assign((size_t)w * h, 0); }
};
struct VecAt { float x = 0, y = 0, k = 1, turn = 0; }; // where the drawing's origin goes, its scale, a turn (degrees)
struct VecClip { float y0 = -1e9f, y1 = 1e9f; };       // only these rows, in pixels

const u32 VEC_NONE = 0xFFFFFFFFu; // no fill or no line; else 0xRRGGBB
// an SVG path (M L H V A C Q Z, both cases), filled (even-odd: holes) and outlined by a line of `width` drawing units
void vec_path(VecPic& p, const char* d, const VecAt& at, u32 fill, u32 line = VEC_NONE, float width = 0, float alpha = 1,
              const VecClip& clip = {});
void vec_rect(VecPic& p, float x, float y, float w, float h, float r, u32 fill, float alpha = 1);
void vec_circle(VecPic& p, float x, float y, float r, u32 fill, u32 line = VEC_NONE, float width = 0, float alpha = 1);
// a line of Latin-1 text, its baseline's left end at x, y, `size` pixels an em, over an outline `rim` pixels wide
float vec_text_width(const std::string& s, float size);
void vec_text(VecPic& p, const std::string& s, float x, float y, float size, float rim, u32 colour = 0xFFFFFF, u32 rim_colour = 0x0D0D0E);
// one letter, its baseline's middle at `at`, at.k pixels an em, turned; not kept
void vec_letter(VecPic& p, char c, const VecAt& at, u32 fill, u32 line = VEC_NONE, float width = 0);
void vec_image(VecPic& p, const u32* src, int sw, int sh, float x, float y, float w, float h, bool dim = false); // smooth scaling
void vec_paste(VecPic& p, const VecPic& src, int x, int y);
