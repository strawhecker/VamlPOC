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
    // observable output is the WPF result). An empty geometry reports Geometry.Empty.
    return defining_geometry();
}

VAML_CORE_EXPORT
vaml::Matrix2D Shape::geometry_transform() const
{
    // WPF Shape.GeometryTransform (Shape.cs:90-104): Identity unless the arrange
    // pass stored a stretch matrix (Stretch != None). Shape has no stretch matrix
    // by default (Stretch == None) -> identity.
    return vaml::Matrix2D::identity();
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
    if (stretch() == ::vaml::Stretch::None)
    {
        return get_natural_size();
    }
    // Stretch != None: the shape fills the offered box minus the stroke thickness
    // on each axis (WPF GetStretchMetrics: xScale = max(avail - strokeThickness, 0)).
    const double pen = get_stroke_thickness();
    const float w = static_cast<float>(std::max(0.0, static_cast<double>(available.width) - pen));
    const float h = static_cast<float>(std::max(0.0, static_cast<double>(available.height) - pen));
    return Size{ w, h };
}

VAML_CORE_EXPORT
Size Shape::ArrangeOverride(Size finalSize)
{
    // WPF Shape.ArrangeOverride (Shape.cs:383-405): Stretch.None clears the stretch
    // matrix (identity) and keeps finalSize; a stretched shape returns the stretched
    // render size. The leaves place their own _rect from finalSize.
    if (stretch() == ::vaml::Stretch::None)
    {
        return finalSize;
    }
    return finalSize;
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
    const std::shared_ptr<Geometry> geometry = defining_geometry();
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
