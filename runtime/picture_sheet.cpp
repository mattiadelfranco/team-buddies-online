// picture_sheet.cpp - paints several pictures side by side on one sheet (picture_sheet.h)
#include "picture_sheet.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace {

constexpr int LARGEST_SHEET = 4096;            // dots a side
// Around each painting its edge goes on for so many dots, so that nothing of its neighbour comes in where the sheet is seen small
constexpr int MARGIN = 8;
constexpr int ROWS_OF_DOT = 4;                 // a dot on the edge of a shape is covered as much as the shape has of so many lines across it

struct Colour { float r = 0, g = 0, b = 0; };
Colour between(Colour a, Colour b, float share) { return {a.r + (b.r - a.r) * share, a.g + (b.g - a.g) * share, a.b + (b.b - a.b) * share}; }

// A painting while it is being painted: colours already times how much is covered
struct Wet {
    struct Dot { float r = 0, g = 0, b = 0, covered = 0; };
    int w, h;
    std::vector<Dot> dots;
    Wet(int width, int height) : w(width), h(height), dots((size_t)width * height) {}
};

// What a shape has of one line across the painting
struct Stretch {
    float from = 1e9f, to = -1e9f;
    Colour first, last;
    void reach(float x, Colour colour) {
        if (x < from) { from = x; first = colour; }
        if (x > to) { to = x; last = colour; }
    }
};
Stretch stretch_at(const std::vector<HdPoint>& shape, float y) {
    Stretch stretch;
    for (size_t i = 0; i < shape.size(); i++) {
        const HdPoint &a = shape[i], &b = shape[(i + 1) % shape.size()];
        if ((a.z <= y) == (b.z <= y)) continue;
        const float share = (y - a.z) / (b.z - a.z);
        stretch.reach(a.x + (b.x - a.x) * share, between({(float)a.r, (float)a.g, (float)a.b}, {(float)b.r, (float)b.g, (float)b.b}, share));
    }
    return stretch;
}

// shape: its corners in dots of the painting
void paint_shape(const std::vector<HdPoint>& shape, Wet& wet) {
    float top = 1e9f, bottom = -1e9f;
    for (const HdPoint& corner : shape) {
        top = std::min(top, corner.z);
        bottom = std::max(bottom, corner.z);
    }
    static std::vector<Wet::Dot> row;          // kept for its memory only
    row.assign((size_t)wet.w, {});
    for (int y = std::max(0, (int)std::floor(top)); y < std::min(wet.h, (int)std::ceil(bottom)); y++) {
        int first = wet.w, end = 0;
        for (int line = 0; line < ROWS_OF_DOT; line++) {
            const Stretch stretch = stretch_at(shape, (float)y + ((float)line + 0.5f) / ROWS_OF_DOT);
            const float from = std::max(stretch.from, 0.f), to = std::min(stretch.to, (float)wet.w);
            if (from >= to) continue;
            const float long_ = std::max(stretch.to - stretch.from, 1e-6f);
            for (int x = (int)from; x < std::min((int)std::ceil(to), wet.w); x++) {
                const float covered = (std::min(to, (float)x + 1) - std::max(from, (float)x)) / ROWS_OF_DOT;
                const Colour colour = between(stretch.first, stretch.last, std::clamp(((float)x + 0.5f - stretch.from) / long_, 0.f, 1.f));
                Wet::Dot& dot = row[(size_t)x];
                dot = {dot.r + colour.r * covered, dot.g + colour.g * covered, dot.b + colour.b * covered, dot.covered + covered};
            }
            first = std::min(first, (int)from);
            end = std::max(end, std::min((int)std::ceil(to), wet.w));
        }
        for (int x = first; x < end; x++) {
            Wet::Dot& over = row[(size_t)x];
            Wet::Dot& dot = wet.dots[(size_t)y * wet.w + x];
            const float left = 1 - std::min(over.covered, 1.f);
            dot = {dot.r * left + over.r, dot.g * left + over.g, dot.b * left + over.b, dot.covered * left + over.covered};
            over = {};
        }
    }
}

u32 dried(const Wet::Dot& dot) {
    if (dot.covered < 0.004f) return 0;
    const auto whole = [&](float colour) { return (u32)std::clamp(colour / dot.covered + 0.5f, 0.f, 255.f); };
    return whole(dot.r) | whole(dot.g) << 8 | whole(dot.b) << 16 | (u32)std::clamp(dot.covered * 255 + 0.5f, 0.f, 255.f) << 24;
}

} // namespace

u32 PictureSheet::add(Painting painting, float dots_per_unit) {
    cells_.push_back({std::move(painting), dots_per_unit});
    return (u32)cells_.size() - 1;
}

// In rows, the highest first. False: the sheet would be too large
bool PictureSheet::arrange(float scale) {
    double area = 0;
    int widest = 0;
    for (Cell& cell : cells_) {
        const auto dots = [&](float units) { return std::max(1, (int)std::ceil(units * cell.dots_per_unit * scale)); };
        cell.w = dots(cell.painting.width);
        cell.h = dots(cell.painting.height);
        widest = std::max(widest, cell.w + 2 * MARGIN);
        area += (double)(cell.w + 2 * MARGIN) * (cell.h + 2 * MARGIN);
    }
    width_ = std::max(widest, (int)std::ceil(std::sqrt(area)));
    std::vector<u32> highest_first(cells_.size());
    std::iota(highest_first.begin(), highest_first.end(), 0);
    std::stable_sort(highest_first.begin(), highest_first.end(), [&](u32 a, u32 b) { return cells_[a].h > cells_[b].h; });
    int x = 0, row = 0;
    height_ = 0;
    for (const u32 number : highest_first) {
        Cell& cell = cells_[number];
        if (x + cell.w + 2 * MARGIN > width_) {
            x = 0;
            row = height_;
        }
        cell.x = x + MARGIN;
        cell.y = row + MARGIN;
        x += cell.w + 2 * MARGIN;
        height_ = std::max(height_, row + cell.h + 2 * MARGIN);
    }
    return width_ <= LARGEST_SHEET && height_ <= LARGEST_SHEET;
}

void PictureSheet::paint_shapes(const Cell& cell, HdPicture& sheet) const {
    const Painting& painting = cell.painting;
    const float across = (float)cell.w / painting.width, down = (float)cell.h / painting.height;
    Wet wet(cell.w, cell.h);
    PaintedShape in_dots;
    for (const PaintedShape& shape : painting.shapes) {
        in_dots = shape;
        for (HdPoint& corner : in_dots) {
            corner.x = (corner.x - painting.left) * across;
            corner.z = (corner.z - painting.top) * down;
        }
        paint_shape(in_dots, wet);
    }
    for (int y = 0; y < cell.h; y++)
        for (int x = 0; x < cell.w; x++) sheet.rgba[(size_t)(cell.y + y) * sheet.w + cell.x + x] = dried(wet.dots[(size_t)y * cell.w + x]);
}

void PictureSheet::paint_dots(const Cell& cell, HdPicture& sheet) const {
    const HdPicture& from = *cell.painting.dots;
    for (int y = 0; y < cell.h; y++)
        for (int x = 0; x < cell.w; x++) sheet.rgba[(size_t)(cell.y + y) * sheet.w + cell.x + x] = from.rgba[(size_t)(y * from.h / cell.h) * from.w + x * from.w / cell.w];
}

void PictureSheet::widen_edges(const Cell& cell, HdPicture& sheet) const {
    for (int y = -MARGIN; y < cell.h + MARGIN; y++) for (int x = -MARGIN; x < cell.w + MARGIN; x++) {
        const int inside_x = std::clamp(x, 0, cell.w - 1), inside_y = std::clamp(y, 0, cell.h - 1);
        if (inside_x == x && inside_y == y) continue;
        sheet.rgba[(size_t)(cell.y + y) * sheet.w + cell.x + x] = sheet.rgba[(size_t)(cell.y + inside_y) * sheet.w + cell.x + inside_x];
    }
}

std::shared_ptr<HdPicture> PictureSheet::paint() {
    constexpr float SMALLER = 0.8f;
    for (float scale = 1; !arrange(scale); scale *= SMALLER) {}
    auto sheet = std::make_shared<HdPicture>();
    sheet->w = width_;
    sheet->h = height_;
    sheet->rgba.assign((size_t)width_ * height_, 0);
    for (const Cell& cell : cells_) {
        if (cell.painting.dots) paint_dots(cell, *sheet);
        else paint_shapes(cell, *sheet);
        widen_edges(cell, *sheet);
    }
    return sheet;
}

std::array<float, 2> PictureSheet::place_of(u32 number, float x, float y) const {
    const Cell& cell = cells_[number];
    const Painting& painting = cell.painting;
    return {((float)cell.x + (x - painting.left) / painting.width * (float)cell.w) / (float)width_,
            ((float)cell.y + (y - painting.top) / painting.height * (float)cell.h) / (float)height_};
}
