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
TreeViewItem::TreeViewItem()
{
    ensure_treeviewitem_properties_registered();
}

VAML_CORE_EXPORT
SetResult TreeViewItem::set_is_expanded(bool value)
{
    InvalidateMeasure();
    InvalidateArrange();
    return Set(PropertyId::of("IsExpanded","TreeViewItem"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool TreeViewItem::is_expanded() const
{
    return Get(PropertyId::of("IsExpanded","TreeViewItem")).get<int>() != 0;
}

VAML_CORE_EXPORT
SetResult TreeViewItem::set_is_selected(bool value)
{
    InvalidateMeasure();
    return Set(PropertyId::of("IsSelected","TreeViewItem"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool TreeViewItem::is_selected() const
{
    return Get(PropertyId::of("IsSelected","TreeViewItem")).get<int>() != 0;
}

VAML_CORE_EXPORT
SetResult TreeViewItem::set_header(std::string value)
{
    return Set(PropertyId::of("Header","TreeViewItem"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string TreeViewItem::header() const
{
    return Get(PropertyId::of("Header","TreeViewItem")).get<std::string>();
}

VAML_CORE_EXPORT
void TreeViewItem::add_item(std::unique_ptr<UIElement> child)
{
    if (!child) return;
    add_child(std::move(child));
    InvalidateMeasure();
    InvalidateArrange();
}

VAML_CORE_EXPORT
std::size_t TreeViewItem::item_count() const
{
    return child_count();
}

VAML_CORE_EXPORT
void TreeViewItem::set_header_content(std::unique_ptr<UIElement> child)
{
    headerContent_ = nullptr;
    if (!child) { InvalidateMeasure(); InvalidateArrange(); return; }
    UIElement* raw = child.get();
    add_child(std::move(child));
    headerContent_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}

VAML_CORE_EXPORT
UIElement* TreeViewItem::header_content() const noexcept { return headerContent_; }

VAML_CORE_EXPORT
Size TreeViewItem::MeasureOverride(const Size& available)
{
    // The item: a header row (the header content slot, defaulting to a line at
    // the Header string) + the nested child items, which only contribute when
    // the item is expanded.
    float w = 0.0f, h = 0.0f;
    if (headerContent_)
    {
        headerContent_->Measure(Size{ available.width, Size::Infinite().height });
        w = headerContent_->desired_size().width;
        h = headerContent_->desired_size().height;
    }
    else if (available.height > 0.0f)
    {
        h = std::min(available.height, 20.0f);
    }
    if (children_visible())
    {
        const std::size_t n = child_count();
        for (std::size_t i = 0; i < n; ++i)
        {
            UIElement* c = child_at(i);
            if (c == headerContent_) continue; // header already measured
            if (dynamic_cast<const TreeViewItem*>(c) == nullptr) continue;
            c->Measure(Size{ available.width, Size::Infinite().height });
            if (c->desired_size().width > w) w = c->desired_size().width;
            h += c->desired_size().height;
        }
    }
    return Size{ w, h };
}

} // namespace vaml
