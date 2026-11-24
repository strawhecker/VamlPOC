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
ContextMenu::ContextMenu()
{
    ensure_contextmenu_properties_registered();
}

VAML_CORE_EXPORT
SetResult ContextMenu::set_is_open(bool value)
{
    const bool old = Get(PropertyId::of("IsOpen","ContextMenu")).get<int>() != 0;
    const SetResult r = Set(PropertyId::of("IsOpen","ContextMenu"), Value::Int32(value ? 1 : 0));
    if (r == vaml::SetResult::APPLIED && old != value)
    {
        apply_open(value);
    }
    return r;
}

VAML_CORE_EXPORT
bool ContextMenu::is_open() const
{
    return Get(PropertyId::of("IsOpen","ContextMenu")).get<int>() != 0;
}

VAML_CORE_EXPORT
SetResult ContextMenu::set_placement(std::int32_t value)
{
    return Set(PropertyId::of("Placement","ContextMenu"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t ContextMenu::placement() const
{
    return Get(PropertyId::of("Placement","ContextMenu")).get<int>();
}

VAML_CORE_EXPORT
void ContextMenu::set_placement_target(UIElement* target)
{
    placementTarget_ = target;
}

VAML_CORE_EXPORT
UIElement* ContextMenu::placement_target() const noexcept
{
    return placementTarget_;
}

VAML_CORE_EXPORT
SetResult ContextMenu::set_horizontal_offset(double value)
{
    return Set(PropertyId::of("HorizontalOffset","ContextMenu"), Value::Double(value));
}

VAML_CORE_EXPORT
double ContextMenu::horizontal_offset() const
{
    return Get(PropertyId::of("HorizontalOffset","ContextMenu")).get<double>();
}

VAML_CORE_EXPORT
SetResult ContextMenu::set_vertical_offset(double value)
{
    return Set(PropertyId::of("VerticalOffset","ContextMenu"), Value::Double(value));
}

VAML_CORE_EXPORT
double ContextMenu::vertical_offset() const
{
    return Get(PropertyId::of("VerticalOffset","ContextMenu")).get<double>();
}

VAML_CORE_EXPORT
bool ContextMenu::open(bool value)
{
    (void)set_is_open(value);
    return is_open();
}

VAML_CORE_EXPORT
void ContextMenu::apply_open(bool value)
{
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    if (value)
    {
        onOpened_.fire();
        RaiseEvent(vaml::RoutedEvent::registered("Opened", RouteEventDirection::Bubble), args);
    }
    else
    {
        onClosed_.fire();
        RaiseEvent(vaml::RoutedEvent::registered("Closed", RouteEventDirection::Bubble), args);
    }
}

VAML_CORE_EXPORT
void ContextMenu::add_item(std::unique_ptr<MenuItem> item)
{
    add_child(std::move(item));
}

VAML_CORE_EXPORT
std::size_t ContextMenu::item_count() const noexcept
{
    return child_count();
}

VAML_CORE_EXPORT
Size ContextMenu::MeasureOverride(const Size& available)
{
    float w = 120.0f;
    float h = 60.0f;
    if (child_count() > 0)
    {
        float ch = 0.0f;
        for (std::size_t i = 0; i < child_count(); ++i)
        {
            UIElement* c = child_at(i);
            c->Measure(Size{ std::isfinite(available.width) && available.width > 0.0f ? available.width : 120.0f, 22.0f });
            ch += c->desired_size().height;
            w = std::max(w, c->desired_size().width);
        }
        h = std::max(h, ch);
    }
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
