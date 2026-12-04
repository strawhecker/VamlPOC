#pragma once
// S1500 — per-class header for ProgressBar (segmented from Element.h).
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
#include "vaml/core/RangeBase.h" // S1504 — the REAL RangeBase base (ProgressBar : RangeBase : Control : FrameworkElement)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// ProgressBar — REAL control (S484). A determinate progress indicator: Value
// clamped to [Minimum, Maximum], rendered as a track + fill.
//
// S484 surface:
//   - Value (Double, default 0, clamped to [Minimum,Maximum]).
//   - Minimum (Double, default 0).
//   - Maximum (Double, default 100).
//   - A real Value change raises the BUBBLING "ValueChanged" routed event +
//     the value_changed Signal (the S403 Slider precedent).
//
// CLASSIFIER: classifies to Solid — classify_merge_element emits a track box +
// a fill box whose width = Value/(Maximum-Minimum) × the arranged width (the
// fill fraction computed at the classifier from the range DPs). Indeterminate
// (0% or undefined) = a track-only box (recorded NO-GAP not silent; segmented/
//  marquee indeterminate chrome is the S649 continuation).
class VAML_CORE_EXPORT ProgressBar final : public RangeBase
{
public:
    #include "vaml/core/generated/property/ids_ProgressBar.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::ProgressBar) }; }
    ProgressBar();

    [[nodiscard]] SetResult set_value(double v);
    [[nodiscard]] double value() const;
    [[nodiscard]] SetResult set_minimum(double v);
    [[nodiscard]] double minimum() const;
    [[nodiscard]] SetResult set_maximum(double v);
    [[nodiscard]] double maximum() const;

    [[nodiscard]] vaml::Signal<void()>& value_changed() { return onValueChanged_; }

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    vaml::Signal<void()> onValueChanged_;
    void apply_change(double newValue);
};

} // namespace vaml
