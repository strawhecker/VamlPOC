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
RepeatButton::RepeatButton()
{
    ensure_repeatbutton_properties_registered();
}

VAML_CORE_EXPORT
bool RepeatButton::raise_click()
{
    // ButtonBase-faithful Click raise (the S401 Button precedent; no IsEnabled
    // gate on a RepeatButton at 11k-2 — the ButtonBase IsEnabled is 11k-11).
    // ICommandSource: execute the Command (CanExecute-gated) on invoke, then
    // raise the bubbling Click (WPF ButtonBase.OnClick).
    if (vaml::ICommand* cmd = source_command())
    {
        if (cmd->CanExecute(source_command_parameter()))
        {
            cmd->Execute(source_command_parameter());
        }
    }
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(vaml::ClickEvent(), args);
    return args.handled;
}

VAML_CORE_EXPORT
vaml::ICommand* RepeatButton::source_command() const noexcept { return command(); }

VAML_CORE_EXPORT
vaml::Value RepeatButton::source_command_parameter() const
{
    return command_parameter();
}

VAML_CORE_EXPORT
DependencyObject* RepeatButton::source_command_target() const noexcept
{
    const Value v = Get(PropertyId::of("CommandTarget","RepeatButton"));
    return v.isNull() ? nullptr : static_cast<DependencyObject*>(v.get<void*>());
}

VAML_CORE_EXPORT
SetResult RepeatButton::set_command(vaml::ICommand* cmd)
{
    return Set(PropertyId::of("Command","RepeatButton"), Value::UntypedPtr(cmd));
}

VAML_CORE_EXPORT
vaml::ICommand* RepeatButton::command() const noexcept
{
    const Value v = Get(PropertyId::of("Command","RepeatButton"));
    return v.isNull() ? nullptr : static_cast<vaml::ICommand*>(v.get<void*>());
}

VAML_CORE_EXPORT
SetResult RepeatButton::set_command_parameter(vaml::Value value)
{
    if (value.type() == vaml::ValueType::String)
        return Set(PropertyId::of("CommandParameter","RepeatButton"), value);
    return Set(PropertyId::of("CommandParameter","RepeatButton"),
               vaml::Value::String(std::string{}));
}

VAML_CORE_EXPORT
vaml::Value RepeatButton::command_parameter() const
{
    return Get(PropertyId::of("CommandParameter","RepeatButton"));
}

VAML_CORE_EXPORT
SetResult RepeatButton::set_delay(std::int32_t v)
{
    return Set(PropertyId::of("Delay", "RepeatButton"), Value::Int32(v));
}

VAML_CORE_EXPORT
std::int32_t RepeatButton::delay() const
{
    return Get(PropertyId::of("Delay", "RepeatButton")).get<std::int32_t>();
}

VAML_CORE_EXPORT
SetResult RepeatButton::set_interval(std::int32_t v)
{
    return Set(PropertyId::of("Interval", "RepeatButton"), Value::Int32(v));
}

VAML_CORE_EXPORT
std::int32_t RepeatButton::interval() const
{
    return Get(PropertyId::of("Interval", "RepeatButton")).get<std::int32_t>();
}

VAML_CORE_EXPORT
SetResult RepeatButton::set_is_pressed(bool value)
{
    return Set(PropertyId::of("IsPressed", "RepeatButton"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool RepeatButton::is_pressed() const
{
    return Get(PropertyId::of("IsPressed", "RepeatButton")).get<int>() != 0;
}

VAML_CORE_EXPORT
Size RepeatButton::MeasureOverride(const Size& available)
{
    // 11k-2 real RepeatButton algorithm: a bounded default button box (its
    // nominal slot); the S123 finalizer applies the stretch-vs-wrap.
    const float w = (std::isfinite(available.width) && available.width > 0.0f ? available.width : 20.0f);
    const float h = (std::isfinite(available.height) && available.height > 0.0f ? available.height : 16.0f);
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
