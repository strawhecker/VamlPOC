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
#include <limits>
#include <utility>
#include <vector>

#include <algorithm>
#include <cmath>
#include <cstddef>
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
    // WPF Shape.GetPen (Shape.cs): a null pen when IsPenNoOp, else a Pen with
    // |StrokeThickness| and the Stroke brush. (The cap/join/dash sub-properties
    // land with their DPs at the shape translation's own step; the observable
    // fill+stroke contract is preserved.)
    if (is_pen_noop())
    {
        return Pen{};   // null-brush pen => DrawGeometry strokes nothing
    }
    return Pen(stroke(), std::abs(stroke_thickness()));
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
