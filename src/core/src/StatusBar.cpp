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
StatusBar::StatusBar()
{
    ensure_statusbar_properties_registered();
}

VAML_CORE_EXPORT
SetResult StatusBar::set_dock(DependencyObject& obj, std::int32_t value)
{
    return obj.Set(PropertyId::of("Dock","StatusBar"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t StatusBar::dock(const DependencyObject& obj)
{
    return obj.Get(PropertyId::of("Dock","StatusBar")).get<std::int32_t>();
}

VAML_CORE_EXPORT
Size StatusBar::MeasureOverride(const Size& available)
{
    // The S485 real StatusBar: a docking host that lays out its children along
    // the bar. Measure each child unbounded; report the max cross extent (the
    // bar's height) + consumed width (left-docked items stack left-to-right,
    // right-docked items stack right-to-left).
    (void)available; // the bar hosts many items; the offer bounds the wrap only
    float width = 0.0f;   // consumed by left-docked items
    float maxH  = 0.0f;   // max child height (the bar's thickness)
    const std::size_t n = child_count();
    for (std::size_t i = 0; i < n; ++i)
    {
        UIElement* child = child_at(i);
        child->Measure(Size::Infinite());
        if (dock(*child) == 0) // Left
            width += child->desired_size().width;
        maxH = std::max(maxH, child->desired_size().height);
    }
    return Size{ std::max(0.0f, width), std::max(0.0f, maxH) };
}

VAML_CORE_EXPORT
vaml::Size StatusBar::ArrangeOverride(vaml::Size finalSize)
{
    // S841: recover the world arrange SLOT from the anchor + the passed ink size
    // (identical to final_rect(); the placement body is UNCHANGED) and return the
    // ink (== the passed size — ink == slot by default).
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    // Place Left-docked items from the left edge; Right-docked items from the
    // right edge. Each child fills the bar's height (the cross extent).
    float cursorL = finalSlot.x;
    float cursorR = finalSlot.right();
    const std::size_t n = child_count();
    for (std::size_t i = 0; i < n; ++i)
    {
        UIElement* child = child_at(i);
        
        if (dock(*child) == 0) // Left — stack left-to-right
        {
            const float cw = child->desired_size().width;
            child->Arrange(vaml::Rect{ cursorL, finalSlot.y, cw, finalSlot.height });
            cursorL += cw;
        }
        else // Right — stack right-to-left
        {
            const float cw = child->desired_size().width;
            cursorR -= cw;
            child->Arrange(vaml::Rect{ cursorR, finalSlot.y, cw, finalSlot.height });
        }
    }
    return finalSize;
}

} // namespace vaml
