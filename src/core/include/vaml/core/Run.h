// Run — the TEXT-CARRYING leaf Inline (the "TextBlock-like" in a RichTextBox).
//
// WPF ground truth: Documents\Run.cs
//   public class Run : Inline   <-- Run : Inline (SIBLING of Span; NOT : Span)
// The 11k_12 aggregate had `class Run : public Span` — a wrong base, corrected
// here to `Run : Inline` per Run.cs:19. Its `text()` (inherited from
// FrameworkContentElement) is the authored text.

#pragma once

#include "vaml/core/Inline.h"

#include <string>
#include <utility>

namespace vaml {

class Run : public Inline
{
public:
    Run() = default;
    // Convenience ctor: <Run>text</Run> inline content -> the Run's text.
    explicit Run(std::string t) { set_text(std::move(t)); }
};

} // namespace vaml
