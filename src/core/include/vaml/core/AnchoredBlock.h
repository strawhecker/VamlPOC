// AnchoredBlock -- the ABSTRACT anchored-inline base (WPF Documents\AnchoredBlock.cs,
//   public abstract class AnchoredBlock : Inline, IAddChild).
//
// S1586: REAL type with the source-exact base chain AnchoredBlock : Inline.
// Figure / Floater derive from it. It owns no dependency property of its own
// (hence its own element-type id rather than a collapse onto Inline).
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/Block.h"
#include "vaml/core/Inline.h"

#include <memory>
#include <vector>

namespace vaml {

class AnchoredBlock : public Inline
{
public:
    // IAddChild content: an ordered list of Blocks (AnchoredBlock.Blocks).
    std::vector<std::unique_ptr<Block>>& blocks() { return blocks_; }
    const std::vector<std::unique_ptr<Block>>& blocks() const { return blocks_; }
    void add_block(std::unique_ptr<Block> b) { blocks_.push_back(std::move(b)); }

protected:
    AnchoredBlock() = default;

private:
    std::vector<std::unique_ptr<Block>> blocks_;
};

} // namespace vaml
