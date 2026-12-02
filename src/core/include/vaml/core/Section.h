// Section — a block-level grouping (WPF Documents\Section.cs,
// public class Section : Block).

#pragma once

#include "vaml/core/Block.h"

#include <memory>
#include <vector>

namespace vaml {

class Section : public Block
{
public:
    Section() = default;
    // The block children (Paragraphs/Sections) — a real owned list.
    std::vector<std::unique_ptr<Block>>& blocks() { return blocks_; }
    const std::vector<std::unique_ptr<Block>>& blocks() const { return blocks_; }
    void add_block(std::unique_ptr<Block> b) { blocks_.push_back(std::move(b)); }

private:
    std::vector<std::unique_ptr<Block>> blocks_;
};

} // namespace vaml
