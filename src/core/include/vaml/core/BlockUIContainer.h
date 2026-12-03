// BlockUIContainer -- a Block whose content is a single UIElement
//   (WPF Documents\BlockUIContainer.cs,
//    public class BlockUIContainer : Block, IAddChild).
//
// S1586: REAL type with the source-exact base chain BlockUIContainer : Block.
// Its content slot is a UIElement (the WPF BlockUIContainer.Child), a VISUAL
// object -- unlike every other Block.
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/Block.h"
#include "vaml/core/UIElement.h"

#include <memory>
#include <utility>

namespace vaml {

class BlockUIContainer : public Block
{
public:
    BlockUIContainer() = default;

    UIElement* child() const noexcept { return child_.get(); }
    void set_child(std::unique_ptr<UIElement> child) { child_ = std::move(child); }
    std::unique_ptr<UIElement> take_child() { return std::move(child_); }

private:
    std::unique_ptr<UIElement> child_;
};

} // namespace vaml
