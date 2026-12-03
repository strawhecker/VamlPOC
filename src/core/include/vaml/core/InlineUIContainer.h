// InlineUIContainer -- an Inline whose content is a single UIElement
//   (WPF Documents\InlineUIContainer.cs,
//    public class InlineUIContainer : Inline, IAddChild).
//
// S1586: REAL type with the source-exact base chain InlineUIContainer : Inline.
// Its content slot is a UIElement (the WPF InlineUIContainer.Child).
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/Inline.h"
#include "vaml/core/UIElement.h"

#include <memory>
#include <utility>

namespace vaml {

class InlineUIContainer : public Inline
{
public:
    InlineUIContainer() = default;

    UIElement* child() const noexcept { return child_.get(); }
    void set_child(std::unique_ptr<UIElement> child) { child_ = std::move(child); }
    std::unique_ptr<UIElement> take_child() { return std::move(child_); }

private:
    std::unique_ptr<UIElement> child_;
};

} // namespace vaml
