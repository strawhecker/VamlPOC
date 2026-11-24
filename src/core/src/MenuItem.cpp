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
MenuItem::MenuItem()
{
    ensure_menuitem_properties_registered();
    (void)vaml::ClickEvent(); // ensure the shared Click identity is registered
}

VAML_CORE_EXPORT
SetResult MenuItem::set_header(std::string value)
{
    return Set(PropertyId::of("Header","MenuItem"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string MenuItem::header() const
{
    return Get(PropertyId::of("Header","MenuItem")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult MenuItem::set_command(std::string value)
{
    return Set(PropertyId::of("Command","MenuItem"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string MenuItem::command() const
{
    return Get(PropertyId::of("Command","MenuItem")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult MenuItem::set_command_parameter(std::string value)
{
    return Set(PropertyId::of("CommandParameter","MenuItem"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string MenuItem::command_parameter() const
{
    return Get(PropertyId::of("CommandParameter","MenuItem")).get<std::string>();
}

VAML_CORE_EXPORT
vaml::ICommand* MenuItem::source_command() const noexcept { return command_object(); }

VAML_CORE_EXPORT
vaml::Value MenuItem::source_command_parameter() const
{
    return Get(PropertyId::of("CommandParameterObject","MenuItem"));
}

VAML_CORE_EXPORT
DependencyObject* MenuItem::source_command_target() const noexcept
{
    const Value v = Get(PropertyId::of("CommandTarget","MenuItem"));
    return v.isNull() ? nullptr : static_cast<DependencyObject*>(v.get<void*>());
}

VAML_CORE_EXPORT
SetResult MenuItem::set_command_object(vaml::ICommand* cmd)
{
    return Set(PropertyId::of("CommandObject","MenuItem"), Value::UntypedPtr(cmd));
}

VAML_CORE_EXPORT
vaml::ICommand* MenuItem::command_object() const noexcept
{
    const Value v = Get(PropertyId::of("CommandObject","MenuItem"));
    return v.isNull() ? nullptr : static_cast<vaml::ICommand*>(v.get<void*>());
}

VAML_CORE_EXPORT
SetResult MenuItem::set_command_parameter_object(vaml::Value value)
{
    if (value.type() == vaml::ValueType::String)
        return Set(PropertyId::of("CommandParameterObject","MenuItem"), value);
    return Set(PropertyId::of("CommandParameterObject","MenuItem"),
               vaml::Value::String(std::string{}));
}

VAML_CORE_EXPORT
SetResult MenuItem::set_is_checkable(bool value)
{
    return Set(PropertyId::of("IsCheckable","MenuItem"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool MenuItem::is_checkable() const
{
    return Get(PropertyId::of("IsCheckable","MenuItem")).get<int>() != 0;
}

VAML_CORE_EXPORT
SetResult MenuItem::set_is_checked(bool value)
{
    return Set(PropertyId::of("IsChecked","MenuItem"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool MenuItem::is_checked() const
{
    return Get(PropertyId::of("IsChecked","MenuItem")).get<int>() != 0;
}

VAML_CORE_EXPORT
SetResult MenuItem::set_is_submenu_open(bool value)
{
    return Set(PropertyId::of("IsSubmenuOpen","MenuItem"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool MenuItem::is_submenu_open() const
{
    return Get(PropertyId::of("IsSubmenuOpen","MenuItem")).get<int>() != 0;
}

VAML_CORE_EXPORT
SetResult MenuItem::set_role(std::int32_t value)
{
    return Set(PropertyId::of("Role","MenuItem"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t MenuItem::role() const
{
    return Get(PropertyId::of("Role","MenuItem")).get<int>();
}

VAML_CORE_EXPORT
void MenuItem::add_item(std::unique_ptr<MenuItem> item)
{
    add_child(std::move(item));
}

VAML_CORE_EXPORT
std::size_t MenuItem::item_count() const noexcept
{
    return child_count();
}

VAML_CORE_EXPORT
void MenuItem::apply_checked(bool newState)
{
    (void)newState;
    onCheckedChanged_.fire();
}

VAML_CORE_EXPORT
bool MenuItem::raise_click()
{
    // The S491 open/select surface: a click raises the BUBBLING Click event.
    // When a Command is authored, this is the S464 execute seam — the caller
    // resolves + executes the command (the reader's ExecuteCommand). A
    // checkable item also TOGGLES IsChecked on a click (WPF MenuItem-faithful).
    if (is_checkable())
    {
        const bool next = !is_checked();
        (void)set_is_checked(next);
        apply_checked(next);
    }
    // ICommandSource (11n-2): execute the REAL command object (CanExecute-gated)
    // when one is set (WPF MenuItem.OnClick -> ICommand.Execute).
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
Size MenuItem::MeasureOverride(const Size& available)
{
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 100.0f;
    const float h = std::isfinite(available.height) && available.height > 0.0f ? available.height : 22.0f;
    // Sub-menu children stack vertically below.
    if (child_count() > 0)
    {
        float ch = 0.0f;
        for (std::size_t i = 0; i < child_count(); ++i)
        {
            UIElement* c = child_at(i);
            c->Measure(Size{ available.width, 22.0f });
            ch += c->desired_size().height;
        }
        return Size{ std::max(0.0f, w), std::max(0.0f, h + ch) };
    }
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
