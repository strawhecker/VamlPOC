#include "vaml/core/Element.h"
#include "vaml/core/detail/ElementDetail.h"
#include "vaml/core/ItemCollection.h"    // S1503 — Items/ItemsSource ItemCollection payload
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
ComboBox::ComboBox()
{
    ensure_combobox_properties_registered();
}

namespace {

std::vector<std::string> combo_items_vec_from_dp(const DependencyObject& obj, const PropertyId& id)
{
    std::vector<std::string> out;
    const Value v = obj.Get(id);
    if (v.type() == ValueType::ItemCollection)
    {
        const auto coll = v.get<std::shared_ptr<ItemCollection>>();
        if (coll)
        {
            for (const Value& item : coll->items())
            {
                out.push_back(item.type() == ValueType::String ? item.get<std::string>() : std::string{});
            }
        }
    }
    return out;
}

std::string combo_items_string_from_dp(const DependencyObject& obj, const PropertyId& id)
{
    const Value v = obj.Get(id);
    if (v.type() == ValueType::ItemCollection)
    {
        if (const auto coll = v.get<std::shared_ptr<ItemCollection>>())
        {
            return item_collection_join(*coll);
        }
    }
    return std::string{};
}

} // anonymous namespace

VAML_CORE_EXPORT
std::vector<std::string> ComboBox::split_items() const
{
    // S1503 — Items / ItemsSource are ItemCollection-typed (WPF ItemsControl.cs:46).
    const auto items = combo_items_vec_from_dp(*this, PropertyId::of("Items", "ItemsControl"));
    if (!items.empty())
    {
        return items;
    }
    return combo_items_vec_from_dp(*this, PropertyId::of("ItemsSource", "ItemsControl"));
}

VAML_CORE_EXPORT
SetResult ComboBox::set_items(std::string value)
{
    return Set(PropertyId::of("Items","ItemsControl"),
               Value::ItemCollection(std::make_shared<ItemCollection>(item_collection_from_string(value))));
}

VAML_CORE_EXPORT
std::string ComboBox::items() const
{
    return combo_items_string_from_dp(*this, PropertyId::of("Items","ItemsControl"));
}

VAML_CORE_EXPORT
SetResult ComboBox::set_items_source(std::string value)
{
    return Set(PropertyId::of("ItemsSource","ItemsControl"),
               Value::ItemCollection(std::make_shared<ItemCollection>(item_collection_from_string(value))));
}

VAML_CORE_EXPORT
std::string ComboBox::items_source() const
{
    return combo_items_string_from_dp(*this, PropertyId::of("ItemsSource","ItemsControl"));
}

VAML_CORE_EXPORT
void ComboBox::apply_selection(std::int32_t newIndex)
{
    (void)newIndex;
    onSelectionChanged_.fire();
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(vaml::RoutedEvent::registered("SelectionChanged", RouteEventDirection::Bubble),
               args);
}

VAML_CORE_EXPORT
SetResult ComboBox::set_selected_index(std::int32_t index)
{
    const auto items = split_items();
    const std::int32_t clamped =
        items.empty() ? -1 : std::clamp<std::int32_t>(index, -1, static_cast<std::int32_t>(items.size()) - 1);
    const std::int32_t old = Get(PropertyId::of("SelectedIndex","Selector")).get<int>();
    const SetResult r = Set(PropertyId::of("SelectedIndex","Selector"), Value::Int32(clamped));
    // Keep SelectedItem in sync (a readable round-trip, never a throw).
    (void)Set(PropertyId::of("SelectedItem","Selector"),
              Value::Object(clamped >= 0 && static_cast<std::size_t>(clamped) < items.size()
                                ? items[static_cast<std::size_t>(clamped)]
                                : std::string{}));
    if (r == vaml::SetResult::APPLIED && clamped != old)
    {
        apply_selection(clamped);
    }
    return r;
}

VAML_CORE_EXPORT
std::int32_t ComboBox::selected_index() const
{
    return Get(PropertyId::of("SelectedIndex","Selector")).get<int>();
}

VAML_CORE_EXPORT
std::string ComboBox::selected_item() const
{
    return Get(PropertyId::of("SelectedItem","Selector")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult ComboBox::set_is_open(bool value)
{
    return Set(PropertyId::of("IsOpen","ComboBox"), Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool ComboBox::is_open() const
{
    return Get(PropertyId::of("IsOpen","ComboBox")).get<int>() != 0;
}

VAML_CORE_EXPORT
bool ComboBox::open(bool dropdown)
{
    (void)set_is_open(dropdown);
    return is_open();
}

VAML_CORE_EXPORT
bool ComboBox::select_item(const std::string& display)
{
    const auto items = split_items();
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        if (items[i] == display)
        {
            (void)set_selected_index(static_cast<std::int32_t>(i));
            return true;
        }
    }
    return false;
}

VAML_CORE_EXPORT
Size ComboBox::MeasureOverride(const Size& available)
{
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 120.0f;
    const float h = std::isfinite(available.height) && available.height > 0.0f ? available.height : 22.0f;
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
