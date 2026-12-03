// ListItem -- one item of a List (WPF Documents\ListItem.cs,
//   public class ListItem : TextElement, IAddChild).
//
// S1586: REAL type with the source-exact base chain
// ListItem : TextElement : FrameworkContentElement.
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/Block.h"
#include "vaml/core/TextElement.h"

#include <memory>
#include <vector>

namespace vaml {

class ListItem : public TextElement
{
public:
    ListItem() = default;

    // IAddChild content: the item's Blocks.
    std::vector<std::unique_ptr<Block>>& blocks() { return blocks_; }
    const std::vector<std::unique_ptr<Block>>& blocks() const { return blocks_; }
    void add_block(std::unique_ptr<Block> b) { blocks_.push_back(std::move(b)); }

private:
    std::vector<std::unique_ptr<Block>> blocks_;
};

} // namespace vaml
