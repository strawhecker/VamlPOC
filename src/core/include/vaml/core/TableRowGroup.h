// TableRowGroup -- a grouping of TableRows (WPF Documents\TableRowGroup.cs,
//   public class TableRowGroup : TextElement, IAddChild).
//
// S1586: REAL type with the source-exact base chain TableRowGroup : TextElement.
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/TableRow.h"
#include "vaml/core/TextElement.h"

#include <memory>
#include <vector>

namespace vaml {

class TableRowGroup : public TextElement
{
public:
    TableRowGroup() = default;

    // IAddChild content: the group's TableRows.
    std::vector<std::unique_ptr<TableRow>>& rows() { return rows_; }
    const std::vector<std::unique_ptr<TableRow>>& rows() const { return rows_; }
    void add_row(std::unique_ptr<TableRow> row) { rows_.push_back(std::move(row)); }

private:
    std::vector<std::unique_ptr<TableRow>> rows_;
};

} // namespace vaml
