#pragma once
// S1500 — per-class header for Shape (segmented from Element.h).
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

// WPF Shape references these (Shape.cs): DefiningGeometry yields a Geometry, and
// GetPen/OnRender build/consume a Pen + Geometry. Forward-declared here; the
// complete types live in VectorDrawing.h (Geometry) + DrawingContext.h (Pen) and
// are included only by the definition sites (Shape.cpp + the leaf .cpp files).
class Geometry;
class Pen;
class DoubleCollection;   // DrawingContext.h — the StrokeDashArray / Ticks carrier
struct Matrix2D;          // Transform.h — GeometryTransform (the stretch matrix)


// ===========================================================================
// SHAPE — the WPF-faithful abstract geometry-leaf base (Shape.cs). A Shape is
// a UIElement that draws a stroked/filled geometry: it carries the shared
// Fill/Stroke/StrokeThickness DPs (on the abstract base, exactly like WPF) +
// the authored measure hint. Rectangle/Ellipse/Line (S11d) keep their
// equivalent DP surface (a Shape-equivalent, recorded in the S649
// continuation); the S551 leaves Path/Polygon/Polyline derive this REAL base so
// the WPF Shape ancestry is honored (ADR: the DAG's closure-under-ancestry
// invariant). NOT an authorable factory element (abstract — the 11k-4
// precedent keeps abstract bases unregistered).
//
// CLASSIFIER: Path/Polygon/Polyline -> Solid via the S551 arm (the authored
// points/geometry raster token), Rectangle/Ellipse/Line -> the existing S482
// arms. The curved outline is the S209/S649 curved-shape continuation (recorded
// NO-GAP not silent).
class VAML_CORE_EXPORT Shape : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_Shape.inc"
    Shape() = default;
    ~Shape() override;

    [[nodiscard]] SetResult set_fill(std::shared_ptr<Brush> brush);
    [[nodiscard]] std::shared_ptr<Brush> fill() const;
    [[nodiscard]] SetResult set_stroke(std::shared_ptr<Brush> brush);
    [[nodiscard]] std::shared_ptr<Brush> stroke() const;
    [[nodiscard]] SetResult set_stroke_thickness(double value);
    [[nodiscard]] double stroke_thickness() const;

    // --- Stretch (WPF Shape.cs:41-56) — Stretch DP, default Stretch.None,
    // AffectsMeasure | AffectsArrange. Shape's two concrete stretch consumers
    // (Rectangle/Ellipse) OverrideMetadata the default to Stretch.Fill in their
    // WPF static ctors (Rectangle.cs:30-33 / Ellipse.cs:31-34), modelled in
    // their ctors via the per-instance metadata override.
    [[nodiscard]] SetResult set_stretch(::vaml::Stretch value);
    [[nodiscard]] ::vaml::Stretch stretch() const;

    // --- The stroke COSMETIC surface (WPF Shape.cs:186-330) — each a real DP
    // with the WPF name/type/default/metadata/validation, carried onto the Pen
    // GetPen builds (the WPF `GetPen` body assigns every one of them). The
    // rasterisation of caps/joins/dashes is the S1544 stroke-cosmetic emitter;
    // the DP identity + the Pen contract are complete here (1:1).
    [[nodiscard]] SetResult set_stroke_start_line_cap(PenLineCap value);
    [[nodiscard]] PenLineCap stroke_start_line_cap() const;
    [[nodiscard]] SetResult set_stroke_end_line_cap(PenLineCap value);
    [[nodiscard]] PenLineCap stroke_end_line_cap() const;
    [[nodiscard]] SetResult set_stroke_dash_cap(PenLineCap value);
    [[nodiscard]] PenLineCap stroke_dash_cap() const;
    [[nodiscard]] SetResult set_stroke_line_join(PenLineJoin value);
    [[nodiscard]] PenLineJoin stroke_line_join() const;
    [[nodiscard]] SetResult set_stroke_miter_limit(double value);
    [[nodiscard]] double stroke_miter_limit() const;
    [[nodiscard]] SetResult set_stroke_dash_offset(double value);
    [[nodiscard]] double stroke_dash_offset() const;
    [[nodiscard]] SetResult set_stroke_dash_array(const DoubleCollection& value);
    [[nodiscard]] DoubleCollection stroke_dash_array() const;

    // --- RenderedGeometry (WPF Shape.cs:58-85, PUBLIC VIRTUAL) — the final
    // rendered geometry: `EnsureRenderedGeometry()` then the defining geometry
    // (with the stretch matrix applied when Stretch != None). Rectangle/Ellipse
    // override it to return their defining geometry directly.
    [[nodiscard]] virtual std::shared_ptr<Geometry> rendered_geometry() const;

    // --- GeometryTransform (WPF Shape.cs:90-104, PUBLIC VIRTUAL) — the
    // transformation applied to the geometry before rendering. Identity unless
    // the arrange pass set a stretch matrix; Rectangle/Ellipse always Identity.
    [[nodiscard]] virtual vaml::Matrix2D geometry_transform() const;

protected:
    // WPF Shape.MeasureOverride (Shape.cs:351-378): CacheDefiningGeometry();
    // Stretch.None -> GetNaturalSize(); else GetStretchedRenderSize(...). An
    // invalid/empty result degrades to {0,0} + Geometry.Empty.
    vaml::Size MeasureOverride(const vaml::Size& available) override;

    // WPF Shape.ArrangeOverride (Shape.cs:383-405): Stretch.None -> clear the
    // stretch matrix (identity) and return finalSize; else
    // GetStretchedRenderSizeAndSetStretchMatrix(...).
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

    // A shape's authored measure hint (the intrinsic box): the base reports the
    // S123 reconciler's Width/Height-driven box; concrete leaves (Path from its
    // Data bounds, Polygon/Polyline from their Points) override.
    [[nodiscard]] virtual vaml::Size MeasureShape(const vaml::Size& available) const;

    // WPF `Shape.DefiningGeometry` (Shape.cs:414) — the geometry the leaf draws, in
    // the element's LOCAL space. WPF's base is abstract; the contract is the same
    // here: Path/Polygon/Polyline return their authored figure stream, and any
    // leaf that instead overrides `OnRender` directly (Rectangle/Ellipse, per
    // Rectangle.cs:230 / Ellipse.cs:180) leaves this nullptr.
    [[nodiscard]] virtual std::shared_ptr<Geometry> defining_geometry() const;

    // WPF `Shape.CacheDefiningGeometry` / `GetNaturalSize` /
    // `GetDefiningGeometryBounds` (Shape.cs:509/678/703) — the internal virtual
    // trio the measure/arrange contract runs through; Rectangle/Ellipse override
    // all three (their _rect is the defining-geometry bounds).
    virtual void cache_defining_geometry();
    [[nodiscard]] virtual vaml::Size get_natural_size() const;
    [[nodiscard]] virtual vaml::Rect get_defining_geometry_bounds() const;

    // WPF `Shape.SizeIsInvalidOrEmpty` (Shape.cs:440-446): a Size is unusable
    // when either dimension is NaN or the Size is Empty. MeasureOverride /
    // ArrangeOverride degrade such a result to {0,0} + Geometry.Empty so a
    // numerical error draws nothing (Shape.cs:369-374 / 396-401).
    [[nodiscard]] static bool size_is_invalid_or_empty(const vaml::Size& size);

    // WPF `Shape.IsDoubleFiniteNonNegative` / `IsDoubleFinite` / `IsDoubleFiniteOrNaN`
    // (Shape.cs:520-535) — the internal static Double verification helpers the
    // leaf shapes pass as ValidateValueCallback (WPF boxes object; typed double
    // here — the unbox is stripped). 1:1 semantics preserved.
    [[nodiscard]] static bool is_double_finite_non_negative(double d);
    [[nodiscard]] static bool is_double_finite(double d);
    [[nodiscard]] static bool is_double_finite_or_nan(double d);

    // WPF `Shape.GetStrokeThickness` (Shape.cs:452-464): 0 when the pen is a
    // no-op, else |StrokeThickness|.
    [[nodiscard]] double get_stroke_thickness() const;

    // WPF `Shape.IsPenNoOp` (Shape.cs) — the pen draws nothing when the stroke is
    // absent or the thickness is not positive.
    [[nodiscard]] bool is_pen_noop() const;

    // WPF `Shape.GetPen` (Shape.cs:468-508) — the stroke pen built from Stroke +
    // |StrokeThickness| + the 3 caps + the join + the miter limit + the dash
    // style, or a null-brush Pen when IsPenNoOp.
    [[nodiscard]] Pen get_pen() const;

    // WPF `Shape.GetStretchMetrics` (Shape.cs:234-333) — the mode/pen/bounds/
    // available-box -> (xScale,yScale,dX,dY,stretchedSize) resolution.
    struct StretchMetrics
    {
        double xScale = 1.0;
        double yScale = 1.0;
        double dX = 0.0;
        double dY = 0.0;
        float  width = 0.0f;
        float  height = 0.0f;
    };
    [[nodiscard]] StretchMetrics get_stretch_metrics(
        ::vaml::Stretch mode, double strokeThickness, const ::vaml::Size& availableSize,
        const ::vaml::Rect& geometryBounds) const;

    // The arrange-computed stretch matrix (WPF `StretchMatrixField` — the
    // BoxedMatrix SetValue in GetStretchedRenderSizeAndSetStretchMatrix,
    // Shape.cs:209-226). Stored as the six affine components (no header
    // dependency on Transform.h): identity unless ArrangeOverride stored it.
    bool has_stretch_matrix_ = false;
    double stretch_m11_ = 1.0, stretch_m12_ = 0.0, stretch_m21_ = 0.0,
           stretch_m22_ = 1.0, stretch_dx_ = 0.0, stretch_dy_ = 0.0;
    // WPF `_renderedGeometry = Geometry.Empty` degraded-draw flag (set when a
    // numerical error made SizeIsInvalidOrEmpty true — shape draws nothing).
    bool rendered_empty_ = false;

    // WPF `Shape.OnRender` (Shape.cs): `EnsureRenderedGeometry(); if (rendered !=
    // Geometry.Empty) drawingContext.DrawGeometry(Fill, GetPen(), rendered);`.
    // The DefiningGeometry-based leaves (Path/Polygon/Polyline) inherit this body;
    // Rectangle/Ellipse override OnRender directly (their WPF source does).
    void OnRender(DrawingContext& drawingContext) override;
};

} // namespace vaml
