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
TreeView::TreeView()
{
    ensure_treeview_properties_registered();
}

VAML_CORE_EXPORT
SetResult TreeView::set_items_source(std::string value)
{
    return Set(PropertyId::of("ItemsSource","TreeView"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string TreeView::items_source() const
{
    return Get(PropertyId::of("ItemsSource","TreeView")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult TreeView::set_selected_item(std::string value)
{
    return Set(PropertyId::of("SelectedItem","TreeView"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string TreeView::selected_item() const
{
    return Get(PropertyId::of("SelectedItem","TreeView")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult TreeView::set_selected_value(std::string value)
{
    return Set(PropertyId::of("SelectedValue","TreeView"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string TreeView::selected_value() const
{
    return Get(PropertyId::of("SelectedValue","TreeView")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult TreeView::set_selected_value_path(std::string value)
{
    return Set(PropertyId::of("SelectedValuePath","TreeView"), Value::String(std::move(value)));
}

VAML_CORE_EXPORT
std::string TreeView::selected_value_path() const
{
    return Get(PropertyId::of("SelectedValuePath","TreeView")).get<std::string>();
}

VAML_CORE_EXPORT
void TreeView::add_item(std::unique_ptr<UIElement> child)
{
    if (!child) return;
    add_child(std::move(child));
    InvalidateMeasure();
    InvalidateArrange();
}

VAML_CORE_EXPORT
std::size_t TreeView::item_count() const
{
    return child_count();
}

VAML_CORE_EXPORT
Size TreeView::MeasureOverride(const Size& available)
{
    // The root items host: measure the child TreeViewItems (a collapsed child
    // with no visible items reports a zero extent); report the widest/accumulated
    // extent.
    float maxW = 0.0f, totalH = 0.0f;
    const std::size_t n = child_count();
    for (std::size_t i = 0; i < n; ++i)
    {
        UIElement* c = child_at(i);
        c->Measure(Size{ available.width, Size::Infinite().height });
        if (c->desired_size().width > maxW) maxW = c->desired_size().width;
        totalH += c->desired_size().height;
    }
    return Size{ maxW, totalH };
}

} // namespace vaml
