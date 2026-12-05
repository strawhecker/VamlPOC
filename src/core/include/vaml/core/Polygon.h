#pragma once
// S1500 — per-class header for Polygon (segmented from Element.h).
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
#include "vaml/core/Shape.h"

namespace vaml {


// ---------------------------------------------------------------------------
// Polygon / Polyline — `Points` (an authored point list) + `FillRule`.
// Polygon closes its figure (fill); Polyline is an open stroked path.
// ---------------------------------------------------------------------------
class VAML_CORE_EXPORT Polygon : public Shape
{
public:
    #include "vaml/core/generated/property/ids_Polygon.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Polygon) }; }
    Polygon();

    // `Points` — authored "x1,y1 x2,y2 ..." (WPF PointsConverter); parsed
    // eagerly; malformed/empty -> fail-loud authoring error.
    [[nodiscard]] SetResult set_points(std::string points);
    [[nodiscard]] const std::vector<std::pair<float, float>>& points() const noexcept;
    [[nodiscard]] bool parsed() const noexcept;

    // `FillRule` (Int32; EvenOdd=0 | Nonzero=1; default EvenOdd).
    [[nodiscard]] SetResult set_fill_rule(std::int32_t rule);
    [[nodiscard]] std::int32_t fill_rule() const;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    // WPF Polygon.DefiningGeometry (Polygon.cs:92) — the authored `Points` as a
    // CLOSED PathGeometry. Drawn by the inherited Shape.OnRender.
    [[nodiscard]] std::shared_ptr<Geometry> defining_geometry() const override;

private:
    std::shared_ptr<void> state_;
};

} // namespace vaml
