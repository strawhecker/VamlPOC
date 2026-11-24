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
ProgressBar::ProgressBar()
{
    ensure_progressbar_properties_registered();
}

VAML_CORE_EXPORT
SetResult ProgressBar::set_value(double v)
{
    const double lo = std::min(minimum(), maximum());
    const double hi = std::max(minimum(), maximum());
    const double clamped = std::clamp(v, lo, hi);
    const double old = Get(PropertyId::of("Value","ProgressBar")).get<double>();
    if (old == clamped)
        return vaml::SetResult::NO_CHANGE;
    const SetResult r = Set(PropertyId::of("Value","ProgressBar"), Value::Double(clamped));
    if (r == vaml::SetResult::APPLIED)
        apply_change(clamped);
    return r;
}

VAML_CORE_EXPORT
double ProgressBar::value() const
{
    return Get(PropertyId::of("Value","ProgressBar")).get<double>();
}

VAML_CORE_EXPORT
SetResult ProgressBar::set_minimum(double v)
{
    return Set(PropertyId::of("Minimum","ProgressBar"), Value::Double(v));
}

VAML_CORE_EXPORT
double ProgressBar::minimum() const
{
    return Get(PropertyId::of("Minimum","ProgressBar")).get<double>();
}

VAML_CORE_EXPORT
SetResult ProgressBar::set_maximum(double v)
{
    return Set(PropertyId::of("Maximum","ProgressBar"), Value::Double(v));
}

VAML_CORE_EXPORT
double ProgressBar::maximum() const
{
    return Get(PropertyId::of("Maximum","ProgressBar")).get<double>();
}

VAML_CORE_EXPORT
void ProgressBar::apply_change(double newValue)
{
    (void)newValue; // the routed change is the notification; the DP holds the value
    // The S484 "routed change event": fire the Signal + raise the BUBBLING
    // "ValueChanged" routed event (source==this). Mirrors the S403 Slider.
    onValueChanged_.fire();
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(vaml::RoutedEvent::registered("ValueChanged", vaml::RouteEventDirection::Bubble),
               args);
}

VAML_CORE_EXPORT
Size ProgressBar::MeasureOverride(const Size& available)
{
    // The S484 real ProgressBar algorithm: a bounded horizontal track box (the
    // S123 finalizer applies the stretch-vs-wrap). The determinate fill is the
    // classifier (Solid) at the arranged rect.
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 120.0f;
    const float h = std::isfinite(available.height) && available.height > 0.0f ? available.height : 12.0f;
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
