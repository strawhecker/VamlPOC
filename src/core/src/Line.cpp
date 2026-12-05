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
#include "vaml/core/DrawingContext.h"    // S1591 D7 — Pen / DrawingContext (Line.OnRender)
#include "vaml/core/Viewport3D.h"        // 11n-5 — the 3D scene root + camera family
#include "vaml/core/Geometry3D.h"        // 11n-5 — Geometry3D / MeshGeometry3D
#include "vaml/core/Model3D.h"           // 11n-5 — Model3D / GeometryModel3D / Model3DGroup
#include "vaml/core/Visual3D.h"          // 11n-5 — Visual3D / ModelVisual3D
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/ElementFactoryRegistry.h"
#include "vaml/core/FocusManager.h"      // S325/S402 — KeyCode (the TextBox edits on)
#include "vaml/core/Geometry.h"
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
#include <string>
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
Line::Line()
{
    ensure_line_properties_registered();
}

// S1591 shape band de-duplication: Fill / Stroke / StrokeThickness accessors are
// INHERITED from Shape (WPF Line.cs declares only X1/Y1/X2/Y2). Only the Line
// endpoint accessors remain here.

VAML_CORE_EXPORT
SetResult Line::set_x1(double value) { return Set(::vaml::ids::Line::X1, Value::Double(value)); }
VAML_CORE_EXPORT
double Line::x1() const { return Get(::vaml::ids::Line::X1).get<double>(); }
VAML_CORE_EXPORT
SetResult Line::set_y1(double value) { return Set(::vaml::ids::Line::Y1, Value::Double(value)); }
VAML_CORE_EXPORT
double Line::y1() const { return Get(::vaml::ids::Line::Y1).get<double>(); }
VAML_CORE_EXPORT
SetResult Line::set_x2(double value) { return Set(::vaml::ids::Line::X2, Value::Double(value)); }
VAML_CORE_EXPORT
double Line::x2() const { return Get(::vaml::ids::Line::X2).get<double>(); }
VAML_CORE_EXPORT
SetResult Line::set_y2(double value) { return Set(::vaml::ids::Line::Y2, Value::Double(value)); }
VAML_CORE_EXPORT
double Line::y2() const { return Get(::vaml::ids::Line::Y2).get<double>(); }

VAML_CORE_EXPORT
std::shared_ptr<Geometry> Line::defining_geometry() const
{
    // WPF Line.DefiningGeometry (Line.cs): `_lineGeometry`, built by
    // CacheDefiningGeometry as `new LineGeometry(new Point(X1, Y1), new
    // Point(X2, Y2))`. A Line has no interior — Shape.OnRender strokes the
    // geometry with GetPen() and Fill is null (Shape.Fill default). VAML has no
    // dedicated LineGeometry leaf, so the SAME single path parser builds the
    // equivalent open segment (`M x1,y1 L x2,y2`). A zero-length line (both
    // endpoints coincide) is Geometry.Empty — return nullptr so Shape.OnRender's
    // Geometry.Empty guard records nothing (WPF-faithful; the prior code used an
    // explicit `ax==bx && ay==by` early return in the divergent OnRender).
    const double ax = x1(), ay = y1(), bx = x2(), by = y2();
    if (ax == bx && ay == by)
        return nullptr;

    std::string figures = "M " + std::to_string(ax) + "," + std::to_string(ay)
                        + " L " + std::to_string(bx) + "," + std::to_string(by);
    auto geometry = std::make_shared<PathGeometry>();
    (void)geometry->set_figures(figures);
    return geometry;
}

VAML_CORE_EXPORT
Size Line::MeasureOverride(const Size& available)
{
    // A Line renders as a thin stroke rect along its axis: default a rule at
    // the offered width with the stroke-thickness cross extent (a zero-length
    // Line -> degenerate, skipped by the classifier). The base S123 reconciler
    // applies the WPF-style Width/Height + stretch-vs-wrap.
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 100.0f;
    const float h = static_cast<float>(stroke_thickness() > 0.0 ? stroke_thickness() : 1.0);
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
