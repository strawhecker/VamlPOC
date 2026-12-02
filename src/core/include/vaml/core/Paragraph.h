// Paragraph — a flow block of inlines (WPF Documents\Paragraph.cs,
// public class Paragraph : Block, IAddChild).

#pragma once

#include "vaml/core/Block.h"
#include "vaml/core/Inline.h"

#include <memory>
#include <vector>

namespace vaml {

class Paragraph : public Block
{
public:
    Paragraph() = default;
    std::vector<std::unique_ptr<Inline>>& inlines() { return inlines_; }
    const std::vector<std::unique_ptr<Inline>>& inlines() const { return inlines_; }
    void add_inline(std::unique_ptr<Inline> i) { inlines_.push_back(std::move(i)); }

private:
    std::vector<std::unique_ptr<Inline>> inlines_;
};

} // namespace vaml
