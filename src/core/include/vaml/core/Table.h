// Table -- a grid-of-cells flow block (WPF Documents\Table.cs,
//   public class Table : Block, IAddChild).
//
// S1586: REAL type with the source-exact base chain Table : Block.
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/Block.h"
#include "vaml/core/TableRowGroup.h"

#include <memory>
#include <vector>

namespace vaml {

class Table : public Block
{
public:
    Table() = default;

    // IAddChild content: the TableRowGroups.
    std::vector<std::unique_ptr<TableRowGroup>>& row_groups() { return groups_; }
    const std::vector<std::unique_ptr<TableRowGroup>>& row_groups() const { return groups_; }
    void add_row_group(std::unique_ptr<TableRowGroup> group)
    {
        groups_.push_back(std::move(group));
    }

private:
    std::vector<std::unique_ptr<TableRowGroup>> groups_;
};

} // namespace vaml
