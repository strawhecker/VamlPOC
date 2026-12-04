#pragma once
// S1500 — per-class header for ScrollViewer (segmented from Element.h).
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


// ScrollViewer — REAL control (S405). RESOLVES the S087 MINIMAL REAL seed at its
// own sprint (NO-GAP, not a backfill): re-based onto UIElement so it
// participates in the visual tree + Measure/Arrange + clipping + input.
//
// S405 surface (the S405 title: "scroll + clipping + wheel/scrollbar"):
//   - CONTENT OFFSET: `set_vertical_offset` / `set_horizontal_offset` (Double) +
//     the scrollable extent (`scrollable_height()` = content height - viewport
//     height, >= 0). The offset CLAMPS to [0, scrollable].
//   - CLIPPING (S124 clip_to_bounds): a ScrollViewer clips its arranged box; a
//     child's content beyond the viewport is CLIPPED. The headless proof clips
//     the content rect against the viewport via the offset.
//   - WHEEL: `scroll_by_vertical(delta)` — a wheel event (the S323 input wheel)
//     scrolls the content vertically (a positive delta scrolls down); returns
//     the new offset + raises the "ScrollChanged" routed event + the
//     scroll_changed Signal on a real change. The mouse-wheel to a ScrollViewer
//     is the S323 input flow; the offset math is the S405 real algorithm
//     (headless-testable). The on-screen scrollbar is the S409_1 viewer draw
//     (recorded NO-GAP not silent; the S405 classifier emits the viewport clip
//     box).
//   - MEASURE: a ScrollViewer measures its content; the VIEWPORT is the
//     arranged box, and the content beyond it is scrollable (recorded — a
//     ScrollViewer reports the viewport as its arranged extent and clips the
//     content; the full arrange-scroll coupling to a child's layout is S409_1
//     viewer, the S405 core delivers the offset/clip/wheel model).
class VAML_CORE_EXPORT ScrollViewer final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_ScrollViewer.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::ScrollViewer) }; }
    ScrollViewer();

    // --- Content offset (Double; clamps to [0, scrollable]) ----------------
    [[nodiscard]] SetResult set_vertical_offset(double v);
    [[nodiscard]] double vertical_offset() const;
    [[nodiscard]] SetResult set_horizontal_offset(double v);
    [[nodiscard]] double horizontal_offset() const;

    // --- Scrollable extent -------------------------------------------------
    // contentHeight is the arranged content measure; scrollable_height() =
    // max(0, contentHeight - viewport height). The viewport is the arranged box.
    void set_content_height(double h); // returns void (the content measure is not a DP result)
    [[nodiscard]] double content_height() const;
    [[nodiscard]] double viewport_height() const; // the arranged box height (clamped >= 0)
    [[nodiscard]] double scrollable_height() const;

    // --- Wheel scroll (S323 input) -----------------------------------------
    // scrolls content vertically by `delta` (positive = down); clamps +
    // raises "ScrollChanged" on a real change. Returns the new offset.
    [[nodiscard]] double scroll_by_vertical(double delta);

    // --- Clipping (S124/S833) -----------------------------------------------
    // The VISIBLE content rect: intersects the child content rect (given its
    // top-left origin within the viewport, translated by the current offset)
    // against the arranged viewport via the PURE value op vaml::clip_to_bounds
    // (S833 point (2): the trigger is conditional — a viewport that fully shows
    // its content clips NOTHING). Headless-testable clipping proof.
    [[nodiscard]] vaml::Rect clip_content(const vaml::Rect& content) const;

    // --- Value-changed notification ----------------------------------------
    [[nodiscard]] vaml::Signal<void()>& scroll_changed() { return onScrollChanged_; }

protected:
    // S405 real ScrollViewer algorithm: MeasureOverride reports the viewport
    // (the arranged box); the S123 finalizer applies the rule. The rendered
    // scrollbar + clip is the vulkan classifier (deferred to S409_1).
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    double vertical_   = 0.0;
    double horizontal_ = 0.0;
    double contentH_   = 0.0;
    vaml::Signal<void()> onScrollChanged_;
    void apply_offset(double newV, double newH);
};

} // namespace vaml
