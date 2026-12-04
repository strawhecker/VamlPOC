#pragma once
// S1500 — per-class header for Viewbox (segmented from Element.h).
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


// Viewbox — REAL control (11k-2). The scale-contain single-child container
// (ColorPickerSwatch): a FrameworkElement-faithful decorator hosting EXACTLY
// ONE content child, scaled to FIT its box (Stretch/StretchDirection). WPF-
// faithful branch: Viewbox : Decorator (FrameworkElement). In VAML (the
// framework-element branch IS UIElement) Viewbox : UIElement with a single-
// content child slot (the Window/Border precedent). classify -> None (the
// content child renders its own material — "Viewbox -> its content").
class VAML_CORE_EXPORT Viewbox final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_Viewbox.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Viewbox) }; }
    Viewbox();

    // --- Stretch / StretchDirection (REAL DPs; Int32, reuse IconStretch) --
    // Stretch: Int32 default None=0 (the S400_1 IconStretch enum reused: None,
    // Fill, Uniform, UniformToFill — the scale-contain policy). Classified as
    // the single content child's material (None) so the child renders its own
    // content.
    [[nodiscard]] SetResult set_stretch(std::int32_t value);
    [[nodiscard]] std::int32_t stretch() const;
    [[nodiscard]] SetResult set_stretch_direction(std::int32_t value);
    [[nodiscard]] std::int32_t stretch_direction() const;

    // --- Content child (single-content slot, the Window/Border precedent) -
    void set_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* content() const noexcept;

protected:
    // 11k-2 real Viewbox algorithm: measure the single content child at the
    // offered box and report its desired size; the scale-contain to the box is
    // the S123 finalizer + the stretch policy (the content child fills the
    // viewbox box via the decorator layout).
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    UIElement* content_ = nullptr;
};

} // namespace vaml
