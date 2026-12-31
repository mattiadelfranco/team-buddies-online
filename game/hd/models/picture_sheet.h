// picture_sheet.h - paints several pictures side by side on one sheet, the picture of a solid (HdSolid::picture). Each is made of
// plain shapes, or of a picture's dots, and is as large on the sheet as it has to be to look sharp where it is shown.
#pragma once
#include "hd_textured.h"
#include "game/hd/ground/hd_world.h"
#include <array>
#include <memory>
#include <vector>

// A shape without dents, with a colour at each corner. x, z: across and down the painting
using PaintedShape = std::vector<HdPoint>;

struct Painting {
    float left = 0, top = 0, width = 1, height = 1;    // the part of it that is wanted, in units of its own
    std::vector<PaintedShape> shapes;                  // each over those before it
    std::shared_ptr<const HdPicture> dots;             // or instead of the shapes: what fills it from side to side
    float enough_dots = 1e9f;                          // a unit: colours that only fade into each other are as good on a small sheet
};

class PictureSheet {
public:
    // Its number. dots_per_unit: how large it is to be, less if the sheet would be too large for a graphics card
    u32 add(Painting painting, float dots_per_unit);
    std::shared_ptr<HdPicture> paint();                // once all are there
    // After that: where a point of a painting is on the sheet, 0 to 1 across and down
    std::array<float, 2> place_of(u32 number, float x, float y) const;
private:
    struct Cell {
        Painting painting;
        float dots_per_unit;
        int x = 0, y = 0, w = 0, h = 0;                // on the sheet, in dots
    };
    bool arrange(float scale);
    void paint_shapes(const Cell& cell, HdPicture& sheet) const;
    void paint_dots(const Cell& cell, HdPicture& sheet) const;
    void widen_edges(const Cell& cell, HdPicture& sheet) const;

    std::vector<Cell> cells_;
    int width_ = 0, height_ = 0;
};
