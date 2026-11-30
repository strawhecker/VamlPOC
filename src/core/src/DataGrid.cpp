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
#include "vaml/core/ItemCollection.h"  // S1582_2: Items/ItemsSource ItemCollection payload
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

namespace {
std::string dg_items_string(const DependencyObject& obj, const PropertyId& id)
{
    const Value v = obj.Get(id);
    if (v.type() == ValueType::ItemCollection)
        if (const auto coll = v.get<std::shared_ptr<ItemCollection>>())
            return item_collection_join(*coll);
    return std::string{};
}
} // namespace

VAML_CORE_EXPORT
DataGrid::DataGrid()
{
    ensure_datagrid_properties_registered();
}

VAML_CORE_EXPORT
SetResult DataGrid::set_items(std::string value)
{
    return Set(::vaml::ids::ItemsControl::Items, Value::ItemCollection(std::make_shared<ItemCollection>(item_collection_from_string(value))));
}

VAML_CORE_EXPORT
std::string DataGrid::items() const
{
    return dg_items_string(*this, ::vaml::ids::ItemsControl::Items);
}

VAML_CORE_EXPORT
SetResult DataGrid::set_items_source(std::string value)
{
    return Set(::vaml::ids::ItemsControl::ItemsSource, Value::ItemCollection(std::make_shared<ItemCollection>(item_collection_from_string(value))));
}

VAML_CORE_EXPORT
std::string DataGrid::items_source() const
{
    return dg_items_string(*this, ::vaml::ids::ItemsControl::ItemsSource);
}

VAML_CORE_EXPORT
void DataGrid::set_columns(std::vector<DataGridColumn> cols)
{
    cols_ = std::move(cols);
    InvalidateMeasure();
    InvalidateArrange();
}

VAML_CORE_EXPORT
const std::vector<DataGridColumn>& DataGrid::columns() const noexcept
{
    return cols_;
}

VAML_CORE_EXPORT
std::size_t DataGrid::add_column(DataGridColumn col)
{
    cols_.push_back(std::move(col));
    return cols_.size();
}

VAML_CORE_EXPORT
SetResult DataGrid::set_selected_index(std::int32_t index)
{
    const std::string itemSource = items().empty() ? items_source() : items();
    const auto itemList = split_datagrid_items(itemSource);
    const std::int32_t old = Get(::vaml::ids::Selector::SelectedIndex).get<int>();
    const std::int32_t clamped =
        itemList.empty() ? -1 : std::clamp<std::int32_t>(index, -1, static_cast<std::int32_t>(itemList.size()) - 1);
    const SetResult r = Set(::vaml::ids::Selector::SelectedIndex, Value::Int32(clamped));
    (void)Set(::vaml::ids::Selector::SelectedItem,
              Value::Object(clamped >= 0 && static_cast<std::size_t>(clamped) < itemList.size()
                                ? itemList[static_cast<std::size_t>(clamped)]
                                : std::string{}));
    if (r == vaml::SetResult::APPLIED && clamped != old)
    {
        apply_selection(clamped);
    }
    return r;
}

VAML_CORE_EXPORT
std::int32_t DataGrid::selected_index() const
{
    return Get(::vaml::ids::Selector::SelectedIndex).get<int>();
}

VAML_CORE_EXPORT
std::string DataGrid::selected_item() const
{
    return Get(::vaml::ids::Selector::SelectedItem).get<std::string>();
}

VAML_CORE_EXPORT
SetResult DataGrid::set_selection_unit(std::int32_t value)
{
    return Set(::vaml::ids::DataGrid::SelectionUnit, Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t DataGrid::selection_unit() const
{
    return Get(::vaml::ids::DataGrid::SelectionUnit).get<int>();
}

VAML_CORE_EXPORT
SetResult DataGrid::set_is_read_only(bool value)
{
    return Set(::vaml::ids::DataGrid::IsReadOnly, Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool DataGrid::is_read_only() const
{
    return Get(::vaml::ids::DataGrid::IsReadOnly).get<int>() != 0;
}

VAML_CORE_EXPORT
SetResult DataGrid::set_headers_visibility(std::int32_t value)
{
    return Set(::vaml::ids::DataGrid::HeadersVisibility, Value::Int32(value));
}

VAML_CORE_EXPORT
std::int32_t DataGrid::headers_visibility() const
{
    return Get(::vaml::ids::DataGrid::HeadersVisibility).get<int>();
}

VAML_CORE_EXPORT
SetResult DataGrid::set_auto_generate_columns(bool value)
{
    return Set(::vaml::ids::DataGrid::AutoGenerateColumns, Value::Int32(value ? 1 : 0));
}

VAML_CORE_EXPORT
bool DataGrid::auto_generate_columns() const
{
    return Get(::vaml::ids::DataGrid::AutoGenerateColumns).get<int>() != 0;
}

VAML_CORE_EXPORT
void DataGrid::set_current_cell(std::int32_t row, std::int32_t col)
{
    const std::string itemSource = items().empty() ? items_source() : items();
    const auto itemList = split_datagrid_items(itemSource);
    const std::int32_t rows = static_cast<std::int32_t>(itemList.size());
    const std::int32_t cols = static_cast<std::int32_t>(cols_.empty() ? (auto_generate_columns() ? 1 : 0) : cols_.size());
    // The editing/selection surface: clamp the current cell to the grid bounds.
    const std::int32_t crow = std::clamp<std::int32_t>(row, -1, rows - 1);
    const std::int32_t ccol = std::clamp<std::int32_t>(col, -1, cols - 1);
    (void)crow;
    (void)ccol;
    (void)set_selected_index(row);
}

VAML_CORE_EXPORT
std::int32_t DataGrid::current_row() const noexcept
{
    return std::max<std::int32_t>(0, selected_index());
}

VAML_CORE_EXPORT
std::int32_t DataGrid::current_column() const noexcept
{
    return 0;
}

VAML_CORE_EXPORT
void DataGrid::apply_selection(std::int32_t newIndex)
{
    (void)newIndex;
    onSelectionChanged_.fire();
    vaml::RoutedEventArgs args;
    args.source = this;
    args.originalSource = this;
    RaiseEvent(vaml::RoutedEvent::registered("SelectionChanged", RouteEventDirection::Bubble), args);
}

VAML_CORE_EXPORT
Size DataGrid::MeasureOverride(const Size& available)
{
    const std::string itemSource = items().empty() ? items_source() : items();
    const auto itemList = split_datagrid_items(itemSource);
    const std::size_t ncols = cols_.empty() ? (auto_generate_columns() ? 1 : 0) : cols_.size();
    // The list/grid fill measures to ~22px/row + a 24px header band.
    const float headerH = headers_visibility() != 0 ? 24.0f : 0.0f;
    const float bodyH = static_cast<float>(itemList.size()) * 22.0f;
    const float w = std::isfinite(available.width) && available.width > 0.0f ? available.width : static_cast<float>(ncols) * 100.0f;
    const float h = std::isfinite(available.height) && available.height > 0.0f ? available.height : headerH + bodyH;
    return Size{ std::max(0.0f, w), std::max(0.0f, h) };
}

} // namespace vaml
