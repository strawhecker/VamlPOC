#pragma once
// S1500 — per-class header for Line (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Shape.h"       // S1582 C — WPF `Line : Shape` base-fidelity re-base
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


class VAML_CORE_EXPORT Line final : public Shape
{
public:
    #include "vaml/core/generated/property/ids_Line.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Line) }; }
    Line();

    // WPF Line.cs OWNS only X1/Y1/X2/Y2; Fill / Stroke / StrokeThickness are
    // INHERITED from Shape (no concrete-owner duplicate; S1591 shape band
    // de-duplication). The inherited Shape accessors are used.
    // S1591 D7 — the WPF Line endpoint geometry (Line.cs: X1/Y1/X2/Y2 endpoint DPs).
    [[nodiscard]] SetResult set_x1(double value);
    [[nodiscard]] double x1() const;
    [[nodiscard]] SetResult set_y1(double value);
    [[nodiscard]] double y1() const;
    [[nodiscard]] SetResult set_x2(double value);
    [[nodiscard]] double x2() const;
    [[nodiscard]] SetResult set_y2(double value);
    [[nodiscard]] double y2() const;
    // Line has no authored Width/Height DPs of its own; it uses the base
    // UIElement Width/Height (auto/NaN) + the S123 finalizer, and its stroke
    // thickness drives the cross-axis rule height.

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    // S1591 D7 — WPF `Line` overrides ONLY `DefiningGeometry` (Line.cs): its
    // `CacheDefiningGeometry` builds `new LineGeometry(Point(X1,Y1), Point(X2,Y2))`
    // and the inherited `Shape.OnRender` strokes it with `GetPen()` (Fill is null
    // — a Line has no interior). Line does NOT override OnRender in WPF; the
    // prior VAML `Line::OnRender` was a DIVERGENCE and is DELETED here (single
    // authority = Shape::OnRender over DefiningGeometry, exactly WPF).
    [[nodiscard]] std::shared_ptr<Geometry> defining_geometry() const override;
};

} // namespace vaml
