// hd_sheet.cpp - drawing over the whole window in units, and what the menus and the loading screen both show
#include "hd_sheet.h"
#include <algorithm>

void Sheet::text(const std::string& s, float x, float y, float size, float room, u32 colour, float rim) {
    const float w = vec_text_width(s, size);
    if (w > room && w > 0) size *= room / w;
    vec_text(p, s, X(x - vec_text_width(s, size) / 2), (y + 0.355f * size) * u, size * u, size * u * rim, colour, INK);
}

void Sheet::words(const std::string& s, float x, float y, float size, float room, u32 colour) {
    const auto v = lines_of(s);
    float z = size;
    for (const auto& l : v) z = std::min(z, size * room / std::max(1.f, vec_text_width(l, size)));
    for (size_t i = 0; i < v.size(); i++) text(v[i], x, y + ((float)i - (v.size() - 1) * 0.5f) * z * 0.98f, z, room, colour);
}

void Sheet::plate(float x, float y, float w, float h, float r, HdPlate k, float alpha) {
    hd_plate(p, X(x), y * u, w * u, h * u, r * u, u, k, alpha);
}

void Sheet::path(const char* d, float x, float y, float k, u32 fill, u32 line, float width) {
    vec_path(p, d, {X(x), y * u, k * u}, fill, line, width);
}

std::vector<std::string> lines_of(const std::string& s) {
    std::vector<std::string> v;
    size_t a = 0;
    for (size_t b; (b = s.find('\n', a)) != std::string::npos; a = b + 1) v.push_back(s.substr(a, b - a));
    v.push_back(s.substr(a));
    return v;
}

void tree(Sheet& s, float x, float y, float k) { // 100 x 170
    s.path("M40 100H60L64 168H36Z", x, y, k, 0x7A3A24);
    s.path("M30 4H70L96 34V84L66 116H34L4 84V34Z", x, y, k, 0x0A9A3C);
    vec_path(s.p, "M70 6.5L93 35V83L66 113.5Z", {s.X(x), y * s.u, k * s.u}, 0x08702E);
}

// a crate of the stack, seen from a corner: (gx, gy) on the floor, gz up; `z` the side of one
void stack(Sheet& s, float cx, float cy, float z, int nx, int ny, int nz) {
    const float ax = 0.87f * z, ay = 0.42f * z;
    const float ox = cx - (nx - ny) * ax / 2, oy = cy + nz * z / 2 - (nx + ny) * ay / 2;
    for (int gz = 0; gz < nz; gz++)
        for (int gy = 0; gy < ny; gy++)
            for (int gx = 0; gx < nx; gx++) {
                const float x = ox + (gx - gy) * ax, y = oy + (gx + gy) * ay - gz * z, k = z / 100;
                s.path("M0 -100L87 -58L0 -16L-87 -58Z", x, y, k, 0xDC3A2C, INK, 7);
                s.path("M0 -16L87 -58V42L0 84Z", x, y, k, 0xA8221C, INK, 7);
                s.path("M0 -16L-87 -58V42L0 84Z", x, y, k, 0xCE2C22, INK, 7);
                s.path("M0 -78L46 -57L0 -36L-46 -57Z", x, y, k, 0xFFD03A, INK, 5);
                s.path("M20 2L67 -21V33L20 56Z", x, y, k, 0xC29414, INK, 5);
                s.path("M-20 2L-67 -21V33L-20 56Z", x, y, k, 0xEEBA1E, INK, 5);
            }
}
