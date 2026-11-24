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
ToolBar::ToolBar()
{
    ensure_toolbar_properties_registered();
    // The ToolBar strip's WPF-faithful default is Horizontal, but the SHARED
    // global "Orientation" DP defaults to Vertical (StackPanel's default). A
    // ToolBar therefore self-sets Horizontal at construction (a real local set
    // shadows the shared default — WPF-faithful ToolBar default).
    (void)set_orientation(Orientation::Horizontal);
}

VAML_CORE_EXPORT
SetResult ToolBar::set_orientation(Orientation o)
{
    // Reuses the SHARED GLOBAL bare "Orientation" property (StackPanel-owner;
    // see register_toolbar_properties — no ToolBar.Orientation registration).
    return Set(PropertyId::of("Orientation", "StackPanel"),
               Value::Int32(static_cast<std::int32_t>(o)));
}

VAML_CORE_EXPORT
Orientation ToolBar::orientation() const
{
    return static_cast<Orientation>(Get(PropertyId::of("Orientation", "StackPanel")).get<std::int32_t>());
}

VAML_CORE_EXPORT
SetResult ToolBar::set_band(std::int32_t v)
{
    return Set(PropertyId::of("Band", "ToolBar"), Value::Int32(v));
}

VAML_CORE_EXPORT
std::int32_t ToolBar::band() const
{
    return Get(PropertyId::of("Band", "ToolBar")).get<std::int32_t>();
}

VAML_CORE_EXPORT
SetResult ToolBar::set_band_index(std::int32_t v)
{
    return Set(PropertyId::of("BandIndex", "ToolBar"), Value::Int32(v));
}

VAML_CORE_EXPORT
std::int32_t ToolBar::band_index() const
{
    return Get(PropertyId::of("BandIndex", "ToolBar")).get<std::int32_t>();
}

VAML_CORE_EXPORT
SetResult ToolBar::set_is_overflow_open(bool value)
{
    return Set(PropertyId::of("IsOverflowOpen", "ToolBar"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool ToolBar::is_overflow_open() const
{
    return Get(PropertyId::of("IsOverflowOpen", "ToolBar")).get<int>() != 0;
}

VAML_CORE_EXPORT
SetResult ToolBar::set_has_overflow_items(bool value)
{
    return Set(PropertyId::of("HasOverflowItems", "ToolBar"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool ToolBar::has_overflow_items() const
{
    return Get(PropertyId::of("HasOverflowItems", "ToolBar")).get<int>() != 0;
}

VAML_CORE_EXPORT
Size ToolBar::MeasureOverride(const Size& available)
{
    // 11k-2 real ToolBar algorithm: a dock-like strip layout along the
    // orientation (children stack along the flow axis). Mirrors the S129
    // StackPanel strip measure. Dirty-respect (S128).
    float width = 0.0f;
    float height = 0.0f;
    if (orientation() == Orientation::Horizontal)
    {
        const Size rowAvail{ Size::Infinite().width, available.height };
        for (std::size_t i = 0; i < child_count(); ++i)
        {
            UIElement* child = child_at(i);
            child->Measure(rowAvail);
            width += child->desired_size().width;
            height = (child->desired_size().height > height) ? child->desired_size().height : height;
        }
        return Size{ std::max(0.0f, width), std::max(0.0f, height) };
    }
    const Size columnAvail{ available.width, Size::Infinite().height };
    for (std::size_t i = 0; i < child_count(); ++i)
    {
        UIElement* child = child_at(i);
        child->Measure(columnAvail);
        height += child->desired_size().height;
        width = (child->desired_size().width > width) ? child->desired_size().width : width;
    }
    return Size{ std::max(0.0f, width), std::max(0.0f, height) };
}

VAML_CORE_EXPORT
vaml::Size ToolBar::ArrangeOverride(vaml::Size finalSize)
{
    // S841: recover the world arrange SLOT from the anchor + the passed ink size
    // (identical to final_rect(); the placement body is UNCHANGED) and return the
    // ink (== the passed size — ink == slot by default).
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    // The strip arrangement: children stack along the flow axis; each fills the
    // cross extent. Dirty-respect (S128).
    if (orientation() == Orientation::Horizontal)
    {
        float x = finalSlot.x;
        for (std::size_t i = 0; i < child_count(); ++i)
        {
            UIElement* child = child_at(i);
            const bool isLast = (i + 1 == child_count());
            const float remaining = finalSlot.right() - x;
            const float slotWidth = isLast ? remaining : child->desired_size().width;
            child->Arrange(Rect{ x, finalSlot.y, slotWidth, finalSlot.height });
            x += (isLast ? remaining : child->desired_size().width);
        }
        return finalSize;
    }
    float y = finalSlot.y;
    for (std::size_t i = 0; i < child_count(); ++i)
    {
        UIElement* child = child_at(i);
        const bool isLast = (i + 1 == child_count());
        const float remaining = finalSlot.bottom() - y;
        const float slotHeight = isLast ? remaining : child->desired_size().height;
        child->Arrange(Rect{ finalSlot.x, y, finalSlot.width, slotHeight });
        y += (isLast ? remaining : child->desired_size().height);
    }
    return finalSize;
}

} // namespace vaml
