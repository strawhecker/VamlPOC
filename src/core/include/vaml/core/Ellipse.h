#pragma once
// S1500 — per-class header for Ellipse (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Shape.h"       // S1582 C — WPF `Ellipse : Shape` base-fidelity re-base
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


class VAML_CORE_EXPORT Ellipse final : public Shape
{
public:
    // WPF Ellipse.cs declares NO dependency properties (Fill / Stroke /
    // StrokeThickness are Shape's). The accessors are INHERITED from Shape — no
    // concrete-owner duplicate, no generated per-owner id fragment (S1591 shape
    // band de-duplication). Ellipse is an owner-only ELEMENT type (its
    // OwnerIDS::Ellipse id lives in element_type_owners.tsv).
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Ellipse) }; }
    Ellipse();

    // WPF Ellipse.RenderedGeometry / GeometryTransform (Ellipse.cs:47-72): the
    // rendered geometry IS the defining geometry, and the transform is Identity.
    [[nodiscard]] std::shared_ptr<Geometry> rendered_geometry() const override;
    [[nodiscard]] vaml::Matrix2D geometry_transform() const override;

protected:
    // WPF Ellipse.MeasureOverride (Ellipse.cs:81-109): UniformToFill sizes to the
    // largest square the constraint allows; every other mode returns GetNaturalSize().
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    // WPF Ellipse.ArrangeOverride (Ellipse.cs:119-190): _rect = Rect(margin, margin,
    // max(0, finalW - penThickness), max(0, finalH - penThickness)) then the Stretch
    // mode (None -> 0x0, Fill -> as-is, Uniform -> max square that fits,
    // UniformToFill -> min square that fills).
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

    // WPF Ellipse.DefiningGeometry (Ellipse.cs:158-169) = EllipseGeometry(_rect)
    // (Geometry.Empty when _rect is empty).
    [[nodiscard]] std::shared_ptr<Geometry> defining_geometry() const override;

    // WPF Ellipse internal overrides (Ellipse.cs:207-246).
    void cache_defining_geometry() override;
    [[nodiscard]] vaml::Size get_natural_size() const override;
    [[nodiscard]] vaml::Rect get_defining_geometry_bounds() const override;

    // WPF Ellipse.OnRender (Ellipse.cs:180):
    //     if (!_rect.IsEmpty) { Pen pen = GetPen();
    //         drawingContext.DrawGeometry(Fill, pen, new EllipseGeometry(_rect)); }
    void OnRender(DrawingContext& drawingContext) override;

private:
    // WPF Ellipse private field `_rect` (Ellipse.cs:256) — the arranged drawable
    // box in the element's LOCAL space (pen-inset by ArrangeOverride).
    vaml::Rect rect_ = vaml::Rect{ 0.0f, 0.0f, 0.0f, 0.0f };
    bool rectSet_ = false;
};

} // namespace vaml
