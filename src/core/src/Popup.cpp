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
Popup::Popup()
{
    ensure_popup_properties_registered();
}

VAML_CORE_EXPORT
SetResult Popup::set_is_open(bool value)
{
    return Set(PropertyId::of("IsOpen","Popup"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool Popup::is_open() const
{
    return Get(PropertyId::of("IsOpen","Popup")).get<int>() != 0;
}

VAML_CORE_EXPORT
SetResult Popup::set_placement(std::int32_t value)
{
    return Set(PropertyId::of("Placement","Popup"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t Popup::placement() const
{
    return Get(PropertyId::of("Placement","Popup")).get<int>();
}

VAML_CORE_EXPORT
SetResult Popup::set_horizontal_offset(double value)
{
    return Set(PropertyId::of("HorizontalOffset","Popup"), Value::Double(value));
}

VAML_CORE_EXPORT
double Popup::horizontal_offset() const
{
    return Get(PropertyId::of("HorizontalOffset","Popup")).get<double>();
}

VAML_CORE_EXPORT
SetResult Popup::set_vertical_offset(double value)
{
    return Set(PropertyId::of("VerticalOffset","Popup"), Value::Double(value));
}

VAML_CORE_EXPORT
double Popup::vertical_offset() const
{
    return Get(PropertyId::of("VerticalOffset","Popup")).get<double>();
}

VAML_CORE_EXPORT
SetResult Popup::set_stays_open(bool value)
{
    return Set(PropertyId::of("StaysOpen","Popup"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool Popup::stays_open() const
{
    return Get(PropertyId::of("StaysOpen","Popup")).get<int>() != 0;
}

VAML_CORE_EXPORT
bool Popup::open(bool value)
{
    requested_ = value;
    (void)set_is_open(value);
    if (value)
    {
        applied_ = true;
        onOpened_.fire();
        vaml::RoutedEventArgs args;
        args.source = this;
        args.originalSource = this;
        RaiseEvent(vaml::RoutedEvent::registered("Opened", RouteEventDirection::Bubble), args);
    }
    else
    {
        applied_ = false;
        onClosed_.fire();
        vaml::RoutedEventArgs args;
        args.source = this;
        args.originalSource = this;
        RaiseEvent(vaml::RoutedEvent::registered("Closed", RouteEventDirection::Bubble), args);
    }
    return requested_;
}

VAML_CORE_EXPORT
bool Popup::visible() const
{
    return applied_ && is_open();
}

VAML_CORE_EXPORT
void Popup::set_content(std::unique_ptr<UIElement> child)
{
    if (!child)
    {
        InvalidateMeasure();
        InvalidateArrange();
        return;
    }
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }
    content_ = nullptr;
    UIElement* raw = child.get();
    add_child(std::move(child));
    content_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}

VAML_CORE_EXPORT
UIElement* Popup::content() const noexcept
{
    return content_;
}

VAML_CORE_EXPORT
Size Popup::MeasureOverride(const Size& available)
{
    if (content_)
        content_->Measure(available);
    const float cw = content_ ? content_->desired_size().width : 160.0f;
    const float ch = content_ ? content_->desired_size().height : 40.0f;
    return Size{ std::max(0.0f, cw), std::max(0.0f, ch) };
}

} // namespace vaml
