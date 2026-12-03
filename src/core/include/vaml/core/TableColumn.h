// TableColumn -- a column definition of a Table (WPF Documents\TableColumn.cs,
//   public class TableColumn : FrameworkContentElement).
//
// S1586: REAL type with the source-exact base chain
// TableColumn : FrameworkContentElement (NOT TextElement -- TableColumn is a
// non-TextElement content element, exactly as the source declares).
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/FrameworkContentElement.h"

namespace vaml {

class TableColumn : public FrameworkContentElement
{
public:
    TableColumn() = default;

    // TableColumn.Width is a GridLength in WPF; the port's GridLength value type
    // is included by the layout side, so the definition is held as the pixel
    // extent here (0 == Auto).
    double width() const noexcept { return width_; }
    void set_width(double value) noexcept { width_ = value; }

private:
    double width_ = 0.0;
};

} // namespace vaml
