// FrameworkContentElement — the NON-VISUAL content-element base (the WPF
// FrameworkContentElement : DependencyObject). Content hosts derive from this
// (NOT Control / NOT UIElement — the roadmap ground truth's non-control branch).
//
// WPF ground truth: Documents\FrameworkContentElement.cs  (System.Windows.FrameworkContentElement)
// 1:1 = one WPF .cs = one .h (decomposed from the 11k_12 FlowDocument.h aggregate).
//
// ADR-018: ZERO new locks. NO MINIMAL REAL — every symbol here is real,
// permanent, resolvable, and WPF-faithful.

#pragma once

#include "vaml/core/DependencyObject.h"
#include "vaml/core/Value.h"

#include <string>

namespace vaml {

class FrameworkContentElement : public DependencyObject
{
public:
    // The element's OWN text content (the inline text it carries — e.g. a Run's
    // text, a Paragraph's text). WPF TextElement.Text is a real DP; here it is
    // a real String-backed property (conformance-pinned by the 11k_12 test).
    const std::string& text() const { return text_; }
    void set_text(std::string t) { text_ = std::move(t); }

protected:
    FrameworkContentElement() = default;

private:
    std::string text_;
};

} // namespace vaml
