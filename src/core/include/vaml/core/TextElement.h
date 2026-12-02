// TextElement — the abstract flow-hierarchy base (WPF Documents\TextElement.cs,
// public abstract class TextElement : FrameworkContentElement, IAddChild).
//
// Decomposed (11k_12 aggregate split) into its own pair; base/interface pinned to
// source. IAddChild is applied when the interface layer lands.

#pragma once

#include "vaml/core/FrameworkContentElement.h"

namespace vaml {

class TextElement : public FrameworkContentElement
{
public:
    // WPF TextElement.IMELeftEdgeCharCount — left-edge char count adjusted by IME
    // composition; -1 when not IME-composing (WPF default). Consumed by
    // TextTreeTextElementNode to seed the element node's IME char count.
    [[nodiscard]] int IMELeftEdgeCharCount() const noexcept { return ime_left_edge_char_count_; }
    void SetIMELeftEdgeCharCount(int value) noexcept { ime_left_edge_char_count_ = value; }

protected:
    TextElement() = default;

private:
    int ime_left_edge_char_count_ = -1;
};

} // namespace vaml
