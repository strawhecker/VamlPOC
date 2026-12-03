// TableCell -- one cell of a TableRow (WPF Documents\TableCell.cs,
//   public class TableCell : TextElement, IAddChild).
//
// S1586: REAL type with the source-exact base chain TableCell : TextElement.
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/Block.h"
#include "vaml/core/TextElement.h"

#include <memory>
#include <vector>

namespace vaml {

class TableCell : public TextElement
{
public:
    TableCell() = default;

    // IAddChild content: the cell's Blocks.
    std::vector<std::unique_ptr<Block>>& blocks() { return blocks_; }
    const std::vector<std::unique_ptr<Block>>& blocks() const { return blocks_; }
    void add_block(std::unique_ptr<Block> b) { blocks_.push_back(std::move(b)); }

    // TableCell.ColumnSpan / RowSpan (int, WPF default 1).
    int column_span() const noexcept { return column_span_; }
    void set_column_span(int value) noexcept { column_span_ = value; }

    int row_span() const noexcept { return row_span_; }
    void set_row_span(int value) noexcept { row_span_ = value; }

private:
    std::vector<std::unique_ptr<Block>> blocks_;
    int column_span_ = 1;
    int row_span_ = 1;
};

} // namespace vaml
