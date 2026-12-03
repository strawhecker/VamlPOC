// TableRow -- one row of a TableRowGroup (WPF Documents\TableRow.cs,
//   public class TableRow : TextElement, IAddChild).
//
// S1586: REAL type with the source-exact base chain TableRow : TextElement.
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/TableCell.h"
#include "vaml/core/TextElement.h"

#include <memory>
#include <vector>

namespace vaml {

class TableRow : public TextElement
{
public:
    TableRow() = default;

    // IAddChild content: the row's TableCells.
    std::vector<std::unique_ptr<TableCell>>& cells() { return cells_; }
    const std::vector<std::unique_ptr<TableCell>>& cells() const { return cells_; }
    void add_cell(std::unique_ptr<TableCell> cell) { cells_.push_back(std::move(cell)); }

private:
    std::vector<std::unique_ptr<TableCell>> cells_;
};

} // namespace vaml
