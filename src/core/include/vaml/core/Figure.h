// Figure -- an anchored block that can be positioned beside text
//   (WPF Documents\Figure.cs, public class Figure : AnchoredBlock).
//
// S1586: REAL type with the source-exact base chain Figure : AnchoredBlock.
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/AnchoredBlock.h"

#include <utility>

namespace vaml {

class Figure : public AnchoredBlock
{
public:
    Figure() = default;

    // Figure.HorizontalAnchor / VerticalAnchor are the (FigureHorizontalAnchor /
    // FigureVerticalAnchor) enums; held as the Int32 value path, like the other
    // WPF enums this port models (Visibility / Orientation).
    int horizontal_anchor() const noexcept { return horizontal_anchor_; }
    void set_horizontal_anchor(int value) noexcept { horizontal_anchor_ = value; }

    int vertical_anchor() const noexcept { return vertical_anchor_; }
    void set_vertical_anchor(int value) noexcept { vertical_anchor_ = value; }

private:
    int horizontal_anchor_ = 0;
    int vertical_anchor_ = 0;
};

} // namespace vaml
