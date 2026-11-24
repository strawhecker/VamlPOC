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
TabControl::TabControl()
{
    ensure_tabcontrol_properties_registered();
}

VAML_CORE_EXPORT
SetResult TabControl::set_selected_index(std::int32_t index)
{
    const std::int32_t old = Get(PropertyId::of("SelectedIndex","TabControl")).get<int>();
    const std::int32_t clamped = std::max<std::int32_t>(-1, index);
    const SetResult r = Set(PropertyId::of("SelectedIndex","TabControl"), Value::Int32(clamped));
    // Keep SelectedItem in sync (the selected TabItem's Header).
    std::string item;
    if (clamped >= 0 && static_cast<std::size_t>(clamped) < tab_count())
    {
        item = tab_at(static_cast<std::size_t>(clamped))->header();
    }
    (void)Set(PropertyId::of("SelectedItem","TabControl"), Value::String(item));
    // Mark each TabItem's IsSelected to reflect the selection.
    for (std::size_t i = 0; i < tab_count(); ++i)
    {
        TabItem* t = tab_at(i);
        const bool sel = (static_cast<std::size_t>(clamped) == i);
        if (t->is_selected() != sel)
            (void)t->set_is_selected(sel);
    }
    if (r == vaml::SetResult::APPLIED && clamped != old)
    {
        apply_selection(clamped);
    }
    return r;
}

VAML_CORE_EXPORT
std::int32_t TabControl::selected_index() const
{
    return Get(PropertyId::of("SelectedIndex","TabControl")).get<int>();
}

VAML_CORE_EXPORT
std::string TabControl::selected_item() const
{
    return Get(PropertyId::of("SelectedItem","TabControl")).get<std::string>();
}

VAML_CORE_EXPORT
SetResult TabControl::set_tab_strip_placement(std::int32_t value)
{
    return Set(PropertyId::of("TabStripPlacement","TabControl"), Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t TabControl::tab_strip_placement() const
{
    return Get(PropertyId::of("TabStripPlacement","TabControl")).get<int>();
}

VAML_CORE_EXPORT
void TabControl::add_tab(std::unique_ptr<TabItem> tab)
{
    add_child(std::move(tab));
    // Auto-select the first tab when nothing is selected.
    if (selected_index() < 0 && tab_count() == 1)
    {
        (void)set_selected_index(0);
    }
}

VAML_CORE_EXPORT
std::size_t TabControl::tab_count() const noexcept
{
    return child_count();
}

VAML_CORE_EXPORT
TabItem* TabControl::tab_at(std::size_t index) const noexcept
{
    return dynamic_cast<TabItem*>(child_at(index));
}

VAML_CORE_EXPORT
std::int32_t TabControl::select_index(std::int32_t index)
{
    const std::int32_t clamped = std::clamp<std::int32_t>(index, -1, static_cast<std::int32_t>(tab_count()) - 1);
    (void)set_selected_index(clamped);
    return clamped;
}

VAML_CORE_EXPORT
void TabControl::apply_selection(std::int32_t newIndex)
{
    (void)newIndex;
    onSelectionChanged_.fire();
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(vaml::RoutedEvent::registered("SelectionChanged", RouteEventDirection::Bubble), args);
}

VAML_CORE_EXPORT
Size TabControl::MeasureOverride(const Size& available)
{
    // Measure the selected TabItem (the content track) + a nominal strip band.
    float cw = 0.0f;
    float ch = 0.0f;
    const std::int32_t sel = selected_index();
    for (std::size_t i = 0; i < tab_count(); ++i)
    {
        TabItem* t = tab_at(i);
        if (static_cast<std::int32_t>(i) == sel && t)
        {
            t->Measure(available);
            cw = std::max(cw, t->desired_size().width);
            ch = std::max(ch, t->desired_size().height);
        }
        if (t)
            t->Measure(Size{ available.width, 20.0f });
    }
    return Size{ std::max(0.0f, cw), std::max(0.0f, ch) };
}

VAML_CORE_EXPORT
vaml::Size TabControl::ArrangeOverride(vaml::Size finalSize)
{
    // S841: recover the world arrange SLOT from the anchor + the passed ink size
    // (identical to final_rect(); the placement body is UNCHANGED) and return the
    // ink (== the passed size — ink == slot by default).
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    // The tab strip sits at the top; the selected TabItem's content fills the
    // rest. Each TabItem is arranged into the full box; the strip band + the
    // content swap is the classifier/live draw (the strip is the S490 tab-belt).
    constexpr float stripH = 24.0f;
    const std::int32_t sel = selected_index();
    for (std::size_t i = 0; i < tab_count(); ++i)
    {
        TabItem* t = tab_at(i);
        if (!t)
            continue;
        t->Arrange(Rect{ finalSlot.x,
                             finalSlot.y + (static_cast<std::int32_t>(i) == sel ? stripH : 0.0f),
                             finalSlot.width,
                             std::max(0.0f, finalSlot.height - stripH) });
    }
    (void)sel;
    return finalSize;
}

} // namespace vaml
