#pragma once
// S1500 — per-class header for GridSplitter (segmented from Element.h).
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


// GridSplitter — REAL control (S493). A Thumb-faithful drag handle bound to a
// Grid: dragging maps to a CONSTANT-TIME destination-rect change (the
// S174-composition spirit — a resize is a dest-rect mapping with ZERO object
// churn), re-measuring the adjacent Grid track via a GridLength delta.
// classify -> Solid (the splitter bar).
class VAML_CORE_EXPORT GridSplitter final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_GridSplitter.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::GridSplitter) }; }
    GridSplitter();

    // --- ResizeDirection / ResizeBehavior (REAL DPs; Int32) -----------------
    // Columns=0 / Rows=1 (WPF GridResizeDirection). PreviousAndNext=0 / etc.
    [[nodiscard]] SetResult set_resize_direction(std::int32_t value);
    [[nodiscard]] std::int32_t resize_direction() const;
    [[nodiscard]] SetResult set_resize_behavior(std::int32_t value);
    [[nodiscard]] std::int32_t resize_behavior() const;

    // --- DragIncrement / KeyboardIncrement (REAL DPs; Double) ----------------
    [[nodiscard]] SetResult set_drag_increment(double value);
    [[nodiscard]] double drag_increment() const;
    [[nodiscard]] SetResult set_keyboard_increment(double value);
    [[nodiscard]] double keyboard_increment() const;

    // --- Drag resize (the S174 constant-time dest-rect mapping) --------------
    // Resizes an ADJACENT Grid track (row/column) by `delta` pixels. `trackIndex`
    // names the track to resize; `defs` is the Grid's track-definition vector
    // (GridLength list). The delta is applied as a constant-time length change
    // (absolute deltas -> a new Pixel length; star/auto -> the delta is applied
    // against the resolved length and carried back as a Pixel length). Returns
    // a GridLength delta applied (the dest-rect mapped value). Zero object churn.
    [[nodiscard]] vaml::GridLength drag_resize_track(vaml::GridLength current, double delta);

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
};

} // namespace vaml
