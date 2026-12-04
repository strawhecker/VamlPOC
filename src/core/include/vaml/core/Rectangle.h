#pragma once
// S1500 — per-class header for Rectangle (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Shape.h"       // S1582 C — WPF `Rectangle : Shape` base-fidelity re-base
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


// Rectangle / Ellipse / Line — REAL shape controls (S482). Each is a
// self-contained UIElement whose Fill/Stroke DPs drive a solid/border draw at
// the arranged box.
//
// S482 surface (shared shape DP shape):
//   - Fill (BrushId, default 0) — the interior fill brush.
//   - Stroke (BrushId, default 0) — the outline stroke brush.
//   - StrokeThickness (Double, default 0) — the stroke width.
//   - Width / Height (Double, default 0 = intrinsic box) — the shape's logical
//     box on each axis; 0 = the authored/derived natural box.
//
// CLASSIFIER (recorded, not silent): Rectangle/Ellipse classify to Solid (the
// fill box — the honest whole-quad vertical-slice default; Ellipse's CURVED
// outline is the S209/S649 curved-shape continuation, NOT fabricated). Line
// classifies to Solid/Border (a thin stroke rect along its axis; a zero-length
// Line is skipped by ui_item_degenerate).
class VAML_CORE_EXPORT Rectangle final : public Shape
{
public:
    #include "vaml/core/generated/property/ids_Rectangle.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Rectangle) }; }
    Rectangle();

    // S643b-1 (closes D1): Fill/Stroke as Brush OBJECTs (Shape.Fill/Stroke are
    // Brush in WPF). The int32 accessors are REMOVED.
    [[nodiscard]] SetResult set_fill(std::shared_ptr<Brush> brush);
    [[nodiscard]] std::shared_ptr<Brush> fill() const;
    [[nodiscard]] SetResult set_stroke(std::shared_ptr<Brush> brush);
    [[nodiscard]] std::shared_ptr<Brush> stroke() const;
    [[nodiscard]] SetResult set_stroke_thickness(double value);
    [[nodiscard]] double stroke_thickness() const;
    // Width/Height are the base UIElement WPF-style layout DPs (auto/NaN — the
    // S123 reconciler applies them, recorded NO-GAP not silent); a shape's box
    // is the inherited base Width/Height + the S123 stretch-vs-wrap finalizer.

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
};

} // namespace vaml
