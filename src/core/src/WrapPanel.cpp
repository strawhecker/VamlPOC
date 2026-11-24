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
WrapPanel::WrapPanel()
{
    ensure_wrappanel_properties_registered();
}

VAML_CORE_EXPORT
SetResult WrapPanel::set_wrap_direction(Orientation o)
{
    // Rides the Int32 value path (the enum stores as Int32, same convention as
    // Orientation on StackPanel / Visibility / alignment enums).
    return Set(PropertyId::of("WrapDirection", "WrapPanel"),
               Value::Int32(static_cast<std::int32_t>(o)));
}

VAML_CORE_EXPORT
Orientation WrapPanel::wrap_direction() const
{
    return static_cast<Orientation>(Get(PropertyId::of("WrapDirection", "WrapPanel")).get<std::int32_t>());
}

VAML_CORE_EXPORT
Size WrapPanel::MeasureOverride(const Size& available)
{
    float width  = 0.0f;   // running max (Horizontal) / Σ (Vertical) — finalized below
    float height = 0.0f;

    if (wrap_direction() == Orientation::Horizontal)
    {
        const Size childAvail = Size::Infinite();
        float rowWidth  = 0.0f;
        float rowHeight = 0.0f;
        float maxRowW   = 0.0f;
        float sumRowH   = 0.0f;
        for (std::size_t i = 0; i < child_count(); ++i)
        {
            UIElement* child = child_at(i);
            child->Measure(childAvail);
            const float cw = child->desired_size().width;
            const bool rowNonEmpty = (rowWidth > 0.0f);
            if (rowNonEmpty && rowWidth + cw > available.width)
            {
                maxRowW = (rowWidth > maxRowW) ? rowWidth : maxRowW;
                sumRowH += rowHeight;
                rowWidth = 0.0f;
                rowHeight = 0.0f;
            }
            rowWidth += cw;
            rowHeight = (child->desired_size().height > rowHeight)
                            ? child->desired_size().height
                            : rowHeight;
        }
        maxRowW = (rowWidth > maxRowW) ? rowWidth : maxRowW;
        sumRowH += rowHeight;
        width  = maxRowW;
        height = sumRowH;
    }
    else
    {
        const Size childAvail = Size::Infinite();
        float colWidth  = 0.0f;
        float colHeight = 0.0f;
        float maxColH   = 0.0f;
        float sumColW   = 0.0f;
        for (std::size_t i = 0; i < child_count(); ++i)
        {
            UIElement* child = child_at(i);
            child->Measure(childAvail);
            const float ch = child->desired_size().height;
            const bool colNonEmpty = (colHeight > 0.0f);
            if (colNonEmpty && colHeight + ch > available.height)
            {
                maxColH = (colHeight > maxColH) ? colHeight : maxColH;
                sumColW += colWidth;
                colWidth = 0.0f;
                colHeight = 0.0f;
            }
            colWidth = (child->desired_size().width > colWidth)
                           ? child->desired_size().width
                           : colWidth;
            colHeight += ch;
        }
        maxColH = (colHeight > maxColH) ? colHeight : maxColH;
        sumColW += colWidth;
        width  = sumColW;
        height = maxColH;
    }

    return { width, height };
}

VAML_CORE_EXPORT
vaml::Size WrapPanel::ArrangeOverride(vaml::Size finalSize)
{
    // S841: recover the world arrange SLOT from the anchor + the passed ink size
    // (identical to final_rect(); the placement body is unchanged) and return
    // the ink (== the passed size — ink == slot by default).
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    if (wrap_direction() == Orientation::Horizontal)
    {
        float rowY = finalSlot.y;
        float cursor = finalSlot.x;
        float rowHeight = 0.0f;
        const std::size_t n = child_count();
        for (std::size_t i = 0; i < n; ++i)
        {
            UIElement* child = child_at(i);
            const float childW = child->desired_size().width;
            const float childH = child->desired_size().height;
            if ((cursor - finalSlot.x) > 0.0f && cursor + childW > finalSlot.right())
            {
                // Wrap: commit the current row's cross extent, start the next.
                rowY += rowHeight;
                cursor = finalSlot.x;
                rowHeight = 0.0f;
            }
            rowHeight = (childH > rowHeight) ? childH : rowHeight;
            child->Arrange(Rect{ cursor, rowY, childW, rowHeight });
            cursor += childW;
        }
        return finalSize;
    }

    // Vertical (columns top-to-bottom, laid left-to-right).
    float colX = finalSlot.x;
    float cursor = finalSlot.y;
    float colWidth = 0.0f;
    const std::size_t n = child_count();
    for (std::size_t i = 0; i < n; ++i)
    {
        UIElement* child = child_at(i);
        const float childW = child->desired_size().width;
        const float childH = child->desired_size().height;
        if ((cursor - finalSlot.y) > 0.0f && cursor + childH > finalSlot.bottom())
        {
            colX += colWidth;
            cursor = finalSlot.y;
            colWidth = 0.0f;
        }
        colWidth = (childW > colWidth) ? childW : colWidth;
        child->Arrange(Rect{ colX, cursor, colWidth, childH });
        cursor += childH;
    }
    return finalSize;
}

} // namespace vaml
