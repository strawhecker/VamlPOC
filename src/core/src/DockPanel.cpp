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
DockPanel::DockPanel()
{
    ensure_dockpanel_properties_registered();
}

VAML_CORE_EXPORT
SetResult DockPanel::set_dock(DependencyObject& obj, std::int32_t value)
{
    // Value rides the Int32 path on the attached name (S043 attached-aware:
    // the key is owned by DockPanel, stored on `obj`).
    return obj.Set(PropertyId::of("Dock","DockPanel"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t DockPanel::dock(const DependencyObject& obj)
{
    return obj.Get(PropertyId::of("Dock","DockPanel")).get<std::int32_t>();
}

VAML_CORE_EXPORT
Size DockPanel::MeasureOverride(const Size& available)
{
    (void)available;
    const Size childAvail = Size::Infinite();

    float width  = 0.0f; // consumed horizontal track
    float height = 0.0f; // consumed vertical track

    const std::size_t n = child_count();
    for (std::size_t i = 0; i < n; ++i)
    {
        UIElement* child = child_at(i);
        child->Measure(childAvail);
        const std::int32_t d = dock(*child);
        const bool isLast = (i + 1 == n);
        if (isLast)
        {
            // The last child (Fill) takes the remaining interior — no track
            // consumed for the panel's own DesiredSize (it fills whatever the
            // container offers).
        }
        else
        {
            switch (static_cast<Dock>(d))
            {
            case Dock::Left:
            case Dock::Right:
                width += child->desired_size().width;
                break;
            case Dock::Top:
            case Dock::Bottom:
                height += child->desired_size().height;
                break;
            default:
                break;
            }
        }
    }

    return Size{ std::max(0.0f, width), std::max(0.0f, height) };
}

VAML_CORE_EXPORT
vaml::Size DockPanel::ArrangeOverride(vaml::Size finalSize)
{
    // S841: recover the world arrange SLOT from the anchor + the passed ink size
    // (identical to final_rect(); the placement body is UNCHANGED) and return the
    // ink (== the passed size — ink == slot by default).
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    float left = finalSlot.x;
    float top  = finalSlot.y;
    float right  = finalSlot.right();
    float bottom = finalSlot.bottom();

    const std::size_t n = child_count();
    for (std::size_t i = 0; i < n; ++i)
    {
        UIElement* child = child_at(i);
        const bool isLast = (i + 1 == n);
        const std::int32_t d = dock(*child);
        Rect slot{ left, top, right - left, bottom - top };
        if (isLast)
        {
            // The last child fills the REMAINING interior rect (WPF-faithful).
            child->Arrange(slot);
            continue;
        }
        switch (static_cast<Dock>(d))
        {
        case Dock::Left:
            slot = Rect{ left, top, child->desired_size().width, bottom - top };
            child->Arrange(slot);
            left += child->desired_size().width;
            break;
        case Dock::Right:
            slot = Rect{ right - child->desired_size().width, top,
                         child->desired_size().width, bottom - top };
            child->Arrange(slot);
            right -= child->desired_size().width;
            break;
        case Dock::Top:
            slot = Rect{ left, top, right - left, child->desired_size().height };
            child->Arrange(slot);
            top += child->desired_size().height;
            break;
        case Dock::Bottom:
            slot = Rect{ left, bottom - child->desired_size().height,
                         right - left, child->desired_size().height };
            child->Arrange(slot);
            bottom -= child->desired_size().height;
            break;
        default:
            // Unreachable with the WPF-faithful Dock values; defensive.
            child->Arrange(slot);
            break;
        }
    }
    return finalSize;
}

} // namespace vaml
