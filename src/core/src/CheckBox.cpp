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
CheckBox::CheckBox()
{
    ensure_checkbox_properties_registered();
}

VAML_CORE_EXPORT
SetResult CheckBox::set_checked(std::int32_t state)
{
    // IsChecked is nullable (third state 2=indeterminate). A real change raises
    // the change + writes back via the S244 two-way IsChecked binding.
    const std::int32_t s = std::clamp(state, 0, 2);
    const std::int32_t old = Get(PropertyId::of("IsChecked","ToggleButton")).get<int>();
    if (old == s)
        return vaml::SetResult::NO_CHANGE;
    const SetResult r = Set(PropertyId::of("IsChecked","ToggleButton"), Value::Int32(s));
    if (r == vaml::SetResult::APPLIED)
        apply_change(s);
    return r;
}

VAML_CORE_EXPORT
std::int32_t CheckBox::checked() const
{
    return Get(PropertyId::of("IsChecked","ToggleButton")).get<int>();
}

VAML_CORE_EXPORT
SetResult CheckBox::set_is_three_state(bool value)
{
    return Set(PropertyId::of("IsThreeState","ToggleButton"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool CheckBox::is_three_state() const
{
    return Get(PropertyId::of("IsThreeState","ToggleButton")).get<int>() != 0;
}

VAML_CORE_EXPORT
void CheckBox::apply_change(std::int32_t newState)
{
    (void)newState;
    onCheckedChanged_.fire();
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(vaml::RoutedEvent::registered("\1", vaml::RouteEventDirection::Bubble),
               args);
}

VAML_CORE_EXPORT
std::int32_t CheckBox::toggle()
{
    // The WPF on-toggle cycle (source-confirmed from ToggleButton.cs):
    //   true+IsThreeState -> null(2); true+!IsThreeState -> false(0);
    //   false -> true(1); null -> false(0).
    const std::int32_t cur = checked();
    std::int32_t next = 0;
    if (cur == 0)
        next = 1; // unchecked(false) -> checked(true)
    else if (cur == 1)
        next = is_three_state() ? 2 : 0; // checked(true) -> indeterminate || unchecked
    else // cur == 2 (indeterminate)
        next = 0; // indeterminate(null) -> unchecked(false)
    (void)set_checked(next);
    return next;
}

VAML_CORE_EXPORT
Size CheckBox::MeasureOverride(const Size& available)
{
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 14.0f;
    const float h = std::isfinite(available.height) && available.height > 0.0f ? available.height : 14.0f;
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
