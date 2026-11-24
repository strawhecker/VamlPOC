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
RadioButton::RadioButton()
{
    ensure_radiobutton_properties_registered();
}

VAML_CORE_EXPORT
void RadioButton::apply_change(bool newState)
{
    onCheckedChanged_.fire();
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    // The routed event identity (Checked vs Unchecked) reflects the new state.
    RaiseEvent(vaml::RoutedEvent::registered(
                   newState ? "Checked" : "Unchecked", RouteEventDirection::Bubble),
               args);
}

VAML_CORE_EXPORT
SetResult RadioButton::set_checked(bool value)
{
    const bool old = is_checked();
    if (old == value)
    {
        return vaml::SetResult::NO_CHANGE;
    }
    const SetResult r = Set(PropertyId::of("IsChecked","ToggleButton"), Value::Int32(value ? 1 : 0));
    if (r == vaml::SetResult::APPLIED)
    {
        // EXCLUSIVE GROUP (the honest single-parent model): when this button
        // becomes checked, clear every SIBLING RadioButton under the SAME visual
        // parent (the common WPF single-group case). A checked sibling in a
        // DIFFERENT parent is unaffected.
        if (value)
        {
            UIElement* parent = dynamic_cast<UIElement*>(this->parent());
            if (parent != nullptr)
            {
                for (std::size_t i = 0; i < parent->child_count(); ++i)
                {
                    UIElement* sib = parent->child_at(i);
                    if (sib == this)
                    {
                        continue;
                    }
                    if (auto* rb = dynamic_cast<RadioButton*>(sib))
                    {
                        (void)rb->Set(PropertyId::of("IsChecked","ToggleButton"), Value::Int32(0));
                    }
                }
            }
        }
        apply_change(value);
    }
    return r;
}

VAML_CORE_EXPORT
bool RadioButton::is_checked() const
{
    return Get(PropertyId::of("IsChecked","ToggleButton")).get<int>() != 0;
}

VAML_CORE_EXPORT
Size RadioButton::MeasureOverride(const Size& available)
{
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 16.0f;
    const float h = std::isfinite(available.height) && available.height > 0.0f ? available.height : 16.0f;
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
