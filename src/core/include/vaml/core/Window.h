#pragma once
// S1500 — per-class header for Window (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/ContentControl.h" // S1582 C — WPF `Window : ContentControl` base-fidelity re-base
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


class VAML_CORE_EXPORT Window final : public ContentControl
{
public:
    #include "vaml/core/generated/property/ids_Window.inc"
    Window();

    // --- Content child (WPF-Faithful single-content slot) ------------------
    // Window hosts EXACTLY ONE content child. `set_content` adopts an owned
    // child (replacing any prior). The child is owned by the Window's visual-
    // children list (the S121 single owner); `content_` is a NON-OWNING observer
    // pointer (kept alive by the parent), so no second ownership edge exists.
    // `content()` returns the non-owning pointer (nullptr when empty).
    void set_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* content() const noexcept;

    // --- S463 lifecycle events (Window Loaded/Closing) --------------------
    // Raises the BUBBLING Loaded / Closing events (source==this window) so the
    // authored `Loaded="..."` / `Closing="..."` markup (wired via BindEvents)
    // fires. A handle/lifecycle transition (the host shows/closes the window)
    // calls these.
    [[nodiscard]] bool raise_loaded();
    [[nodiscard]] bool raise_closing();

protected:
    // S440 real Window algorithm: MeasureOverride measures the single content
    // child at the offered box and reports the child's desired size (the
    // window sizes to its content within the offered bounds); ArrangeOverride
    // arranges the content child to fill the Window's final rect (implicit
    // single-child layout). The base clip (LayoutSlot clip_to_bounds) clips
    // content to the window box.
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    // NON-OWNING observer pointer to the single content child (owned by the
    // visual-children list). Kept so Measure/Arrange/content() can reach the
    // content without a list scan.
    UIElement* content_ = nullptr;
};

} // namespace vaml
