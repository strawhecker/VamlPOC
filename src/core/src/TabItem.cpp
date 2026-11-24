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
TabItem::TabItem()
{
    ensure_tabitem_properties_registered();
}

VAML_CORE_EXPORT
SetResult TabItem::set_header(std::string value)
{
    return Set(PropertyId::of("Header","TabItem"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string TabItem::header() const
{
    return Get(PropertyId::of("Header","TabItem")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult TabItem::set_is_selected(bool value)
{
    return Set(PropertyId::of("IsSelected","TabItem"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool TabItem::is_selected() const
{
    return Get(PropertyId::of("IsSelected","TabItem")).get<int>() != 0;
}

VAML_CORE_EXPORT
SetResult TabItem::set_tab_strip_placement(std::int32_t value)
{
    return Set(PropertyId::of("TabStripPlacement","TabItem"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t TabItem::tab_strip_placement() const
{
    return Get(PropertyId::of("TabStripPlacement","TabItem")).get<int>();
}

VAML_CORE_EXPORT
void TabItem::set_content(std::unique_ptr<UIElement> child)
{
    if (!child)
    {
        InvalidateMeasure();
        InvalidateArrange();
        return;
    }
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }
    content_ = nullptr;
    UIElement* raw = child.get();
    add_child(std::move(child));
    content_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}

VAML_CORE_EXPORT
UIElement* TabItem::content() const noexcept
{
    return content_;
}

VAML_CORE_EXPORT
Size TabItem::MeasureOverride(const Size& available)
{
    // A TabItem measures its content below the header band (roughly);
    // the TabControl places it in the strip. The header drives a nominal band.
    if (content_)
        content_->Measure(available);
    const float cw = content_ ? content_->desired_size().width : 0.0f;
    const float ch = content_ ? content_->desired_size().height : 0.0f;
    const float headerH = 20.0f;
    return Size{ std::max(0.0f, cw), std::max(0.0f, ch + headerH) };
}

VAML_CORE_EXPORT
vaml::Size TabItem::ArrangeOverride(vaml::Size finalSize)
{
    // S841: recover the world arrange SLOT from the anchor + the passed ink size
    // (identical to final_rect(); the placement body is UNCHANGED) and return the
    // ink (== the passed size — ink == slot by default).
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    if (!content_)
        return finalSize;
    const float headerH = 20.0f;
    const float ch = std::max(0.0f, finalSlot.height - headerH);
    content_->Arrange(Rect{ finalSlot.x, finalSlot.y + headerH, finalSlot.width, ch });
    return finalSize;
}

} // namespace vaml
