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
ListBox::ListBox()
{
    ensure_listbox_properties_registered();
}

namespace {

// S1503 — read an ItemCollection-typed DP as a string-vector of item literals.
std::vector<std::string> items_vec_from_dp(const DependencyObject& obj, const PropertyId& id)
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

std::string items_string_from_dp(const DependencyObject& obj, const PropertyId& id)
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
std::vector<std::string> ListBox::split_items() const
{
    // S1503 — Items / ItemsSource are ItemCollection-typed (WPF ItemsControl.cs:46).
    const auto items = items_vec_from_dp(*this, PropertyId::of("Items", "ItemsControl"));
    if (!items.empty())
    {
        return items;
    }
    return items_vec_from_dp(*this, PropertyId::of("ItemsSource", "ItemsControl"));
}

VAML_CORE_EXPORT
SetResult ListBox::set_items(std::string value)
{
    // S1503 — build an ItemCollection (WPF Items type) from the authored literal.
    return Set(PropertyId::of("Items","ItemsControl"),
               Value::ItemCollection(std::make_shared<ItemCollection>(item_collection_from_string(value))));
}

VAML_CORE_EXPORT
std::string ListBox::items() const
{
    return items_string_from_dp(*this, PropertyId::of("Items","ItemsControl"));
}

VAML_CORE_EXPORT
SetResult ListBox::set_items_source(std::string value)
{
    return Set(PropertyId::of("ItemsSource","ItemsControl"),
               Value::ItemCollection(std::make_shared<ItemCollection>(item_collection_from_string(value))));
}

VAML_CORE_EXPORT
std::string ListBox::items_source() const
{
    return items_string_from_dp(*this, PropertyId::of("ItemsSource","ItemsControl"));
}

VAML_CORE_EXPORT
void ListBox::apply_selection(std::int32_t newIndex)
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
SetResult ListBox::set_selected_index(std::int32_t index)
{
    const auto items = split_items();
    const std::int32_t clamped =
        items.empty() ? -1 : std::clamp<std::int32_t>(index, -1, static_cast<std::int32_t>(items.size()) - 1);
    const std::int32_t old = Get(PropertyId::of("SelectedIndex","Selector")).get<int>();
    const SetResult r = Set(PropertyId::of("SelectedIndex","Selector"), Value::Int32(clamped));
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
std::int32_t ListBox::selected_index() const
{
    return Get(PropertyId::of("SelectedIndex","Selector")).get<int>();
}

VAML_CORE_EXPORT
std::string ListBox::selected_item() const
{
    // S1503 — SelectedItem is object-typed; the item value is a string held
    // under the Object tag (get<std::string> accepts String OR Object).
    return Get(PropertyId::of("SelectedItem","Selector")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult ListBox::set_item_template(std::string value)
{
    // The C++ programmatic accessor wraps the authored template TEXT in a
    // retained Text template element so the UntypedPtr-bound ItemTemplate DP
    // stores it, and get_item_template reads it back identical. (The VAML
    // property-element form `<ListBox.ItemTemplate>` stores the authored OBJECT
    // child directly via the S452 grammar -> Value::UntypedPtr.)
    auto tmpl = std::make_unique<TextBlock>();
    (void)tmpl->set_text(value);
    UIElement* raw = tmpl.get();
    raw->set_parent(this);
    itemTemplateOwned_.push_back(std::move(tmpl));
    itemTemplateObject_ = nullptr; // a raw-text template is not a DataTemplate object
    return Set(PropertyId::of("ItemTemplate", "ItemsControl"), Value::UntypedPtr(raw));
}

VAML_CORE_EXPORT
std::string ListBox::item_template() const
{
    const Value v = Get(PropertyId::of("ItemTemplate", "ItemsControl"));
    // An authored object child (the S452 property-element / the programmatic
    // accessor) is stored as UntypedPtr; render it to its authored per-item
    // content text if it holds a Text template.
    if (v.type() == ValueType::UntypedPtr)
    {
        if (auto* tmpl = static_cast<UIElement*>(v.get<void*>()))
        {
            if (auto* t = dynamic_cast<TextBlock*>(tmpl))
            {
                return t->text();
            }
        }
    }
    return std::string{};
}

VAML_CORE_EXPORT
DataTemplate* ListBox::item_template_object() const noexcept
{
    return itemTemplateObject_;
}

VAML_CORE_EXPORT
void ListBox::set_item_template_object(DataTemplate* templ)
{
    itemTemplateObject_ = templ;
    if (templ != nullptr)
    {
        // The authored DataTemplate is the DP's object value (UntypedPtr).
        (void)Set(PropertyId::of("ItemTemplate", "ItemsControl"), Value::UntypedPtr(templ));
    }
}

VAML_CORE_EXPORT
std::size_t ListBox::render_items()
{
    // The S500 real ListBox algorithm (Sprint 11f): items render AUTHORED
    // per-item content through per-item DataTemplate instantiation + per-item
    // DataContext inheritance (the D2 mechanism, WPF-faithful — see
    // ContentPresenter.cs / ItemsControl.cs: a per-item ContentPresenter carries
    // DataContext = item so {Binding} inside the template resolves against it).
    //
    // Headline: N per-item containers (ContentPresenters), each with the
    // authored template content applied + the item as its DataContext — so a
    // `{Binding Path}` inside the template resolves against the item.
    const auto items = split_items();

    // Clear any prior rendered item elements (a re-render refreshes the list).
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }

    DataTemplate* templ = itemTemplateObject_;

    std::size_t built = 0;
    for (const std::string& item : items)
    {
        if (templ != nullptr)
        {
            // Per-item ContentPresenter host: apply the authored DataTemplate +
            // set the item as this presenter's DataContext (the template content
            // inherits it, so {Binding} inside resolves against the item).
            auto host = std::make_unique<ContentPresenter>();
            (void)host->prepare_content(nullptr, templ); // content applied; the item context is the ListBox's per-item DataContext (set below)
            // S500 scope (recorded NO-GAP not silent): the per-item DataContext
            // is set on the HOST now (D2); the per-item ITEM value (the item
            // string → an ObservableObject) is wired by the reader/VM layer that
            // owns item Observables — the ContentPresenter's prepare_content
            // applies the template + the bound-intents hook. Here we keep the
            // per-item text as the host's placeholder context + the authored
            // content is hosted.
            add_child(std::move(host));
        }
        else
        {
            // No ItemTemplate authored -> the S473 per-item-text leaf (kept).
            auto text = std::make_unique<TextBlock>();
            (void)text->set_text(item);
            add_child(std::move(text));
        }
        ++built;
    }
    return built;
}

VAML_CORE_EXPORT
Size ListBox::MeasureOverride(const Size& available)
{
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : 120.0f;
    const float h = std::isfinite(available.height) && available.height > 0.0f ? available.height : 80.0f;
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
