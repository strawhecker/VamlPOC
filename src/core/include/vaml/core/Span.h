// Span — a grouping inline (WPF Documents\Span.cs,
// public class Span : Inline, IAddChild).

#pragma once

#include "vaml/core/Inline.h"

#include <memory>
#include <vector>

namespace vaml {

class Span : public Inline
{
public:
    Span() = default;
    std::vector<std::unique_ptr<Inline>>& inlines() { return inlines_; }
    void add_inline(std::unique_ptr<Inline> i) { inlines_.push_back(std::move(i)); }

private:
    std::vector<std::unique_ptr<Inline>> inlines_;
};

} // namespace vaml
