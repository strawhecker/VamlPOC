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
Slider::Slider()
{
    ensure_slider_properties_registered();
    // S1504-C — per-TYPE Maximum default 10.0 (WPF Slider.cs:56 OverrideMetadata).
    override_rangebase_maximum(*this, 10.0);
}

VAML_CORE_EXPORT
SetResult Slider::set_value(double v)
{
    // S1504-D — COERCE IS THE SINGLE CLAMP AUTHORITY: pass the RAW value; the
    // RangeBase Value CoerceValueCallback (ConstrainToRange) clamps against the
    // live [Minimum,Maximum] inside Set(). No second manual clamp path here.
    const SetResult r = Set(PropertyId::of("Value","RangeBase"), Value::Double(v));
    if (r == vaml::SetResult::APPLIED)
        apply_change(value());
    return r;
}

VAML_CORE_EXPORT
double Slider::value() const
{
    return Get(PropertyId::of("Value","RangeBase")).get<double>();
}

VAML_CORE_EXPORT
SetResult Slider::set_minimum(double v)
{
    return Set(PropertyId::of("Minimum","RangeBase"), Value::Double(v));
}

VAML_CORE_EXPORT
double Slider::minimum() const
{
    return Get(PropertyId::of("Minimum","RangeBase")).get<double>();
}

VAML_CORE_EXPORT
SetResult Slider::set_maximum(double v)
{
    return Set(PropertyId::of("Maximum","RangeBase"), Value::Double(v));
}

VAML_CORE_EXPORT
double Slider::maximum() const
{
    return Get(PropertyId::of("Maximum","RangeBase")).get<double>();
}

VAML_CORE_EXPORT
void Slider::apply_change(double newValue)
{
    (void)newValue; // the routed change is the notification; the new value is the DP's current
    // The S403 "routed change event": fire the Signal + raise the BUBBLING
    // "ValueChanged" routed event (source==this). A handler may observe the
    // change; the two-way binding (S244) also writes the new Value to the VM
    // (a real DP change already armed it).
    onValueChanged_.fire();
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    // S1504-D — the ROUTED event carries its WPF name "ValueChanged" (the original
    // `"\1"` octet-escape literal was a defect: `AddHandler(RoutedEvent::registered(
    // "ValueChanged",...))` on a Slider could never observe it). RangeBase.cs:44
    // registered the BUBBLING "ValueChanged" routed event on the base owner.
    RaiseEvent(vaml::RoutedEvent::registered("ValueChanged", vaml::RouteEventDirection::Bubble),
               args);
}

VAML_CORE_EXPORT
double Slider::set_value_from_ratio(double ratio)
{
    // Ratio in [0,1] along the track -> Value = Minimum + ratio*(Max-Min),
    // clamped (a ratio outside [0,1] clamps). Raises the change.
    const double r = std::clamp(ratio, 0.0, 1.0);
    const double lo = std::min(minimum(), maximum());
    const double hi = std::max(minimum(), maximum());
    const double v = lo + r * (hi - lo);
    (void)set_value(v);
    return value();
}

VAML_CORE_EXPORT
Size Slider::MeasureOverride(const Size& available)
{
    // The S403 real Slider algorithm: the default track box at the arranged
    // extent; the S123 finalizer applies the stretch-vs-wrap. The rendered
    // track + thumb is the vulkan classifier (deferred to S409_1).
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 100.0f;
    const float h = std::isfinite(available.height) && available.height > 0.0f ? available.height : 8.0f;
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
