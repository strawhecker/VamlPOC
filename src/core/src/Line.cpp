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
Line::Line()
{
    ensure_line_properties_registered();
}

VAML_CORE_EXPORT
SetResult Line::set_fill(std::shared_ptr<Brush> brush)
{
    if (!brush)
        brush = default_black_brush();
    return Set(PropertyId::of("Fill","Line"), Value::Brush(std::move(brush)));
}

VAML_CORE_EXPORT
std::shared_ptr<Brush> Line::fill() const
{
    const Value v = Get(PropertyId::of("Fill","Line"));
    if (v.type() == ValueType::Brush)
        return v.get<std::shared_ptr<::vaml::Brush>>();
    return default_black_brush();
}

VAML_CORE_EXPORT
SetResult Line::set_stroke(std::shared_ptr<Brush> brush)
{
    if (!brush)
        brush = default_black_brush();
    return Set(PropertyId::of("Stroke","Line"), Value::Brush(std::move(brush)));
}

VAML_CORE_EXPORT
std::shared_ptr<Brush> Line::stroke() const
{
    const Value v = Get(PropertyId::of("Stroke","Line"));
    if (v.type() == ValueType::Brush)
        return v.get<std::shared_ptr<::vaml::Brush>>();
    return default_black_brush();
}

VAML_CORE_EXPORT
SetResult Line::set_stroke_thickness(double value)
{
    return Set(PropertyId::of("StrokeThickness","Line"), Value::Double(value));
}

VAML_CORE_EXPORT
double Line::stroke_thickness() const
{
    return Get(PropertyId::of("StrokeThickness","Line")).get<double>();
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
