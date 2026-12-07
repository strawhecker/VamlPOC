#include "vaml/core/Element.h"
#include "vaml/core/detail/ElementDetail.h"
#include "vaml/core/Element.h"
#include "vaml/core/ControlTemplate.h"   // S364/S365 — the Button's default template + visual states
#include "vaml/core/ContentPresenter.h"  // S500 — the per-item ContentPresenter host
#include "vaml/core/DataTemplate.h"      // S500 — the authored per-item DataTemplate
#include "vaml/core/Scaffolding.h"       // S550 — derived-base + scaffolding types (item/header/presenter/panel)
#include "vaml/core/EventTriggerBehavior.h" // S502 — the interactivity EventTrigger (authorable element)
#include "vaml/core/InvokeCommandAction.h"  // S502 — the InvokeCommandAction (authorable element)
#include "vaml/core/BindingExpression.h" // S500 — per-item live binding intents
#include "vaml/core/Brush.h"             // S453 — SolidColorBrush (authored resource type)
#include "vaml/core/VectorDrawing.h"     // 11k-4 — the vector/drawing/geometry resource types
#include "vaml/core/Viewport3D.h"        // 11n-5 — the 3D scene root + camera family
#include "vaml/core/Geometry3D.h"        // 11n-5 — Geometry3D / MeshGeometry3D
#include "vaml/core/Model3D.h"           // 11n-5 — Model3D / GeometryModel3D / Model3DGroup
#include "vaml/core/Visual3D.h"          // 11n-5 — Visual3D / ModelVisual3D
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/ElementFactoryRegistry.h"
#include "vaml/core/FocusManager.h"      // S325/S402 — KeyCode (the TextBox edits on)
#include "vaml/core/Geometry.h"
#include "vaml/core/DrawingContext.h"    // S1591 — Shape::OnRender record surface (Pen, DrawGeometry)
#include "vaml/core/VectorDrawing.h"     // S1591 — Geometry::bounds (DefiningGeometry base)
#include "vaml/core/GridLength.h"
#include "vaml/core/LayoutSlot.h"
#include "vaml/core/PropertyFlags.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/ResourceDictionary.h" // 11j-2 — ResourceDictionaryHolder owns a ResourceDictionary
#include "vaml/core/RoutedEvent.h"       // S320/S321 — ClickEvent (the Button's routed event)
#include "vaml/core/Style.h"             // S453/S454 — Style (authored resource type)
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <utility>
#include <vector>

namespace vaml {

using namespace vaml::detail;

VAML_CORE_EXPORT
Shape::~Shape() = default;

VAML_CORE_EXPORT
SetResult Shape::set_fill(std::shared_ptr<Brush> brush)
{
    ensure_shape_properties_registered();
    if (!brush)
        brush = default_black_brush();
    return Set(::vaml::ids::Shape::Fill, Value::Brush(std::move(brush)));
}

VAML_CORE_EXPORT
std::shared_ptr<Brush> Shape::fill() const
{
    const Value v = Get(::vaml::ids::Shape::Fill);
    if (v.type() == ValueType::Brush)
        return v.get<std::shared_ptr<::vaml::Brush>>();
    return default_black_brush();
}

VAML_CORE_EXPORT
SetResult Shape::set_stroke(std::shared_ptr<Brush> brush)
{
    ensure_shape_properties_registered();
    if (!brush)
        brush = default_black_brush();
    return Set(::vaml::ids::Shape::Stroke, Value::Brush(std::move(brush)));
}

VAML_CORE_EXPORT
std::shared_ptr<Brush> Shape::stroke() const
{
    const Value v = Get(::vaml::ids::Shape::Stroke);
    if (v.type() == ValueType::Brush)
        return v.get<std::shared_ptr<::vaml::Brush>>();
    return default_black_brush();
}

VAML_CORE_EXPORT
SetResult Shape::set_stroke_thickness(double value)
{
    ensure_shape_properties_registered();
    return Set(::vaml::ids::Shape::StrokeThickness, Value::Double(value));
}

VAML_CORE_EXPORT
double Shape::stroke_thickness() const
{
    return Get(::vaml::ids::Shape::StrokeThickness).get<double>();
}

VAML_CORE_EXPORT
SetResult Shape::set_stretch(::vaml::Stretch value)
{
    ensure_shape_properties_registered();
    return Set(::vaml::ids::Shape::Stretch, Value::Int32(static_cast<std::int32_t>(value)));
}

VAML_CORE_EXPORT
::vaml::Stretch Shape::stretch() const
{
    return static_cast<::vaml::Stretch>(Get(::vaml::ids::Shape::Stretch).get<int>());
}

// --- the stroke COSMETIC surface (Shape.cs:186-330) -------------------------
VAML_CORE_EXPORT
SetResult Shape::set_stroke_start_line_cap(PenLineCap value)
{
    ensure_shape_properties_registered();
    return Set(::vaml::ids::Shape::StrokeStartLineCap, Value::Int32(static_cast<std::int32_t>(value)));
}
VAML_CORE_EXPORT
PenLineCap Shape::stroke_start_line_cap() const
{
    return static_cast<PenLineCap>(Get(::vaml::ids::Shape::StrokeStartLineCap).get<int>());
}
VAML_CORE_EXPORT
SetResult Shape::set_stroke_end_line_cap(PenLineCap value)
{
    ensure_shape_properties_registered();
    return Set(::vaml::ids::Shape::StrokeEndLineCap, Value::Int32(static_cast<std::int32_t>(value)));
}
VAML_CORE_EXPORT
PenLineCap Shape::stroke_end_line_cap() const
{
    return static_cast<PenLineCap>(Get(::vaml::ids::Shape::StrokeEndLineCap).get<int>());
}
VAML_CORE_EXPORT
SetResult Shape::set_stroke_dash_cap(PenLineCap value)
{
    ensure_shape_properties_registered();
    return Set(::vaml::ids::Shape::StrokeDashCap, Value::Int32(static_cast<std::int32_t>(value)));
}
VAML_CORE_EXPORT
PenLineCap Shape::stroke_dash_cap() const
{
    return static_cast<PenLineCap>(Get(::vaml::ids::Shape::StrokeDashCap).get<int>());
}
VAML_CORE_EXPORT
SetResult Shape::set_stroke_line_join(PenLineJoin value)
{
    ensure_shape_properties_registered();
    return Set(::vaml::ids::Shape::StrokeLineJoin, Value::Int32(static_cast<std::int32_t>(value)));
}
VAML_CORE_EXPORT
PenLineJoin Shape::stroke_line_join() const
{
    return static_cast<PenLineJoin>(Get(::vaml::ids::Shape::StrokeLineJoin).get<int>());
}
VAML_CORE_EXPORT
SetResult Shape::set_stroke_miter_limit(double value)
{
    ensure_shape_properties_registered();
    return Set(::vaml::ids::Shape::StrokeMiterLimit, Value::Double(value));
}
VAML_CORE_EXPORT
double Shape::stroke_miter_limit() const
{
    return Get(::vaml::ids::Shape::StrokeMiterLimit).get<double>();
}
VAML_CORE_EXPORT
SetResult Shape::set_stroke_dash_offset(double value)
{
    ensure_shape_properties_registered();
    return Set(::vaml::ids::Shape::StrokeDashOffset, Value::Double(value));
}
VAML_CORE_EXPORT
double Shape::stroke_dash_offset() const
{
    return Get(::vaml::ids::Shape::StrokeDashOffset).get<double>();
}
VAML_CORE_EXPORT
SetResult Shape::set_stroke_dash_array(const DoubleCollection& value)
{
    ensure_shape_properties_registered();
    // The shared Object carrier, comma-separated (the Ticks precedent).
    std::string s;
    const auto& vals = value.values();
    for (std::size_t i = 0; i < vals.size(); ++i)
    {
        if (i != 0) { s.push_back(','); }
        s += std::to_string(vals[i]);
    }
    return Set(::vaml::ids::Shape::StrokeDashArray, Value::Object(std::move(s)));
}
VAML_CORE_EXPORT
DoubleCollection Shape::stroke_dash_array() const
{
    const Value v = Get(::vaml::ids::Shape::StrokeDashArray);
    std::vector<double> out;
    if (v.type() == ValueType::String || v.type() == ValueType::Object)
    {
        const std::string s = v.get<std::string>();
        std::string cur;
        for (const char ch : s)
        {
            if (ch == ',' || ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n')
            {
                if (!cur.empty()) { out.push_back(std::atof(cur.c_str())); cur.clear(); }
                continue;
            }
            cur.push_back(ch);
        }
        if (!cur.empty()) { out.push_back(std::atof(cur.c_str())); }
    }
    return DoubleCollection{ out };
}

VAML_CORE_EXPORT
std::shared_ptr<Geometry> Shape::rendered_geometry() const
{
    // WPF Shape.RenderedGeometry (Shape.cs:58-85): EnsureRenderedGeometry() then
    // the (possibly stretch-transformed) defining geometry. Vaml recomputes it per
    // query (the encoder rebuilds the item stream each render — no stale cache, the
    // observable output is the WPF result). When ArrangeOverride stored a stretch
    // matrix (Stretch != None), the matrix is applied to the geometry via the real
    // `Geometry.Transform` DP (WPF GenerateGeometry transforms the render geometry
    // by the stretch matrix), which the sink honours when rasterizing. The defining
    // geometry object is created fresh per query by the leaves, so setting its
    // Transform is per-instance safe (no shared mutation).
    std::shared_ptr<Geometry> geometry = defining_geometry();
    if (geometry && has_stretch_matrix_)
    {
        vaml::Matrix2D m;
        m.m11 = static_cast<float>(stretch_m11_);
        m.m12 = static_cast<float>(stretch_m12_);
        m.m21 = static_cast<float>(stretch_m21_);
        m.m22 = static_cast<float>(stretch_m22_);
        m.dx  = static_cast<float>(stretch_dx_);
        m.dy  = static_cast<float>(stretch_dy_);
        (void)geometry->set_transform(m);
    }
    return geometry;
}

VAML_CORE_EXPORT
vaml::Matrix2D Shape::geometry_transform() const
{
    // WPF Shape.GeometryTransform (Shape.cs:90-104): Identity unless the arrange
    // pass stored a stretch matrix (Stretch != None).
    if (!has_stretch_matrix_)
    {
        return vaml::Matrix2D::identity();
    }
    vaml::Matrix2D m;
    m.m11 = static_cast<float>(stretch_m11_);
    m.m12 = static_cast<float>(stretch_m12_);
    m.m21 = static_cast<float>(stretch_m21_);
    m.m22 = static_cast<float>(stretch_m22_);
    m.dx  = static_cast<float>(stretch_dx_);
    m.dy  = static_cast<float>(stretch_dy_);
    return m;
}

// --- WPF Shape.GetStretchMetrics (Shape.cs:234-333) ------------------------
VAML_CORE_EXPORT
Shape::StretchMetrics Shape::get_stretch_metrics(
    ::vaml::Stretch mode, double strokeThickness, const ::vaml::Size& availableSize,
    const ::vaml::Rect& geometryBounds) const
{
    StretchMetrics r;
    const bool boundsEmpty =
        (geometryBounds.width == 0.0f && geometryBounds.height == 0.0f);
    if (boundsEmpty)
    {
        r.xScale = r.yScale = 1.0;
        r.dX = r.dY = 0.0;
        r.width = r.height = 0.0f;
        return r;
    }
    const double gbW = static_cast<double>(geometryBounds.width);
    const double gbH = static_cast<double>(geometryBounds.height);
    const double gbL = static_cast<double>(geometryBounds.x);
    const double gbT = static_cast<double>(geometryBounds.y);
    const double margin = strokeThickness / 2.0;
    bool hasThinDimension = false;

    double xScale = std::max(static_cast<double>(availableSize.width) - strokeThickness, 0.0);
    double yScale = std::max(static_cast<double>(availableSize.height) - strokeThickness, 0.0);
    double dX = margin - gbL;
    double dY = margin - gbT;

    const double eps = std::numeric_limits<double>::epsilon();
    if (gbW > xScale * eps)
    {
        xScale /= gbW;
    }
    else
    {
        xScale = 1.0;
        if (gbW == 0.0) { hasThinDimension = true; }
    }
    if (gbH > yScale * eps)
    {
        yScale /= gbH;
    }
    else
    {
        yScale = 1.0;
        if (gbH == 0.0) { hasThinDimension = true; }
    }

    if (mode != ::vaml::Stretch::Fill && !hasThinDimension)
    {
        if (mode == ::vaml::Stretch::Uniform)
        {
            if (yScale > xScale) { yScale = xScale; }
            else                 { xScale = yScale; }
        }
        else // UniformToFill
        {
            if (xScale > yScale) { yScale = xScale; }
            else                 { xScale = yScale; }
        }
    }

    r.xScale = xScale;
    r.yScale = yScale;
    r.dX = dX;
    r.dY = dY;
    r.width  = static_cast<float>(gbW * xScale + strokeThickness);
    r.height = static_cast<float>(gbH * yScale + strokeThickness);
    return r;
}

VAML_CORE_EXPORT
double Shape::get_stroke_thickness() const
{
    // WPF Shape.GetStrokeThickness (Shape.cs:452-464).
    if (is_pen_noop())
    {
        return 0.0;
    }
    return std::abs(stroke_thickness());
}

VAML_CORE_EXPORT
void Shape::cache_defining_geometry()
{
    // WPF Shape.CacheDefiningGeometry (Shape.cs:509) — the base is a no-op; the
    // leaves (_rect owners) override it.
}

VAML_CORE_EXPORT
Size Shape::get_natural_size() const
{
    // WPF Shape.GetNaturalSize (Shape.cs:678-701): the defining geometry's render
    // bounds (stroked) -> { max(right,0), max(bottom,0) }. The base has no
    // defining geometry of its own, so a geometry-less base reports {0,0}.
    const std::shared_ptr<Geometry> geometry = defining_geometry();
    if (!geometry)
    {
        return Size{ 0.0f, 0.0f };
    }
    const Rect r = geometry->bounds();
    const float half = static_cast<float>(get_stroke_thickness()) * 0.5f;
    return Size{ std::max(0.0f, r.x + r.width + half),
                 std::max(0.0f, r.y + r.height + half) };
}

VAML_CORE_EXPORT
vaml::Rect Shape::get_defining_geometry_bounds() const
{
    // WPF Shape.GetDefiningGeometryBounds (Shape.cs:703-710) = DefiningGeometry.Bounds.
    const std::shared_ptr<Geometry> geometry = defining_geometry();
    if (!geometry)
    {
        return vaml::Rect{ 0.0f, 0.0f, 0.0f, 0.0f };
    }
    return geometry->bounds();
}

VAML_CORE_EXPORT
Size Shape::MeasureOverride(const Size& available)
{
    // WPF Shape.MeasureOverride (Shape.cs:351-378):
    //     CacheDefiningGeometry();
    //     Stretch.None -> GetNaturalSize()
    //     else         -> GetStretchedRenderSize(mode, GetStrokeThickness(), constraint,
    //                                            GetDefiningGeometryBounds())
    // GetNaturalSize is the geometry's (stroked) extent; the stretched case hands
    // the box to the S123 measure finalizer (the WPF stretch metrics live there).
    cache_defining_geometry();
    Size newSize;
    if (stretch() == ::vaml::Stretch::None)
    {
        newSize = get_natural_size();
    }
    else
    {
        // Stretch != None: WPF GetStretchedRenderSize -> GetStretchMetrics.
        const StretchMetrics m = get_stretch_metrics(
            stretch(), get_stroke_thickness(), available, get_defining_geometry_bounds());
        newSize = Size{ m.width, m.height };
    }
    // WPF Shape.cs:369-374 — a numerical error degrades to {0,0} (draw nothing).
    if (size_is_invalid_or_empty(newSize))
    {
        newSize = Size{ 0.0f, 0.0f };
    }
    return newSize;
}

VAML_CORE_EXPORT
Size Shape::ArrangeOverride(Size finalSize)
{
    // WPF Shape.ArrangeOverride (Shape.cs:383-405):
    //   Stretch.None -> StretchMatrixField.ClearValue; ResetRenderedGeometry(); newSize = finalSize
    //   else         -> GetStretchedRenderSizeAndSetStretchMatrix(...)
    Size newSize;
    if (stretch() == ::vaml::Stretch::None)
    {
        // StretchMatrixField.ClearValue(this) — identity, no stretch transform.
        has_stretch_matrix_ = false;
        rendered_empty_ = false;
        newSize = finalSize;
    }
    else
    {
        const StretchMetrics m = get_stretch_metrics(
            stretch(), get_stroke_thickness(), finalSize, get_defining_geometry_bounds());
        // GetStretchedRenderSizeAndSetStretchMatrix (Shape.cs:209-226):
        //   Matrix stretchMatrix = Identity;
        //   stretchMatrix.ScaleAt(xScale, yScale, bounds.X, bounds.Y);
        //   stretchMatrix.Translate(dX, dY);
        // The combined affine (scale-about-(bx,by) then translate):
        //   x' = xScale*x + bx*(1-xScale) + dX
        //   y' = yScale*y + by*(1-yScale) + dY
        const double bx = static_cast<double>(get_defining_geometry_bounds().x);
        const double by = static_cast<double>(get_defining_geometry_bounds().y);
        stretch_m11_ = m.xScale;
        stretch_m12_ = 0.0;
        stretch_m21_ = 0.0;
        stretch_m22_ = m.yScale;
        stretch_dx_ = bx * (1.0 - m.xScale) + m.dX;
        stretch_dy_ = by * (1.0 - m.yScale) + m.dY;
        has_stretch_matrix_ = true;
        rendered_empty_ = false;
        newSize = Size{ m.width, m.height };
    }
    // WPF Shape.cs:396-401 — a numerical error degrades to {0,0} + Geometry.Empty
    // (the shape draws nothing).
    if (size_is_invalid_or_empty(newSize))
    {
        newSize = Size{ 0.0f, 0.0f };
        rendered_empty_ = true;
    }
    return newSize;
}

// --- WPF Shape.SizeIsInvalidOrEmpty (Shape.cs:440-446) ---------------------
VAML_CORE_EXPORT
bool Shape::size_is_invalid_or_empty(const Size& size)
{
    return std::isnan(size.width) || std::isnan(size.height) ||
           (size.width == 0.0f && size.height == 0.0f);
}

// --- WPF Shape.IsDoubleFinite* (Shape.cs:520-535) --------------------------
VAML_CORE_EXPORT
bool Shape::is_double_finite_non_negative(double d)
{
    return !(std::isinf(d) || std::isnan(d) || d < 0.0);
}

VAML_CORE_EXPORT
bool Shape::is_double_finite(double d)
{
    return !(std::isinf(d) || std::isnan(d));
}

VAML_CORE_EXPORT
bool Shape::is_double_finite_or_nan(double d)
{
    return !std::isinf(d);
}

VAML_CORE_EXPORT
Size Shape::MeasureShape(const Size& available) const
{
    const float w = std::isfinite(available.width) && available.width > 0.0f ? std::min(available.width, available.width) : 0.0f;
    const float h = std::isfinite(available.height) && available.height > 0.0f ? std::min(available.height, available.height) : 0.0f;
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

VAML_CORE_EXPORT
std::shared_ptr<Geometry> Shape::defining_geometry() const
{
    // WPF Shape.DefiningGeometry is abstract; the base has no geometry of its
    // own. A leaf that overrides OnRender directly (Rectangle/Ellipse) never
    // consults this; a DefiningGeometry-based leaf (Path/Polygon/Polyline)
    // overrides it to yield its authored figure stream.
    return nullptr;
}

VAML_CORE_EXPORT
bool Shape::is_pen_noop() const
{
    // WPF Shape.IsPenNoOp (Shape.cs): `(Stroke == null) || IsNaN(t) || IsZero(t)`.
    // Shape.Stroke's default is now null (WPF-faithful, Shape.cs:StrokeProperty),
    // so BOTH the null-stroke and the non-positive-thickness discriminators apply
    // exactly as WPF: an unauthored Shape strokes nothing.
    if (!stroke())
    {
        return true;
    }
    const double t = stroke_thickness();
    return !(t > 0.0);
}

VAML_CORE_EXPORT
Pen Shape::get_pen() const
{
    // WPF Shape.GetPen (Shape.cs:468-508): null pen when IsPenNoOp, else a Pen
    // carrying |StrokeThickness| + Stroke + StartLineCap/EndLineCap/DashCap/
    // LineJoin/MiterLimit + the DashStyle (dashes + offset). Every cosmetic member
    // the WPF body assigns is assigned here.
    if (is_pen_noop())
    {
        return Pen{};   // null-brush pen => DrawGeometry strokes nothing
    }
    Pen pen(stroke(), std::abs(stroke_thickness()));
    pen.set_start_line_cap(stroke_start_line_cap());
    pen.set_end_line_cap(stroke_end_line_cap());
    pen.set_dash_cap(stroke_dash_cap());
    pen.set_line_join(stroke_line_join());
    pen.set_miter_limit(stroke_miter_limit());
    const DoubleCollection dashes = stroke_dash_array();
    const double dashOffset = stroke_dash_offset();
    if (dashes.count() > 0 || dashOffset != 0.0)
    {
        pen.set_dash_array(dashes.values());
        pen.set_dash_offset(dashOffset);
    }
    return pen;
}

VAML_CORE_EXPORT
void Shape::OnRender(DrawingContext& drawingContext)
{
    // WPF Shape.OnRender (Shape.cs):
    //     EnsureRenderedGeometry();
    //     if (_renderedGeometry != Geometry.Empty)
    //         drawingContext.DrawGeometry(Fill, GetPen(), _renderedGeometry);
    // The rendered geometry is recomputed from DefiningGeometry each render (the
    // encoder rebuilds the DrawItem stream from scratch, so the observable output
    // is identical to WPF's retained cache; no stale _renderedGeometry state).
    // Geometry.Empty (WPF Shape.cs:396-401 degrade) draws nothing.
    if (rendered_empty_)
    {
        return;
    }
    const std::shared_ptr<Geometry> geometry = rendered_geometry();
    if (!geometry)
    {
        return;
    }
    const Rect bounds = geometry->bounds();
    if (bounds.width <= 0.0f && bounds.height <= 0.0f)
    {
        return;   // Geometry.Empty: nothing to draw
    }
    drawingContext.DrawGeometry(fill().get(), get_pen(), *geometry);
}

} // namespace vaml
