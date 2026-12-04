#pragma once
// S1500 — per-class header for Slider (segmented from Element.h).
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
#include "vaml/core/RangeBase.h" // S1504 — the REAL RangeBase base (Slider : RangeBase : Control : FrameworkElement)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// Slider — REAL control (S403). RESOLVES the S087 MINIMAL REAL seed at its own
// sprint (NO-GAP, not a backfill): re-based onto UIElement so it participates
// in the visual tree + hit-testing + arranged box.
//
// S403 surface (the S403 title: "value binding, thumb drag, routed change
// event"):
//   - Value (REAL DP; Double, default 0) — the slider's value, CLAMPED to
//     [Minimum, Maximum] on Set. This is the bound Value (S243/244 two-way
//     binding arm reacts to a real Value change — a slider drag writes the new
//     Value back to the VM).
//   - Minimum / Maximum (REAL DPs; Double, default 0 / 100) — the range.
//   - VALUE CHANGED (routed event): a real Value change raises the BUBBLING
//     "ValueChanged" routed event with source==this AND fires the `value_changed`
//     Signal (the S403 "routed change event"). The two-way binding (S244) also
//     writes a drag's new Value to the VM.
//   - THUMB DRAG (S323 input): `set_value_from_ratio(ratio)` maps a [0,1] drag
//     ratio (the thumb's horizontal position along the track, driven by the
//     input marshaller's mouse-drag on a hit Slider) to Value =
//     Minimum + ratio*(Maximum-Minimum), then raises the change. The mouse-drag
//     to a thumb is the S323 hit-test + drag flow landing on a Slider; the
//     ratio -> Value mapping + the change event are the S403 real algorithm
//     (headless-testable). The full pixel-track-to-thumb drag rendering is the
//     [s403-live]/S409_1 path — recorded NO-GAP, not silent.
//   - MeasureOverride: the default Slider box (its nominal track slot), the
//     S123 finalizer applies the stretch-vs-wrap rule. The rendered track+thumb
//     is the vulkan classifier (Solid), deferred to S409_1 for the live draw.
//
// SCOPE (recorded, NOT silent): the rendered slider track + thumb visuals
// through the classifier are the S409_1 viewer growth; the S403 classifier
// emits a Solid track box. The Value/range/change + two-way binding are the
// S403 real algorithm (core, headless-tested).
class VAML_CORE_EXPORT Slider final : public RangeBase
{
public:
    #include "vaml/core/generated/property/ids_Slider.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Slider) }; }
    Slider();

    // --- Value / Minimum / Maximum (REAL DPs; Double) ----------------------
    // Value clamps to [Minimum, Maximum] on Set (never escapes the range). The
    // bound Value (S244 two-way arm reacts to a real change).
    [[nodiscard]] SetResult set_value(double v);
    [[nodiscard]] double value() const;
    [[nodiscard]] SetResult set_minimum(double v);
    [[nodiscard]] double minimum() const;
    [[nodiscard]] SetResult set_maximum(double v);
    [[nodiscard]] double maximum() const;

    // --- Value-changed notification ----------------------------------------
    // Every real Value change raises the BUBBLING "ValueChanged" routed event
    // (source==this) + fires this Signal (the S403 "routed change event").
    // Subscribe here to observe every change (returns the Signal).
    [[nodiscard]] vaml::Signal<void()>& value_changed() { return onValueChanged_; }

    // --- Thumb drag (S323 input) -------------------------------------------
    // Maps a [0,1] drag ratio along the track to Value (clamped + min/max-stretched)
    // + raises the change. Returns the new Value. A ratio outside [0,1] clamps.
    [[nodiscard]] double set_value_from_ratio(double ratio);

protected:
    // S403 real Slider algorithm: the default track box at the arranged extent;
    // the S123 finalizer applies the stretch-vs-wrap rule. The rendered track +
    // thumb is the vulkan classifier (deferred to S409_1 for the live draw).
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    vaml::Signal<void()> onValueChanged_;
    void apply_change(double newValue);
};

} // namespace vaml
