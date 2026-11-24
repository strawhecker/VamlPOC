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
Rectangle::Rectangle()
{
    ensure_rectangle_properties_registered();
}

VAML_CORE_EXPORT
SetResult Rectangle::set_fill(std::shared_ptr<Brush> brush)
{
    if (!brush)
        brush = default_black_brush();
    return Set(PropertyId::of("Fill","Rectangle"), Value::Brush(std::move(brush)));
}

VAML_CORE_EXPORT
std::shared_ptr<Brush> Rectangle::fill() const
{
    const Value v = Get(PropertyId::of("Fill","Rectangle"));
    if (v.type() == ValueType::Brush)
        return v.get<std::shared_ptr<::vaml::Brush>>();
    return default_black_brush();
}

VAML_CORE_EXPORT
SetResult Rectangle::set_stroke(std::shared_ptr<Brush> brush)
{
    if (!brush)
        brush = default_black_brush();
    return Set(PropertyId::of("Stroke","Rectangle"), Value::Brush(std::move(brush)));
}

VAML_CORE_EXPORT
std::shared_ptr<Brush> Rectangle::stroke() const
{
    const Value v = Get(PropertyId::of("Stroke","Rectangle"));
    if (v.type() == ValueType::Brush)
        return v.get<std::shared_ptr<::vaml::Brush>>();
    return default_black_brush();
}

VAML_CORE_EXPORT
SetResult Rectangle::set_stroke_thickness(double value)
{
    return Set(PropertyId::of("StrokeThickness","Rectangle"), Value::Double(value));
}

VAML_CORE_EXPORT
double Rectangle::stroke_thickness() const
{
    return Get(PropertyId::of("StrokeThickness","Rectangle")).get<double>();
}

VAML_CORE_EXPORT
Size Rectangle::MeasureOverride(const Size& available)
{
    // The S482 Rectangle measure: a nominal intrinsic box. The base S123
    // reconciler applies the WPF-style Width/Height (auto/NaN) + the
    // stretch-vs-wrap rule, so a bounded offer stretches a default-Stretch
    // Rectangle. The fill/stroke render is the classifier (Solid).
    const float w = available.width > 0.0f ? std::min(available.width, 200.0f) : 0.0f;
    const float h = available.height > 0.0f ? std::min(available.height, 120.0f) : 0.0f;
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
