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

// S1502a — the former struct Button::Impl is DISSOLVED; its state lives on the
// Button members states_/current_ (declared in Button.h). ensure_states() is
// now a real Button method. make_state() is the shared detail helper.
void Button::ensure_states()
{
    // Builds the four default implicit-template states on first use (S363/S367):
    // the shared "Background" brush DP + Normal/Hover/Pressed/Disabled fills.
    if (!states_.empty())
        return;
    states_.push_back(make_state("Normal",   200u, 200u, 205u)); // neutral gray
    states_.push_back(make_state("Hover",    230u, 232u, 236u)); // lighter
    states_.push_back(make_state("Pressed",  160u, 162u, 168u)); // darker
    states_.push_back(make_state("Disabled", 150u, 150u, 152u)); // faded (S205 fade = render step)
}

VAML_CORE_EXPORT
Button::Button()
{
    ensure_button_properties_registered();
    ensure_states();
}

VAML_CORE_EXPORT
Button::~Button() = default;

VAML_CORE_EXPORT
SetResult Button::set_is_enabled(bool value)
{
    const SetResult r = Set(PropertyId::of("IsEnabled", "Button"), Value::Int32(value ? 1 : 0));
    // An IsEnabled change re-flows the visual state (disabled swaps the fill;
    // re-enabling returns to Normal). The invalidation re-renders.
    InvalidateMeasure();
    return r;
}

VAML_CORE_EXPORT
bool Button::is_enabled() const
{
    return Get(PropertyId::of("IsEnabled", "Button")).get<int>() != 0;
}

VAML_CORE_EXPORT
vaml::ICommand* Button::source_command() const noexcept
{
    return command();
}

VAML_CORE_EXPORT
vaml::Value Button::source_command_parameter() const
{
    // The ICommandSource parameter domain is Value; the stored DP is a String
    // (the authored literal) — pass it straight through.
    return command_parameter();
}

VAML_CORE_EXPORT
DependencyObject* Button::source_command_target() const noexcept
{
    return command_target();
}

VAML_CORE_EXPORT
SetResult Button::set_command(vaml::ICommand* cmd)
{
    return Set(PropertyId::of("Command","ButtonBase"), Value::UntypedPtr(cmd));
}

VAML_CORE_EXPORT
vaml::ICommand* Button::command() const noexcept
{
    const Value v = Get(PropertyId::of("Command","ButtonBase"));
    return v.isNull() ? nullptr : static_cast<vaml::ICommand*>(v.get<void*>());
}

VAML_CORE_EXPORT
SetResult Button::set_command_parameter(vaml::Value value)
{
    // The authored parameter travels as its string literal form (the DP is
    // String). A Value::String is passed straight through; any other Value is
    // stored as the generic literal.
    if (value.type() == vaml::ValueType::String)
        return Set(PropertyId::of("CommandParameter","ButtonBase"), value);
    return Set(PropertyId::of("CommandParameter","ButtonBase"),
               vaml::Value::String(std::string{}));
}

VAML_CORE_EXPORT
vaml::Value Button::command_parameter() const
{
    return Get(PropertyId::of("CommandParameter","ButtonBase"));
}

VAML_CORE_EXPORT
SetResult Button::set_command_target(DependencyObject* target)
{
    return Set(PropertyId::of("CommandTarget","ButtonBase"), Value::UntypedPtr(target));
}

VAML_CORE_EXPORT
DependencyObject* Button::command_target() const noexcept
{
    const Value v = Get(PropertyId::of("CommandTarget","ButtonBase"));
    return v.isNull() ? nullptr : static_cast<DependencyObject*>(v.get<void*>());
}

VAML_CORE_EXPORT
bool Button::raise_click()
{
    // IsEnabled gates the Click routing (WPF-faithful): a disabled Button does
    // NOT raise Click. When an ICommandSource Command is set, the invoke ALSO
    // executes it (WPF ButtonBase.OnClick -> Command.Execute) — the command is
    // CanExecute-gated: only executed when CanExecute(parameter) is true.
    if (!is_enabled())
        return false;

    // Execute the ICommandSource command first (WPF-faithful: the command runs
    // as part of the invoke), then raise the bubbling Click.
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
SetResult Button::set_visual_state(std::string name)
{
    // Exit the current state (revert its brush), then enter the requested one.
    // The state engine (S364 enter_state/exit_state) swaps the shared
    // "Background" brush color; a disabled Button forces the Disabled state
    // (the visual tracks IsEnabled). S1502a — state lives on the Button's
    // direct members states_/current_ (the pimpl was dissolved).
    for (VisualState& s : states_)
    {
        if (s.engaged)
            exit_state(*this, s);
    }
    VisualState* target = nullptr;
    for (VisualState& s : states_)
    {
        if (s.name == name)
        {
            target = &s;
            break;
        }
    }
    if (!target || !is_enabled())
    {
        if (!is_enabled())
        {
            // A disabled Button always presents the Disabled state (WPF-
            // faithful visual). Revert whatever was engaged, force Disabled.
            for (VisualState& s : states_)
                if (s.name == "Disabled") { enter_state(*this, s); current_ = "Disabled"; }
        }
        return vaml::SetResult::REJECTED;
    }
    enter_state(*this, *target);
    current_ = name;
    InvalidateArrange();
    return vaml::SetResult::APPLIED;
}

VAML_CORE_EXPORT
std::string Button::visual_state() const
{
    return current_;
}

VAML_CORE_EXPORT
Size Button::MeasureOverride(const Size& available)
{
    // The S401 real Button algorithm: a Button reports a bounded default box
    // (its nominal slot) at its natural (content) size. It defers to its
    // VisualState/Background for the rendered fill; the default quad is emitted
    // by the vulkan classifier (MaterialKind::Solid). A bounded offer governs
    // the box via the S123 stretch-vs-wrap rule (the base Measure finalizer).
    const float w = (std::isfinite(available.width) && available.width > 0.0f ? available.width : 20.0f);
    const float h = (std::isfinite(available.height) && available.height > 0.0f ? available.height : 16.0f);
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
