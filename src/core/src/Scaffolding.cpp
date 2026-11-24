// S550 (Sprint 11m) — the derived-base + scaffolding surface.
//
// item-container / header / presenter / panel + collection-value scaffolding
// that the closed controls' selector behavior and the DAG's closure-under-
// ancestry invariant require to be loadable. Each is a REAL re-based UIElement
// (or DependencyObject resource type) registered as a built-in, classified.
// ZERO MINIMAL REAL.
//
// WPF-faithful parent branches per the WPF source review (see Scaffolding.h).
// The FULL WPF container machinery (ItemContainerGenerator recycling, the
// VirtualizingPanel item-host logic, the GridViewColumn collection converter)
// is consumed by the DONE control steps (S552/S494/S473) + S556's mechanism
// layer — recorded NO-GAP at that step.
//
// ADR-011 held (all surface = core data; render stays in the vulkan
// classifier). ADR-018: zero new locks.

#include "vaml/core/Scaffolding.h"

#include "vaml/core/DataTemplate.h" // DataTemplate for the ItemContainerTemplate base
#include "vaml/core/DependencyProperty.h" // DependencyProperty::Register (the DP closure)
#include "vaml/core/Element.h"      // PropertyId helpers
#include "vaml/core/PropertyId.h"
#include "vaml/core/Value.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace vaml {

// ---------------------------------------------------------------------------
// Panel — S1501 (dep:S1500): EXTRACTED to src/Panel.cpp. WPF Panel declares NO
// layout override at all (FrameworkElement.MeasureOverride -> Size(0,0),
// FrameworkElement.cs:5077-5080; ArrangeOverride -> finalSize, :5111-5114), so
// the max-child measure / fill-children arrange that lived here was an
// invention and is DELETED rather than moved.
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Decorator — the abstract single-child adornment base.
// ---------------------------------------------------------------------------
VAML_CORE_EXPORT
Decorator::Decorator() = default;
VAML_CORE_EXPORT
Decorator::~Decorator() = default;

VAML_CORE_EXPORT
void Decorator::set_content(std::unique_ptr<UIElement> child)
{
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }
    content_ = nullptr;
    if (!child)
    {
        InvalidateMeasure();
        InvalidateArrange();
        return;
    }
    UIElement* raw = child.get();
    add_child(std::move(child));
    content_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}

VAML_CORE_EXPORT
UIElement* Decorator::content() const noexcept { return content_; }

VAML_CORE_EXPORT
Size Decorator::MeasureOverride(const Size& available)
{
    if (content_)
    {
        content_->Measure(available);
        return content_->desired_size();
    }
    return Size{ 0.0f, 0.0f };
}

VAML_CORE_EXPORT
vaml::Size Decorator::ArrangeOverride(vaml::Size finalSize)
{
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    if (content_)
    {
        content_->Arrange(finalSlot);
    }
    return finalSize; // ink == slot
}

// ---------------------------------------------------------------------------
// ComboBoxItem
// ---------------------------------------------------------------------------
namespace {
void ensure_comboboxitem_properties_registered()
{
    static bool registered = false;
    if (registered) return;
    registered = true;
    (void)DependencyProperty::Register(
        "IsSelected", ValueType::Int32, "ComboBoxItem",
        PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    (void)DependencyProperty::Register(
        "IsHighlighted", ValueType::Int32, "ComboBoxItem",
        PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
}
} // namespace

VAML_CORE_EXPORT
ComboBoxItem::ComboBoxItem() { ensure_comboboxitem_properties_registered(); }

VAML_CORE_EXPORT
SetResult ComboBoxItem::set_is_selected(bool value)
{
    return Set(PropertyId::of("IsSelected","ComboBoxItem"), Value::Int32(value ? 1 : 0));
}
VAML_CORE_EXPORT
bool ComboBoxItem::is_selected() const
{
    return Get(PropertyId::of("IsSelected","ComboBoxItem")).get<int>() != 0;
}
VAML_CORE_EXPORT
SetResult ComboBoxItem::set_is_highlighted(bool value)
{
    return Set(PropertyId::of("IsHighlighted","ComboBoxItem"), Value::Int32(value ? 1 : 0));
}
VAML_CORE_EXPORT
bool ComboBoxItem::is_highlighted() const
{
    return Get(PropertyId::of("IsHighlighted","ComboBoxItem")).get<int>() != 0;
}
VAML_CORE_EXPORT
void ComboBoxItem::set_content(std::unique_ptr<UIElement> child)
{
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }
    content_ = nullptr;
    if (!child) { InvalidateMeasure(); InvalidateArrange(); return; }
    UIElement* raw = child.get();
    add_child(std::move(child));
    content_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}
VAML_CORE_EXPORT
UIElement* ComboBoxItem::content() const noexcept { return content_; }
VAML_CORE_EXPORT
Size ComboBoxItem::MeasureOverride(const Size& available)
{
    if (content_) { content_->Measure(available); return content_->desired_size(); }
    return Size{ 0.0f, 0.0f };
}
VAML_CORE_EXPORT
vaml::Size ComboBoxItem::ArrangeOverride(vaml::Size finalSize)
{
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    if (content_) content_->Arrange(finalSlot);
    return finalSize; // ink == slot
}

// ---------------------------------------------------------------------------
// ListBoxItem
// ---------------------------------------------------------------------------
namespace {
void ensure_listboxitem_properties_registered()
{
    static bool registered = false;
    if (registered) return;
    registered = true;
    (void)DependencyProperty::Register(
        "IsSelected", ValueType::Int32, "ListBoxItem",
        PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
    (void)DependencyProperty::Register(
        "IsHighlighted", ValueType::Int32, "ListBoxItem",
        PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
}
} // namespace

VAML_CORE_EXPORT
ListBoxItem::ListBoxItem() { ensure_listboxitem_properties_registered(); }

VAML_CORE_EXPORT
SetResult ListBoxItem::set_is_selected(bool value)
{
    return Set(PropertyId::of("IsSelected","ListBoxItem"), Value::Int32(value ? 1 : 0));
}
VAML_CORE_EXPORT
bool ListBoxItem::is_selected() const
{
    return Get(PropertyId::of("IsSelected","ListBoxItem")).get<int>() != 0;
}
VAML_CORE_EXPORT
SetResult ListBoxItem::set_is_highlighted(bool value)
{
    return Set(PropertyId::of("IsHighlighted","ListBoxItem"), Value::Int32(value ? 1 : 0));
}
VAML_CORE_EXPORT
bool ListBoxItem::is_highlighted() const
{
    return Get(PropertyId::of("IsHighlighted","ListBoxItem")).get<int>() != 0;
}
VAML_CORE_EXPORT
void ListBoxItem::set_content(std::unique_ptr<UIElement> child)
{
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }
    content_ = nullptr;
    if (!child) { InvalidateMeasure(); InvalidateArrange(); return; }
    UIElement* raw = child.get();
    add_child(std::move(child));
    content_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}
VAML_CORE_EXPORT
UIElement* ListBoxItem::content() const noexcept { return content_; }
VAML_CORE_EXPORT
Size ListBoxItem::MeasureOverride(const Size& available)
{
    if (content_) { content_->Measure(available); return content_->desired_size(); }
    return Size{ 0.0f, 0.0f };
}
VAML_CORE_EXPORT
vaml::Size ListBoxItem::ArrangeOverride(vaml::Size finalSize)
{
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    if (content_) content_->Arrange(finalSlot);
    return finalSize; // ink == slot
}

// ---------------------------------------------------------------------------
// ListViewItem
// ---------------------------------------------------------------------------
VAML_CORE_EXPORT
ListViewItem::ListViewItem() = default;

// ---------------------------------------------------------------------------
// StatusBarItem
// ---------------------------------------------------------------------------
VAML_CORE_EXPORT
StatusBarItem::StatusBarItem() = default;
VAML_CORE_EXPORT
void StatusBarItem::set_content(std::unique_ptr<UIElement> child)
{
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }
    content_ = nullptr;
    if (!child) { InvalidateMeasure(); InvalidateArrange(); return; }
    UIElement* raw = child.get();
    add_child(std::move(child));
    content_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}
VAML_CORE_EXPORT
UIElement* StatusBarItem::content() const noexcept { return content_; }
VAML_CORE_EXPORT
Size StatusBarItem::MeasureOverride(const Size& available)
{
    if (content_) { content_->Measure(available); return content_->desired_size(); }
    return Size{ 0.0f, 0.0f };
}
VAML_CORE_EXPORT
vaml::Size StatusBarItem::ArrangeOverride(vaml::Size finalSize)
{
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    if (content_) content_->Arrange(finalSlot);
    return finalSize; // ink == slot
}

// ---------------------------------------------------------------------------
// GroupItem
// ---------------------------------------------------------------------------
namespace {
void ensure_groupitem_properties_registered()
{
    static bool registered = false;
    if (registered) return;
    registered = true;
    (void)DependencyProperty::Register(
        "IsExpanded", ValueType::Int32, "GroupItem",
        PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None));
}
} // namespace

VAML_CORE_EXPORT
GroupItem::GroupItem() { ensure_groupitem_properties_registered(); }

VAML_CORE_EXPORT
SetResult GroupItem::set_is_expanded(bool value)
{
    return Set(PropertyId::of("IsExpanded","GroupItem"), Value::Int32(value ? 1 : 0));
}
VAML_CORE_EXPORT
bool GroupItem::is_expanded() const
{
    return Get(PropertyId::of("IsExpanded","GroupItem")).get<int>() != 0;
}
VAML_CORE_EXPORT
void GroupItem::set_content(std::unique_ptr<UIElement> child)
{
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }
    content_ = nullptr;
    if (!child) { InvalidateMeasure(); InvalidateArrange(); return; }
    UIElement* raw = child.get();
    add_child(std::move(child));
    content_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}
VAML_CORE_EXPORT
UIElement* GroupItem::content() const noexcept { return content_; }
VAML_CORE_EXPORT
Size GroupItem::MeasureOverride(const Size& available)
{
    if (content_) { content_->Measure(available); return content_->desired_size(); }
    return Size{ 0.0f, 0.0f };
}
VAML_CORE_EXPORT
vaml::Size GroupItem::ArrangeOverride(vaml::Size finalSize)
{
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    if (content_) content_->Arrange(finalSlot);
    return finalSize; // ink == slot
}

// ---------------------------------------------------------------------------
// DataGridRow / DataGridCell
// ---------------------------------------------------------------------------
VAML_CORE_EXPORT
DataGridRow::DataGridRow() = default;
VAML_CORE_EXPORT
void DataGridRow::set_content(std::unique_ptr<UIElement> child)
{
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }
    content_ = nullptr;
    if (!child) { InvalidateMeasure(); InvalidateArrange(); return; }
    UIElement* raw = child.get();
    add_child(std::move(child));
    content_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}
VAML_CORE_EXPORT
UIElement* DataGridRow::content() const noexcept { return content_; }
VAML_CORE_EXPORT
Size DataGridRow::MeasureOverride(const Size& available)
{
    if (content_) { content_->Measure(available); return content_->desired_size(); }
    return Size{ 0.0f, 0.0f };
}
VAML_CORE_EXPORT
vaml::Size DataGridRow::ArrangeOverride(vaml::Size finalSize)
{
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    if (content_) content_->Arrange(finalSlot);
    return finalSize; // ink == slot
}

VAML_CORE_EXPORT
DataGridCell::DataGridCell() = default;
VAML_CORE_EXPORT
void DataGridCell::set_content(std::unique_ptr<UIElement> child)
{
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }
    content_ = nullptr;
    if (!child) { InvalidateMeasure(); InvalidateArrange(); return; }
    UIElement* raw = child.get();
    add_child(std::move(child));
    content_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}
VAML_CORE_EXPORT
UIElement* DataGridCell::content() const noexcept { return content_; }
VAML_CORE_EXPORT
Size DataGridCell::MeasureOverride(const Size& available)
{
    if (content_) { content_->Measure(available); return content_->desired_size(); }
    return Size{ 0.0f, 0.0f };
}
VAML_CORE_EXPORT
vaml::Size DataGridCell::ArrangeOverride(vaml::Size finalSize)
{
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    if (content_) content_->Arrange(finalSlot);
    return finalSize; // ink == slot
}

// ---------------------------------------------------------------------------
// ItemsPresenter
// ---------------------------------------------------------------------------
VAML_CORE_EXPORT
ItemsPresenter::ItemsPresenter() = default;
VAML_CORE_EXPORT
void ItemsPresenter::set_items_host(std::unique_ptr<UIElement> host)
{
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }
    host_ = nullptr;
    if (!host) { InvalidateMeasure(); InvalidateArrange(); return; }
    UIElement* raw = host.get();
    add_child(std::move(host));
    host_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}
VAML_CORE_EXPORT
UIElement* ItemsPresenter::items_host() const noexcept { return host_; }
VAML_CORE_EXPORT
Size ItemsPresenter::MeasureOverride(const Size& available)
{
    if (host_) { host_->Measure(available); return host_->desired_size(); }
    return Size{ 0.0f, 0.0f };
}
VAML_CORE_EXPORT
vaml::Size ItemsPresenter::ArrangeOverride(vaml::Size finalSize)
{
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    if (host_) host_->Arrange(finalSlot);
    return finalSize; // ink == slot
}

// ---------------------------------------------------------------------------
// ItemsPanelTemplate
// ---------------------------------------------------------------------------
VAML_CORE_EXPORT
ItemsPanelTemplate::ItemsPanelTemplate() = default;
VAML_CORE_EXPORT
ItemsPanelTemplate::~ItemsPanelTemplate() = default;

VAML_CORE_EXPORT
void ItemsPanelTemplate::set_panel_root(std::unique_ptr<UIElement> root)
{
    panel_root_ = std::move(root);
}

VAML_CORE_EXPORT
std::unique_ptr<UIElement> ItemsPanelTemplate::load_items_panel() const
{
    if (!panel_root_)
    {
        return nullptr;
    }
    // Deep-clone the authored panel spec into a FRESH, independent panel
    // (the template is a spec, never a live shared node). The S500 generic
    // clone_element reconstructs the authored UIElement subtree by concrete
    // type + copies the authored DPs + recursively clones children.
    return vaml::clone_element(*panel_root_);
}

// ---------------------------------------------------------------------------
// ItemContainerTemplate
// ---------------------------------------------------------------------------
VAML_CORE_EXPORT
ItemContainerTemplate::ItemContainerTemplate() = default;

// ---------------------------------------------------------------------------
// GridView signature types (value types — implement inline where small)
// ---------------------------------------------------------------------------
VAML_CORE_EXPORT
void GridViewColumnCollection::add(GridViewColumn col)
{
    cols_.push_back(std::move(col));
}

VAML_CORE_EXPORT
GridViewRowPresenterBase::GridViewRowPresenterBase() = default;
VAML_CORE_EXPORT
GridViewRowPresenterBase::~GridViewRowPresenterBase() = default;
VAML_CORE_EXPORT
void GridViewRowPresenterBase::set_columns(GridViewColumnCollection cols)
{
    cols_ = std::move(cols);
}
VAML_CORE_EXPORT
const GridViewColumnCollection& GridViewRowPresenterBase::columns() const noexcept
{
    return cols_;
}

VAML_CORE_EXPORT
GridViewRowPresenter::GridViewRowPresenter() = default;
VAML_CORE_EXPORT
Size GridViewRowPresenter::MeasureOverride(const Size& available)
{
    // The data-row presenter measures as wide as the sum of its columns (within
    // the offered width). No per-cell children here (cells are authored under
    // the row); the column widths drive the row extent.
    float w = 0.0f;
    for (std::size_t i = 0; i < cols_.size(); ++i)
    {
        w += cols_.at(i).width();
    }
    if (available.width < w) w = available.width;
    return Size{ w, available.height };
}

VAML_CORE_EXPORT
GridViewHeaderRowPresenter::GridViewHeaderRowPresenter() = default;
VAML_CORE_EXPORT
Size GridViewHeaderRowPresenter::MeasureOverride(const Size& available)
{
    float w = 0.0f;
    for (std::size_t i = 0; i < cols_.size(); ++i)
    {
        w += cols_.at(i).width();
    }
    if (available.width < w) w = available.width;
    return Size{ w, available.height };
}

namespace {
void ensure_gridviewcolumnheader_properties_registered()
{
    static bool registered = false;
    if (registered) return;
    registered = true;
    (void)DependencyProperty::Register(
        "ColumnHeaderRole", ValueType::Int32, "GridViewColumnHeader",
        PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
}
} // namespace

VAML_CORE_EXPORT
GridViewColumnHeader::GridViewColumnHeader() { ensure_gridviewcolumnheader_properties_registered(); }
VAML_CORE_EXPORT
SetResult GridViewColumnHeader::set_column_header_role(std::int32_t value)
{
    return Set(PropertyId::of("ColumnHeaderRole","GridViewColumnHeader"), Value::Int32(value));
}
VAML_CORE_EXPORT
std::int32_t GridViewColumnHeader::column_header_role() const
{
    return Get(PropertyId::of("ColumnHeaderRole","GridViewColumnHeader")).get<int>();
}
VAML_CORE_EXPORT
void GridViewColumnHeader::set_content(std::unique_ptr<UIElement> child)
{
    while (child_count() > 0)
    {
        [[maybe_unused]] std::size_t remaining = remove_child(0);
    }
    content_ = nullptr;
    if (!child) { InvalidateMeasure(); InvalidateArrange(); return; }
    UIElement* raw = child.get();
    add_child(std::move(child));
    content_ = raw;
    InvalidateMeasure();
    InvalidateArrange();
}
VAML_CORE_EXPORT
UIElement* GridViewColumnHeader::content() const noexcept { return content_; }
VAML_CORE_EXPORT
Size GridViewColumnHeader::MeasureOverride(const Size& available)
{
    if (content_) { content_->Measure(available); return content_->desired_size(); }
    return Size{ 0.0f, 0.0f };
}
VAML_CORE_EXPORT
vaml::Size GridViewColumnHeader::ArrangeOverride(vaml::Size finalSize)
{
    const vaml::Rect finalSlot{ layout_offset().x, layout_offset().y, finalSize.width, finalSize.height };
    if (content_) content_->Arrange(finalSlot);
    return finalSize; // ink == slot
}

namespace {
void ensure_gridview_properties_registered()
{
    static bool registered = false;
    if (registered) return;
    registered = true;
    (void)DependencyProperty::Register(
        "ColumnHeaderContainerStyle", ValueType::String, "GridView",
        PropertyMetadata::WithDefault(Value::String(std::string{}), PropertyFlags::None));
}
} // namespace

VAML_CORE_EXPORT
GridView::GridView() { ensure_gridview_properties_registered(); }
VAML_CORE_EXPORT
GridView::~GridView() = default;
VAML_CORE_EXPORT
void GridView::set_columns(GridViewColumnCollection cols)
{
    cols_ = std::move(cols);
}
VAML_CORE_EXPORT
const GridViewColumnCollection& GridView::columns() const noexcept { return cols_; }
VAML_CORE_EXPORT
SetResult GridView::set_column_header_container_style(std::string value)
{
    return Set(PropertyId::of("ColumnHeaderContainerStyle","GridView"), Value::String(std::move(value)));
}
VAML_CORE_EXPORT
std::string GridView::column_header_container_style() const
{
    return Get(PropertyId::of("ColumnHeaderContainerStyle","GridView")).get<std::string>();
}

// ---------------------------------------------------------------------------
// VirtualizingPanel / VirtualizingStackPanel / SelectiveScrollingGrid
// S1501 (dep:S1500) — source-exact (VirtualizingPanel.cs / VirtualizingStackPanel
// .cs / SelectiveScrollingGrid.cs:14). Three FALSE identities are REMOVED here:
//   * ("IsVirtualizing","VirtualizingStackPanel") registered as Int32 — DELETED;
//     the DP is owned by VirtualizingPanel as a BOOL default TRUE
//     (VirtualizingPanel.cs:53-56) and VSP only ALIASES that identity
//     (VirtualizingStackPanel.cs:1748-1749).
//   * the invented VirtualizingStackPanel Measure/Arrange — DELETED (its layout
//     is `StackPanel::StackMeasureHelper`/`StackArrangeHelper`, Stack.cs:543/
//     :711, consumed at VirtualizingStackPanel.cs:3256/:3261).
//   * SelectiveScrollingGrid : VirtualizingPanel — RE-BASED onto Grid
//     (SelectiveScrollingGrid.cs:14).
// ---------------------------------------------------------------------------
namespace {

void register_virtualizingpanel_properties()
{
    // VirtualizingPanel.cs:53-56
    (void)DependencyProperty::Register(
        "IsVirtualizing", ValueType::Bool, "VirtualizingPanel",
        PropertyMetadata::WithDefault(Value::Bool(true),
                                      PropertyFlags::AffectsMeasure));
    // VirtualizingPanel.cs:87-90
    (void)DependencyProperty::Register(
        "VirtualizationMode", ValueType::Int32, "VirtualizingPanel",
        PropertyMetadata::WithDefault(
            Value::Int32(static_cast<std::int32_t>(VirtualizationMode::Standard)),
            PropertyFlags::AffectsMeasure));
    // VirtualizingPanel.cs:119-123
    (void)DependencyProperty::Register(
        "IsVirtualizingWhenGrouping", ValueType::Bool, "VirtualizingPanel",
        PropertyMetadata::WithDefault(Value::Bool(false),
                                      PropertyFlags::AffectsMeasure));
    // VirtualizingPanel.cs:151-154 — default Item (ordinal 1, ScrollUnit.cs:10-16)
    (void)DependencyProperty::Register(
        "ScrollUnit", ValueType::Int32, "VirtualizingPanel",
        PropertyMetadata::WithDefault(
            Value::Int32(static_cast<std::int32_t>(ScrollUnit::Item)),
            PropertyFlags::AffectsMeasure));
    // VirtualizingPanel.cs:184-187 — the cache length is a pair of doubles; VAML
    // carries it on the Double path (the uniform length) and the unit separately.
    (void)DependencyProperty::Register(
        "CacheLength", ValueType::Double, "VirtualizingPanel",
        PropertyMetadata::WithDefault(Value::Double(1.0),
                                      PropertyFlags::AffectsMeasure));
    // VirtualizingPanel.cs:219-222 — default Page (ordinal 2,
    // VirtualizationCacheLength.cs:22-34)
    (void)DependencyProperty::Register(
        "CacheLengthUnit", ValueType::Int32, "VirtualizingPanel",
        PropertyMetadata::WithDefault(
            Value::Int32(static_cast<std::int32_t>(VirtualizationCacheLengthUnit::Page)),
            PropertyFlags::AffectsMeasure));
    // VirtualizingPanel.cs:251-254
    (void)DependencyProperty::Register(
        "IsContainerVirtualizable", ValueType::Bool, "VirtualizingPanel",
        PropertyMetadata::WithDefault(Value::Bool(true), PropertyFlags::None));
    // VirtualizingPanel.cs:283-286 (internal)
    (void)DependencyProperty::Register(
        "ShouldCacheContainerSize", ValueType::Bool, "VirtualizingPanel",
        PropertyMetadata::WithDefault(Value::Bool(false), PropertyFlags::None));
}

void ensure_virtualizingpanel_properties_registered()
{
    static bool registered = false;
    if (registered) return;
    registered = true;
    register_virtualizingpanel_properties();
}

void register_virtualizingstackpanel_properties()
{
    // VirtualizingStackPanel.cs:1789-1796 — Orientation is a GENUINE SECOND
    // registration (StackPanel's pair at Stack.cs:301-311 is distinct).
    (void)DependencyProperty::Register(
        "Orientation", ValueType::Int32, "VirtualizingStackPanel",
        PropertyMetadata::WithDefault(
            Value::Int32(static_cast<std::int32_t>(Orientation::Vertical)),
            PropertyFlags::AffectsMeasure));
}

void ensure_virtualizingstackpanel_properties_registered()
{
    static bool registered = false;
    if (registered) return;
    registered = true;
    register_virtualizingstackpanel_properties();
}

} // namespace

VAML_CORE_EXPORT
VirtualizingPanel::VirtualizingPanel()
{
    ensure_virtualizingpanel_properties_registered();
}

// --- the eight attached DPs (get/set pairs are ATTACHED: the value is stored on
// --- the ItemsControl that hosts the panel, never on the panel itself).
VAML_CORE_EXPORT
SetResult VirtualizingPanel::set_is_virtualizing(DependencyObject& obj, bool value)
{
    return obj.Set(PropertyId::of("IsVirtualizing", "VirtualizingPanel"), Value::Bool(value));
}
VAML_CORE_EXPORT
bool VirtualizingPanel::is_virtualizing(const DependencyObject& obj)
{
    return obj.Get(PropertyId::of("IsVirtualizing", "VirtualizingPanel")).get<bool>();
}
VAML_CORE_EXPORT
const DependencyProperty& VirtualizingPanel::is_virtualizing_property()
{
    ensure_virtualizingpanel_properties_registered();
    return DependencyProperty::Get("IsVirtualizing", "VirtualizingPanel");
}

VAML_CORE_EXPORT
SetResult VirtualizingPanel::set_virtualization_mode(DependencyObject& obj,
                                                     VirtualizationMode value)
{
    return obj.Set(PropertyId::of("VirtualizationMode", "VirtualizingPanel"),
                   Value::Int32(static_cast<std::int32_t>(value)));
}
VAML_CORE_EXPORT
VirtualizationMode VirtualizingPanel::virtualization_mode(const DependencyObject& obj)
{
    return static_cast<VirtualizationMode>(
        obj.Get(PropertyId::of("VirtualizationMode", "VirtualizingPanel")).get<std::int32_t>());
}
VAML_CORE_EXPORT
const DependencyProperty& VirtualizingPanel::virtualization_mode_property()
{
    ensure_virtualizingpanel_properties_registered();
    return DependencyProperty::Get("VirtualizationMode", "VirtualizingPanel");
}

VAML_CORE_EXPORT
SetResult VirtualizingPanel::set_is_virtualizing_when_grouping(DependencyObject& obj, bool value)
{
    return obj.Set(PropertyId::of("IsVirtualizingWhenGrouping", "VirtualizingPanel"),
                   Value::Bool(value));
}
VAML_CORE_EXPORT
bool VirtualizingPanel::is_virtualizing_when_grouping(const DependencyObject& obj)
{
    return obj.Get(PropertyId::of("IsVirtualizingWhenGrouping", "VirtualizingPanel")).get<bool>();
}
VAML_CORE_EXPORT
const DependencyProperty& VirtualizingPanel::is_virtualizing_when_grouping_property()
{
    ensure_virtualizingpanel_properties_registered();
    return DependencyProperty::Get("IsVirtualizingWhenGrouping", "VirtualizingPanel");
}

VAML_CORE_EXPORT
SetResult VirtualizingPanel::set_scroll_unit(DependencyObject& obj, ScrollUnit value)
{
    return obj.Set(PropertyId::of("ScrollUnit", "VirtualizingPanel"),
                   Value::Int32(static_cast<std::int32_t>(value)));
}
VAML_CORE_EXPORT
ScrollUnit VirtualizingPanel::scroll_unit(const DependencyObject& obj)
{
    return static_cast<ScrollUnit>(
        obj.Get(PropertyId::of("ScrollUnit", "VirtualizingPanel")).get<std::int32_t>());
}
VAML_CORE_EXPORT
const DependencyProperty& VirtualizingPanel::scroll_unit_property()
{
    ensure_virtualizingpanel_properties_registered();
    return DependencyProperty::Get("ScrollUnit", "VirtualizingPanel");
}

VAML_CORE_EXPORT
SetResult VirtualizingPanel::set_cache_length(DependencyObject& obj,
                                              VirtualizationCacheLength value)
{
    // The Double path carries the UNIFORM cache length (the pair's before/after
    // are equal for the uniform form, VirtualizationCacheLength.cs:50-60).
    return obj.Set(PropertyId::of("CacheLength", "VirtualizingPanel"),
                   Value::Double(value.cache_before_viewport()));
}
VAML_CORE_EXPORT
VirtualizationCacheLength VirtualizingPanel::cache_length(const DependencyObject& obj)
{
    return VirtualizationCacheLength(
        obj.Get(PropertyId::of("CacheLength", "VirtualizingPanel")).get<double>());
}
VAML_CORE_EXPORT
const DependencyProperty& VirtualizingPanel::cache_length_property()
{
    ensure_virtualizingpanel_properties_registered();
    return DependencyProperty::Get("CacheLength", "VirtualizingPanel");
}

VAML_CORE_EXPORT
SetResult VirtualizingPanel::set_cache_length_unit(DependencyObject& obj,
                                                   VirtualizationCacheLengthUnit value)
{
    return obj.Set(PropertyId::of("CacheLengthUnit", "VirtualizingPanel"),
                   Value::Int32(static_cast<std::int32_t>(value)));
}
VAML_CORE_EXPORT
VirtualizationCacheLengthUnit VirtualizingPanel::cache_length_unit(const DependencyObject& obj)
{
    return static_cast<VirtualizationCacheLengthUnit>(
        obj.Get(PropertyId::of("CacheLengthUnit", "VirtualizingPanel")).get<std::int32_t>());
}
VAML_CORE_EXPORT
const DependencyProperty& VirtualizingPanel::cache_length_unit_property()
{
    ensure_virtualizingpanel_properties_registered();
    return DependencyProperty::Get("CacheLengthUnit", "VirtualizingPanel");
}

VAML_CORE_EXPORT
SetResult VirtualizingPanel::set_is_container_virtualizable(DependencyObject& obj, bool value)
{
    return obj.Set(PropertyId::of("IsContainerVirtualizable", "VirtualizingPanel"),
                   Value::Bool(value));
}
VAML_CORE_EXPORT
bool VirtualizingPanel::is_container_virtualizable(const DependencyObject& obj)
{
    return obj.Get(PropertyId::of("IsContainerVirtualizable", "VirtualizingPanel")).get<bool>();
}
VAML_CORE_EXPORT
const DependencyProperty& VirtualizingPanel::is_container_virtualizable_property()
{
    ensure_virtualizingpanel_properties_registered();
    return DependencyProperty::Get("IsContainerVirtualizable", "VirtualizingPanel");
}

VAML_CORE_EXPORT
SetResult VirtualizingPanel::set_should_cache_container_size(DependencyObject& obj, bool value)
{
    return obj.Set(PropertyId::of("ShouldCacheContainerSize", "VirtualizingPanel"),
                   Value::Bool(value));
}
VAML_CORE_EXPORT
bool VirtualizingPanel::should_cache_container_size(const DependencyObject& obj)
{
    return obj.Get(PropertyId::of("ShouldCacheContainerSize", "VirtualizingPanel")).get<bool>();
}
VAML_CORE_EXPORT
const DependencyProperty& VirtualizingPanel::should_cache_container_size_property()
{
    ensure_virtualizingpanel_properties_registered();
    return DependencyProperty::Get("ShouldCacheContainerSize", "VirtualizingPanel");
}

// --- core virtuals (VirtualizingPanel.cs:29, :44) --------------------------
VAML_CORE_EXPORT
bool VirtualizingPanel::can_hierarchically_scroll_and_virtualize_core() const
{
    return false; // VirtualizingPanel.cs:29-32
}
VAML_CORE_EXPORT
double VirtualizingPanel::get_item_offset_core(const UIElement& child) const
{
    (void)child;
    return 0.0; // VirtualizingPanel.cs:44-47
}

// --- child mutation for the item generators (:409-459) ---------------------
VAML_CORE_EXPORT
void VirtualizingPanel::add_internal_child(std::unique_ptr<UIElement> child)
{
    // Panel.cs:709-730's AddChildren path lands here: a generator-owned child is
    // appended WITHOUT the IsItemsHost user-child refusal (it IS the host's
    // content), so the UIElement append is called directly.
    UIElement::add_child(std::move(child));
}
VAML_CORE_EXPORT
void VirtualizingPanel::insert_internal_child(std::size_t index,
                                             std::unique_ptr<UIElement> child)
{
    // (:422). Insert at a logical index; the children collection stays
    // insertion-ordered and the z-LUT is re-derived on the next visual read.
    if (index >= child_count())
    {
        add_internal_child(std::move(child));
        return;
    }
    std::vector<std::unique_ptr<UIElement>> tail;
    for (std::size_t i = index; i < child_count();)
    {
        tail.push_back(take_child(i));
    }
    add_internal_child(std::move(child));
    for (auto& t : tail)
    {
        UIElement::add_child(std::move(t));
    }
}
VAML_CORE_EXPORT
void VirtualizingPanel::remove_internal_child_range(std::size_t index, std::size_t count)
{
    // (:435) — remove `count` children starting at `index`.
    for (std::size_t removed = 0; removed < count; ++removed)
    {
        if (index >= child_count())
        {
            return;
        }
        (void)remove_child(index);
    }
}
VAML_CORE_EXPORT
void VirtualizingPanel::add_internal_child(UIElement& items_control,
                                           std::unique_ptr<UIElement> child)
{
    if (auto* panel = dynamic_cast<VirtualizingPanel*>(&items_control))
    {
        panel->add_internal_child(std::move(child));
    }
}
VAML_CORE_EXPORT
void VirtualizingPanel::insert_internal_child(UIElement& items_control, std::size_t index,
                                              std::unique_ptr<UIElement> child)
{
    if (auto* panel = dynamic_cast<VirtualizingPanel*>(&items_control))
    {
        panel->insert_internal_child(index, std::move(child));
    }
}
VAML_CORE_EXPORT
void VirtualizingPanel::remove_internal_child_range(UIElement& items_control,
                                                    std::size_t index, std::size_t count)
{
    if (auto* panel = dynamic_cast<VirtualizingPanel*>(&items_control))
    {
        panel->remove_internal_child_range(index, count);
    }
}

// --- generator-facing virtuals (:464, :478, :486, :502) --------------------
VAML_CORE_EXPORT
void VirtualizingPanel::on_items_changed() {}
VAML_CORE_EXPORT
bool VirtualizingPanel::should_items_change_affect_layout_core() const
{
    return true; // VirtualizingPanel.cs:478-483
}
VAML_CORE_EXPORT
void VirtualizingPanel::on_clear_children() {}
VAML_CORE_EXPORT
void VirtualizingPanel::bring_index_into_view(int index)
{
    (void)index;
}

// --- Panel generator hook counterparts (attached at S1501-E) ---------------
VAML_CORE_EXPORT
void VirtualizingPanel::on_clear_children_internal() {}
VAML_CORE_EXPORT
void VirtualizingPanel::generate_children() {}
VAML_CORE_EXPORT
bool VirtualizingPanel::on_items_changed_internal(std::int32_t action,
                                                  std::int32_t position,
                                                  std::int32_t count)
{
    (void)action;
    (void)position;
    (void)count;
    return should_items_change_affect_layout_core();
}

VAML_CORE_EXPORT
VirtualizingStackPanel::VirtualizingStackPanel()
{
    ensure_virtualizingstackpanel_properties_registered();
}
VAML_CORE_EXPORT
SetResult VirtualizingStackPanel::set_orientation(Orientation value)
{
    return Set(PropertyId::of("Orientation", "VirtualizingStackPanel"),
               Value::Int32(static_cast<std::int32_t>(value)));
}
VAML_CORE_EXPORT
Orientation VirtualizingStackPanel::orientation() const
{
    return static_cast<Orientation>(
        Get(PropertyId::of("Orientation", "VirtualizingStackPanel")).get<std::int32_t>());
}
VAML_CORE_EXPORT
const DependencyProperty& VirtualizingStackPanel::orientation_property()
{
    ensure_virtualizingstackpanel_properties_registered();
    return DependencyProperty::Get("Orientation", "VirtualizingStackPanel");
}
VAML_CORE_EXPORT
const DependencyProperty& VirtualizingStackPanel::is_virtualizing_property()
{
    // VirtualizingStackPanel.cs:1748-1749 — `public static new readonly
    // DependencyProperty IsVirtualizingProperty = VirtualizingPanel.IsVirtualizingProperty;`
    // An ALIAS of the base-owned identity, never a second registration.
    return VirtualizingPanel::is_virtualizing_property();
}
VAML_CORE_EXPORT
const DependencyProperty& VirtualizingStackPanel::virtualization_mode_property()
{
    // VirtualizingStackPanel.cs:1755-1756 — same alias pattern.
    return VirtualizingPanel::virtualization_mode_property();
}
VAML_CORE_EXPORT
Orientation VirtualizingStackPanel::logical_orientation() const
{
    return orientation(); // VirtualizingStackPanel.cs:1772-1776
}
VAML_CORE_EXPORT
bool VirtualizingStackPanel::has_logical_orientation() const
{
    return true; // VirtualizingStackPanel.cs:1778-1783
}

namespace {
void ensure_selectivescrollinggrid_properties_registered()
{
    static bool registered = false;
    if (registered) return;
    registered = true;
    (void)DependencyProperty::Register(
        "SelectiveScrollingOrientation", ValueType::Int32, "SelectiveScrollingGrid",
        PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));
}
} // namespace

VAML_CORE_EXPORT
SelectiveScrollingGrid::SelectiveScrollingGrid() { ensure_selectivescrollinggrid_properties_registered(); }
VAML_CORE_EXPORT
SetResult SelectiveScrollingGrid::set_selective_scrolling_orientation(std::int32_t value)
{
    return Set(PropertyId::of("SelectiveScrollingOrientation","SelectiveScrollingGrid"),
               Value::Int32(value));
}
VAML_CORE_EXPORT
std::int32_t SelectiveScrollingGrid::selective_scrolling_orientation() const
{
    return Get(PropertyId::of("SelectiveScrollingOrientation","SelectiveScrollingGrid")).get<int>();
}

} // namespace vaml
