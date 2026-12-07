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

    // WPF Rectangle.cs OWNS only RadiusX / RadiusY; Fill / Stroke /
    // StrokeThickness are INHERITED from Shape (no concrete-owner duplicate;
    // S1591 shape band de-duplication). The inherited Shape accessors are used.
    // S1591 D7 — WPF Rectangle's OWN RadiusX / RadiusY (Rectangle.cs:44-78,
    // double default 0d, AffectsRender). A non-zero radius rounds the rendered
    // corners (DrawRoundedRectangle, Rectangle.cs:230).
    [[nodiscard]] SetResult set_radius_x(double value);
    [[nodiscard]] double radius_x() const;
    [[nodiscard]] SetResult set_radius_y(double value);
    [[nodiscard]] double radius_y() const;

    // WPF Rectangle.RenderedGeometry / GeometryTransform (Rectangle.cs:85-115):
    // RenderedGeometry = RectangleGeometry(_rect, RadiusX, RadiusY);
    // GeometryTransform = Identity.
    [[nodiscard]] std::shared_ptr<Geometry> rendered_geometry() const override;
    [[nodiscard]] vaml::Matrix2D geometry_transform() const override;

    // Width/Height are the base UIElement WPF-style layout DPs (auto/NaN — the
    // S123 reconciler applies them, recorded NO-GAP not silent); a shape's box
    // is the inherited base Width/Height + the S123 stretch-vs-wrap finalizer.

protected:
    // WPF Rectangle.MeasureOverride (Rectangle.cs:119-147): UniformToFill sizes to
    // the largest square the constraint allows; every other mode -> GetNaturalSize().
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    // WPF Rectangle.ArrangeOverride (Rectangle.cs:157-203): _rect = Rect(margin,
    // margin, max(0, finalW - penThickness), max(0, finalH - penThickness)) then the
    // Stretch mode (None -> 0x0, Fill -> as-is, Uniform -> max square that fits,
    // UniformToFill -> min square that fills).
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

    // WPF Rectangle.DefiningGeometry (Rectangle.cs:205-212) =
    // RectangleGeometry(_rect, RadiusX, RadiusY).
    [[nodiscard]] std::shared_ptr<Geometry> defining_geometry() const override;

    // WPF Rectangle internal overrides (Rectangle.cs:236-260).
    void cache_defining_geometry() override;
    [[nodiscard]] vaml::Size get_natural_size() const override;
    [[nodiscard]] vaml::Rect get_defining_geometry_bounds() const override;

    // WPF Rectangle.OnRender (Rectangle.cs:230):
    //     drawingContext.DrawRoundedRectangle(Fill, GetPen(), _rect, RadiusX, RadiusY);
    // Faithful: the sharp-cornered case (default RadiusX==RadiusY==0) and the
    // rounded case are the SAME DrawRoundedRectangle primitive, exactly as WPF.
    void OnRender(DrawingContext& drawingContext) override;

private:
    // WPF Rectangle private field `_rect` (Rectangle.cs:266) — the arranged
    // drawable box in the element's LOCAL space (pen-inset by ArrangeOverride).
    vaml::Rect rect_ = vaml::Rect{ 0.0f, 0.0f, 0.0f, 0.0f };
    bool rectSet_ = false;
};

} // namespace vaml
