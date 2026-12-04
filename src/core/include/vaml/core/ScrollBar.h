#pragma once
// S1500 — per-class header for ScrollBar (segmented from Element.h).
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
#include "vaml/core/RangeBase.h" // S1504 — the REAL RangeBase base (ScrollBar : RangeBase : Control : FrameworkElement)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// ---------------------------------------------------------------------------
// 11k-2 — the missing WPF controls the corpus consumes that the roadmap never
// authored: RepeatButton (toolkit NumericUpDown/NumUpDown spin buttons),
// ScrollBar (the scrollbar chrome ScrollViewer S405 drives), Viewbox (the
// scale-contain single-child container, ColorPickerSwatch), ToolBar +
// ToolBarTray (the app's ToolbarControl basis). Each is a REAL UIElement
// re-base — participates in the visual tree + Measure/Arrange + hit-testing +
// routed events — registered as a built-in, classified. No ContentControl /
// Control / RangeBase / ItemsControl base exists yet (that is 11k-11's S649
// re-bind, recorded NO-GAP not silent); each control is self-contained exactly
// like Button/DockPanel/TextBox before it. classify: RepeatButton / ScrollBar /
// ToolBar / ToolBarTray -> Solid; Viewbox -> its content (None — the content
// child renders its own material).
// ---------------------------------------------------------------------------

// ScrollBar — REAL control (11k-2). The scrollbar chrome ScrollViewer (S405)
// drives: a RangeBase-faithful Value/Min/Max slider-like track + a scrolling
// routed event. WPF-faithful branch: ScrollBar : RangeBase (the Value/Min/Max
// axis) + its own Orientation/ViewportSize surface. The full WPF ScrollBar
// thumb-track chrome (the page-up/down repeat regions) is the S649/11k-11
// continuation (recorded NO-GAP not silent); the Value/range/scroll model is
// the real 11k-2 surface.
class VAML_CORE_EXPORT ScrollBar final : public RangeBase
{
public:
    #include "vaml/core/generated/property/ids_ScrollBar.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::ScrollBar) }; }
    ScrollBar();

    // --- Value / Minimum / Maximum (REAL DPs; Double, RangeBase-faithful) -
    // Value clamps to [Minimum, Maximum] on Set (never escapes the range).
    [[nodiscard]] SetResult set_value(double v);
    [[nodiscard]] double value() const;
    [[nodiscard]] SetResult set_minimum(double v);
    [[nodiscard]] double minimum() const;
    [[nodiscard]] SetResult set_maximum(double v);
    [[nodiscard]] double maximum() const;

    // --- Orientation (REAL DP; Int32, default Vertical=0) -----------------
    [[nodiscard]] SetResult set_orientation(Orientation o);
    [[nodiscard]] Orientation orientation() const;

    // --- ViewportSize (REAL DP; Double, default 0) ------------------------
    [[nodiscard]] SetResult set_viewport_size(double v);
    [[nodiscard]] double viewport_size() const;

    // --- Scroll routed event + scroll_changed Signal ----------------------
    // Every real Value change raises the BUBBLING "Scroll" routed event
    // (source==this) + fires the Signal.
    [[nodiscard]] vaml::Signal<void()>& scroll_changed() { return onScrollChanged_; }

    // --- Thumb-drag seam (the scrollbar chrome, S405/S323 input style) -----
    // Maps a [0,1] drag ratio along the track to Value (clamped +
    // min/max-stretched) + raises the change. Returns the new Value.
    [[nodiscard]] double set_value_from_ratio(double ratio);

protected:
    // 11k-2 real ScrollBar algorithm: a default track box (the scrollbar slot);
    // the S123 finalizer applies the stretch-vs-wrap rule. The thumb + the
    // page-up/down chrome is the S649 continuation.
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    vaml::Signal<void()> onScrollChanged_;
    void apply_change(double newValue);
};

} // namespace vaml
