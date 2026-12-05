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

#include "vaml/core/DrawingContext.h"   // S1591 / D7 — ToolBarTray::OnRender record surface

namespace vaml {

using namespace vaml::detail;

VAML_CORE_EXPORT
ToolBarTray::ToolBarTray()
{
    ensure_toolbartray_properties_registered();
    // S1582_2 - ToolBarTray.Orientation is now its OWN DP defaulted Horizontal
    // (WPF ToolBarTray.cs:88), so no construction-time self-set is needed.
}

VAML_CORE_EXPORT
SetResult ToolBarTray::set_orientation(Orientation o)
{
    // S1582_2 - ToolBarTray's OWN Orientation DP (WPF ToolBarTray.cs:88); no
    // longer the shared StackPanel reuse.
    return Set(::vaml::ids::ToolBarTray::Orientation,
               Value::Int32(static_cast<std::int32_t>(o)));
}

VAML_CORE_EXPORT
Orientation ToolBarTray::orientation() const
{
    return static_cast<Orientation>(Get(::vaml::ids::ToolBarTray::Orientation).get<std::int32_t>());
}

VAML_CORE_EXPORT
SetResult ToolBarTray::set_is_locked(bool value)
{
    return Set(::vaml::ids::ToolBarTray::IsLocked, Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool ToolBarTray::is_locked() const
{
    return Get(::vaml::ids::ToolBarTray::IsLocked).get<int>() != 0;
}

// ---------------------------------------------------------------------------
// Background (WPF ToolBarTray.cs:71-79 — Panel.BackgroundProperty.AddOwner)
// ---------------------------------------------------------------------------
VAML_CORE_EXPORT
SetResult ToolBarTray::set_background(std::shared_ptr<Brush> value)
{
    // The AddOwner alias shares Panel's Background id (Background is the SAME WPF
    // DependencyProperty — Panel.cs:132-138, AddOwner'd); default null = no fill.
    return Set(::vaml::ids::ToolBarTray::Background, Value::Brush(std::move(value)));
}

VAML_CORE_EXPORT
std::shared_ptr<Brush> ToolBarTray::background() const
{
    return Get(::vaml::ids::ToolBarTray::Background).get<std::shared_ptr<Brush>>();
}

// ---------------------------------------------------------------------------
// OnRender (WPF ToolBarTray.cs:324-334)
// ---------------------------------------------------------------------------
void ToolBarTray::OnRender(DrawingContext& drawingContext)
{
    // WPF (ToolBarTray.cs:326-334):
    //     Brush background = this.Background;
    //     if (background != null)
    //     {
    //         dc.DrawRectangle(background, null,
    //                          new Rect(0, 0, RenderSize.Width, RenderSize.Height));
    //     }
    // The `null` pen is the default (empty) Pen — no outline. The render box is
    // the ink ({layout_offset, RenderSize}) so the fill lands in world coords
    // (the Panel::OnRender convention).
    std::shared_ptr<Brush> backgroundBrush = this->background();
    if (backgroundBrush)
    {
        const Rect renderBounds = ink_rect();
        drawingContext.DrawRectangle(backgroundBrush.get(), Pen{}, renderBounds);
    }
}

VAML_CORE_EXPORT
Size ToolBarTray::MeasureOverride(const Size& available)
{
    // 11k-2 real ToolBarTray algorithm: a StackPanel-style host laying its
    // ToolBar children along the tray orientation. Dirty-respect (S128).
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
vaml::Size ToolBarTray::ArrangeOverride(vaml::Size finalSize)
{
    // S841: recover the world arrange SLOT from the anchor + the passed ink size
    // (identical to final_rect(); the placement body is UNCHANGED) and return the
    // ink (== the passed size — ink == slot by default).
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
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
