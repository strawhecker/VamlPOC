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
ScrollBar::ScrollBar()
{
    ensure_scrollbar_properties_registered();
}

VAML_CORE_EXPORT
SetResult ScrollBar::set_value(double v)
{
    // Clamp to [Minimum, Maximum], mirrored from the S403 Slider; a real change
    // raises the "Scroll" change.
    const double lo = std::min(minimum(), maximum());
    const double hi = std::max(minimum(), maximum());
    const double clamped = std::clamp(v, lo, hi);
    const double old = Get(PropertyId::of("Value", "ScrollBar")).get<double>();
    if (old == clamped)
        return vaml::SetResult::NO_CHANGE;
    const SetResult r = Set(PropertyId::of("Value", "ScrollBar"), Value::Double(clamped));
    if (r == vaml::SetResult::APPLIED)
        apply_change(clamped);
    return r;
}

VAML_CORE_EXPORT
double ScrollBar::value() const
{
    return Get(PropertyId::of("Value", "ScrollBar")).get<double>();
}

VAML_CORE_EXPORT
SetResult ScrollBar::set_minimum(double v)
{
    return Set(PropertyId::of("Minimum", "ScrollBar"), Value::Double(v));
}

VAML_CORE_EXPORT
double ScrollBar::minimum() const
{
    return Get(PropertyId::of("Minimum", "ScrollBar")).get<double>();
}

VAML_CORE_EXPORT
SetResult ScrollBar::set_maximum(double v)
{
    return Set(PropertyId::of("Maximum", "ScrollBar"), Value::Double(v));
}

VAML_CORE_EXPORT
double ScrollBar::maximum() const
{
    return Get(PropertyId::of("Maximum", "ScrollBar")).get<double>();
}

VAML_CORE_EXPORT
SetResult ScrollBar::set_orientation(Orientation o)
{
    // Reuses the SHARED GLOBAL bare "Orientation" property (StackPanel-owner;
    // see register_scrollbar_properties — no ScrollBar.Orientation registration).
    return Set(PropertyId::of("Orientation", "StackPanel"),
               Value::Int32(static_cast<std::int32_t>(o)));
}

VAML_CORE_EXPORT
Orientation ScrollBar::orientation() const
{
    return static_cast<Orientation>(Get(PropertyId::of("Orientation", "StackPanel")).get<std::int32_t>());
}

VAML_CORE_EXPORT
SetResult ScrollBar::set_viewport_size(double v)
{
    return Set(PropertyId::of("ViewportSize", "ScrollBar"), Value::Double(v));
}

VAML_CORE_EXPORT
double ScrollBar::viewport_size() const
{
    return Get(PropertyId::of("ViewportSize", "ScrollBar")).get<double>();
}

VAML_CORE_EXPORT
void ScrollBar::apply_change(double newValue)
{
    (void)newValue; // the routed scroll is the notification; the Value is the DP's current
    // The "Scroll" routed change: fire the Signal + raise the BUBBLING
    // "Scroll" routed event (source==this) — the ScrollViewer chrome consumes.
    onScrollChanged_.fire();
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(vaml::RoutedEvent::registered("Scroll", vaml::RouteEventDirection::Bubble),
               args);
}

VAML_CORE_EXPORT
double ScrollBar::set_value_from_ratio(double ratio)
{
    // Ratio in [0,1] along the track -> Value (clamped + min/max-stretched);
    // raises the "Scroll" change. Returns the new Value.
    const double r = std::clamp(ratio, 0.0, 1.0);
    const double lo = std::min(minimum(), maximum());
    const double hi = std::max(minimum(), maximum());
    const double v = lo + r * (hi - lo);
    (void)set_value(v);
    return value();
}

VAML_CORE_EXPORT
Size ScrollBar::MeasureOverride(const Size& available)
{
    // 11k-2 real ScrollBar algorithm: a default track box (the scrollbar slot).
    // Vertical default (a narrow column); a horizontal scrollbar is a strip.
    // The S123 finalizer applies the stretch-vs-wrap.
    if (orientation() == Orientation::Horizontal)
    {
        const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 100.0f;
        const float h = std::isfinite(available.height) && available.height > 0.0f ? available.height : 14.0f;
        return Size{ std::max(0.0f, w), std::max(0.0f, h) };
    }
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 14.0f;
    const float h = std::isfinite(available.height) && available.height > 0.0f ? available.height : 100.0f;
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
