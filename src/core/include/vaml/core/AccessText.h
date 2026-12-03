// AccessText -- the mnemonic-aware text host (WPF Controls\AccessText.cs,
//   public class AccessText : FrameworkElement, IAddChildInternal).
//
// S1586: REAL type with the source-exact base chain
// AccessText : FrameworkElement (NOT Control -- the source derives it from
// FrameworkElement directly, exactly as TextBlock does).
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/FrameworkElement.h"

#include <string>
#include <utility>

namespace vaml {

class AccessText : public FrameworkElement
{
public:
    AccessText() = default;

    // AccessText.Text (the authored text; '_' introduces the mnemonic).
    const std::string& text() const noexcept { return text_; }
    void set_text(std::string value) { text_ = std::move(value); }

private:
    std::string text_;
};

} // namespace vaml
