#pragma once
// S1500 — per-class header for UserControl (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h" // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// UserControl — REAL content-container element (11j-1, GAP CLOSE, dep:S450_1).
// RESOLVES a corpus blocker: ~90 external WPF corpus files author
// `<UserControl .../>` as a standalone root / nested content container, which
// previously threw `unknown element 'UserControl'`.
//
// 11j-1 makes UserControl a REAL, permanent, loadable element: a self-contained
// UIElement that hosts EXACTLY ONE logical content child, WPF-faithful to the
// corpus's UserControl usage (a root/content container with one logical child
// that renders through the generic classifier). It carries a REAL `"Content"`
// DP (an owned/borrowed object identity via Value::UntypedPtr) + the Window-
// faithful single-content child slot (set_content/content()).
//
// SCOPE BOUNDARY (recorded, NO-GAP not silent): the full `ContentControl`
// ABSTRACT BASE is the S649 continuation (see the Sprint-11d header note — the
// control-content abstraction stays deferred). 11j-1 deliberately does NOT
// introduce a ContentControl base; UserControl is self-contained (Content DP +
// single-content slot) so it satisfies the corpus authoring surface WITHOUT
// pre-empting S649's later design. NO-LAZY: the content slot is REAL +
// renderable today (a UserControl root RENDERS its content child).
//
// Width/Height: inherited from the base UIElement layout DPs (S440-era, real).
// FontSize inheritance: the DP is hoisted at 11j-5's shared Control base move;
// 11j-1 uses the bare `"FontSize"` name contract (resolves against that owner
// once 11j-5 lands — recorded, not silent).
class VAML_CORE_EXPORT UserControl final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_UserControl.inc"
    UserControl();

    // --- Content DP + single-content child slot (Window-faithful) ---------
    // `set_content` adopts an owned child (replacing any prior); the child is
    // owned by the visual-children list (S121 single owner); `content_` is a
    // NON-OWNING observer (kept alive by the parent) — no second ownership edge.
    void set_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* content() const noexcept;

protected:
    // 11j-1 real UserControl algorithm: MeasureOverride measures the single
    // content child at the offered box and reports its desired size (the
    // UserControl sizes to its content within the offered bounds); ArrangeOverride
    // arranges the content child to FILL its final rect (implicit single-child
    // layout — a UserControl root RENDERS its content).
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    UIElement* content_ = nullptr;
};

} // namespace vaml
