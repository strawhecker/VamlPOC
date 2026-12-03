// List -- a bulleted/enumerated flow block (WPF Documents\List.cs,
//   public class List : Block, IAddChild).
//
// S1586: REAL type with the source-exact base chain List : Block.
// (The C++ type is `vaml::List`; nothing in the tree pulls `std::list` into
// scope, so the WPF-faithful name is kept -- a rename would diverge from the
// source's type identity.)
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/Block.h"
#include "vaml/core/ListItem.h"

#include <memory>
#include <vector>

namespace vaml {

class List : public Block
{
public:
    List() = default;

    // IAddChild content: the ListItems.
    std::vector<std::unique_ptr<ListItem>>& list_items() { return items_; }
    const std::vector<std::unique_ptr<ListItem>>& list_items() const { return items_; }
    void add_list_item(std::unique_ptr<ListItem> item) { items_.push_back(std::move(item)); }

    // List.MarkerStyle (WPF TextMarkerStyle enum) on the Int32 value path.
    int marker_style() const noexcept { return marker_style_; }
    void set_marker_style(int value) noexcept { marker_style_ = value; }

    // List.StartIndex.
    int start_index() const noexcept { return start_index_; }
    void set_start_index(int value) noexcept { start_index_ = value; }

private:
    std::vector<std::unique_ptr<ListItem>> items_;
    int marker_style_ = 0;
    int start_index_ = 1;
};

} // namespace vaml
