#pragma once
// VAML derived-base + scaffolding types (S550, Sprint 11m).
//
// The item-container / header / presenter / panel + collection-value scaffolding
// surface that the closed controls' selector behavior and the DAG's
// closure-under-ancestry invariant require to be loadable. Each is a REAL
// re-based UIElement (structural children + Measure/Arrange + the S041
// inheritance-scope edge), registered as a built-in, classified. ZERO MINIMAL
// REAL (every type below is the permanent, forward-resolvable real surface).
//
// WPF-faithful parent branches (per the WPF source review, Controls\*.cs):
//   - Panel          -> UIElement  (the abstract layout-panel base: children
//                                   stack/flow; hosts the ItemsHost role).
//   - Decorator      -> UIElement  (a single-child adornment base: Border/
//                                   Viewbox in WPF derive Decorate; the closed
//                                   controls' content slot).
//   - Shape          -> UIElement  (the abstract geometry leaf base: Fill/
//                                   Stroke/StrokeThickness — S551 consolidates).
//   - ContentPresenter -> UIElement (the per-item host, S500 — extended here).
//   - ItemsPresenter   -> UIElement (SelectiveScrollingGrid/ScrollViewer host).
//   - *Item containers -> UIElement (ComboBoxItem/ListBoxItem/ListViewItem/
//                                   StatusBarItem/TabItem/GroupItem/DataGridRow/
//                                   DataGridCell — the selector per-item unit).
//   - GridView/Header  -> UIElement (the ListView detail view chrome).
//   - ItemContainerTemplate/ItemsPanelTemplate/DataTemplate -> DependencyObject
//                                   (FrameworkTemplate-faithful resource types).
//   - VirtualizingPanel/VirtualizingStackPanel/SelectiveScrollingGrid -> Panel.
//
// The FULL WPF container machinery (ItemContainerGenerator recycling, the
// VirtualizingPanel item-host logic, the GridViewColumn collection converter)
// is consumed by the DONE controls (S552 TreeView, S494 DataGrid, the S473
// ListView) + S556's mechanism layer — recorded NO-GAP at that step. This
// header establishes the LOADABLE scaffolding surface + the real parent
// branches so the closed controls' selector behavior and the DAG's
// closure-under-ancestry invariant hold.
//
// ADR-011 held (all surface = core data; render stays in the vulkan
// classifier). ADR-018: zero new locks. WPF-name fidelity per the 11k-7 audit.

#include "vaml/core/UIElement.h"
#include "vaml/core/Panel.h"            // S1501 — the REAL abstract Panel base (extracted)
#include "vaml/core/Grid.h"             // S1501 — SelectiveScrollingGrid : Grid (SelectiveScrollingGrid.cs:14)
#include "vaml/core/ContentControl.h"   // S1503 — ListBoxItem : ContentControl (ListBoxItem.cs:24)
#include "vaml/core/VirtualizationTypes.h" // S1501 — VirtualizingPanel policy value types
#include "vaml/core/FrameworkElement.h" // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF)
#include "vaml/core/DependencyObject.h" // DependencyObject (GridView base)
#include "vaml/core/FrameworkTemplate.h"// 11n-3 — the shared template base (ItemsPanelTemplate base)
#include "vaml/core/DataTemplate.h"     // DataTemplate (ItemContainerTemplate base)
#include "vaml/core/export.h"

#include <memory>
#include <string>

namespace vaml {

// ===========================================================================
// Panel — S1501 (dep:S1500) EXTRACTED to its own header, vaml/core/Panel.h
// (one WPF *.cs file = one C++ .h/.cpp pair). Panel is now the REAL WPF Panel:
// abstract, no layout override (WPF Panel declares none — the VAML max-child
// measure / fill-children arrange that lived here was an invention and is
// DELETED), owning Background/IsItemsHost/ZIndex and the ZIndex logical->visual
// LUT. See Panel.h for the row-by-row source citations.
// ===========================================================================

// ===========================================================================
// Decorator — the WPF-faithful abstract single-child adornment base
// (Decorator.cs). Border/Viewbox derive it in WPF; it hosts EXACTLY ONE child
// (the single-content slot). The base measures/arranges the single child to
// fill. Concrete decorators (Border handled at S481; the closed controls'
// content slots) override the measure/arrange policy.
// ===========================================================================
class VAML_CORE_EXPORT Decorator : public FrameworkElement
{
public:
    Decorator();
    ~Decorator() override;

    // --- Content child (single-content slot, the Window/Border precedent) --
    void set_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* content() const noexcept;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    UIElement* content_ = nullptr;
};

// ===========================================================================
// ListBoxItem — the per-item ListBox container (ListBoxItem.cs). WPF:
// `public class ListBoxItem : ContentControl` (ListBoxItem.cs:24). Re-based onto
// the real ContentControl (S1503) so it derives ContentControl : Control ->
// 1:1. Carries the item's content (single-content slot) + IsSelected/IsHighlighted
// DPs. classify -> Solid.
// ===========================================================================
class VAML_CORE_EXPORT ListBoxItem : public ContentControl
{
public:
    #include "vaml/core/generated/property/ids_ListBoxItem.inc"
    ListBoxItem();

    [[nodiscard]] SetResult set_is_selected(bool value);
    [[nodiscard]] bool is_selected() const;
    [[nodiscard]] SetResult set_is_highlighted(bool value);
    [[nodiscard]] bool is_highlighted() const;

    void set_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* content() const noexcept;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    UIElement* content_ = nullptr;
};

// ===========================================================================
// ComboBoxItem — the per-item ComboBox container (ComboBoxItem.cs). WPF:
// `public class ComboBoxItem : ListBoxItem` (ComboBoxItem.cs:18). It derives the
// real ListBoxItem (S1503) so it inherits the content host + selection DPs 1:1.
// ===========================================================================
class VAML_CORE_EXPORT ComboBoxItem final : public ListBoxItem
{
public:
    ComboBoxItem();
};

// ===========================================================================
// ListViewItem — the per-item ListView container (ListViewItem.cs : ListBoxItem
// in WPF; here the WPF-faithful derived item container). Adds the templated
// content host. classify -> Solid.
// ===========================================================================
class VAML_CORE_EXPORT ListViewItem final : public ListBoxItem
{
public:
    ListViewItem();
};

// ===========================================================================
// StatusBarItem — the per-item StatusBar container (StatusBarItem.cs).
// Single-content slot (the bar item's content). classify -> Solid.
// ===========================================================================
class VAML_CORE_EXPORT StatusBarItem final : public FrameworkElement
{
public:
    StatusBarItem();

    void set_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* content() const noexcept;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    UIElement* content_ = nullptr;
};

// ===========================================================================
// TabItem — already a REAL control (S490). Its WPF-faithful full item-container
// surface (TabItem : HeaderedContentControl with Header/IsSelected + the
// content slot) is already delivered at S490 (Element.h). No re-definition
// here; the DAG row flip for TabItem lands in S559. Listed in this step's
// header comment as the parent-edge re-classification target (Header surface
// already real at S490).
// ===========================================================================

// ===========================================================================
// GroupItem — the per-group container for a grouped items view (GroupItem.cs,
// used by GroupStyle/CollectionViewSource). Carries the group content +
// IsExpanded (group header expansion). classify -> Solid.
// ===========================================================================
class VAML_CORE_EXPORT GroupItem final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_GroupItem.inc"
    GroupItem();

    [[nodiscard]] SetResult set_is_expanded(bool value);
    [[nodiscard]] bool is_expanded() const;

    void set_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* content() const noexcept;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    UIElement* content_ = nullptr;
};

// ===========================================================================
// DataGridRow — the per-row container of the S494 DataGrid (DataGridRow.cs).
// Carries the row content + its DataGridCellsPresenter role (the cell hosts).
// classify -> Solid.
// ===========================================================================
class VAML_CORE_EXPORT DataGridRow final : public FrameworkElement
{
public:
    DataGridRow();

    void set_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* content() const noexcept;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    UIElement* content_ = nullptr;
};

// ===========================================================================
// DataGridCell — the per-cell container of the S494 DataGrid (DataGridCell.cs).
// Carries a single cell's content (the column value host). classify -> Solid.
// ===========================================================================
class VAML_CORE_EXPORT DataGridCell final : public FrameworkElement
{
public:
    DataGridCell();

    void set_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* content() const noexcept;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    UIElement* content_ = nullptr;
};

// ===========================================================================
// ItemsPresenter — the ItemsControl's view into its items (ItemsPresenter.cs).
// Hosts the ItemsHost panel (the ItemsPanelTemplate instance) inside the
// control's template. It carries a single child (the ItemsHost panel) which it
// measures/arranges to fill. classify -> None (its child renders).
// WPF: `public class ItemsPresenter : FrameworkElement` (ItemsPresenter.cs:22)
// — NOT sealed, so no `final` (S1502 rule: sealed <=> final).
// ===========================================================================
class VAML_CORE_EXPORT ItemsPresenter : public FrameworkElement
{
public:
    ItemsPresenter();

    // --- ItemsHost (single-content slot — the ItemsPanelTemplate instance) --
    void set_items_host(std::unique_ptr<UIElement> host);
    [[nodiscard]] UIElement* items_host() const noexcept;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    UIElement* host_ = nullptr;
};

// ===========================================================================
// FrameworkTemplate — the WPF-faithful base of DataTemplate/ControlTemplate/
// ItemsPanelTemplate (FrameworkTemplate.cs). An authored content spec with a
// LoadContent seam + a single visual-tree root slot. DataTemplate already
// delivers this contract (S500) on DependencyObject; this base is the shared
// parent placed HERE ahead of 11n-3 per the DAG row it feeds (recorded NO-GAP).
// ===========================================================================

// ===========================================================================
// ItemsPanelTemplate — the ItemsControl's panel template (ItemsPanelTemplate.cs
// : FrameworkTemplate). WPF-faithful: it produces a Panel instance (the
// ItemsHost) that the ItemsControl's ItemsPresenter surfaces its items into.
// A REAL resource type (FrameworkTemplate : DependencyObject, unified 11n-3)
// with an ItemsPanel root slot + load_items_panel() seam. classify: not a
// visual element (resource).
// ===========================================================================
class VAML_CORE_EXPORT ItemsPanelTemplate : public FrameworkTemplate
{
public:
    ItemsPanelTemplate();
    ~ItemsPanelTemplate() override;

    // The authored panel-root spec (an owned UIElement subtree — usually a real
    // Panel). `set_panel_root` takes OWNERSHIP.
    void set_panel_root(std::unique_ptr<UIElement> root);
    [[nodiscard]] const UIElement* panel_root() const noexcept { return panel_root_.get(); }
    [[nodiscard]] UIElement* panel_root() noexcept { return panel_root_.get(); }

    // --- load_items_panel(): a FRESH Panel instance per ItemsControl. -------
    // Returns a deep-cloned, independent UIElement (the spec is never a live
    // shared node). Caller owns the returned panel.
    [[nodiscard]] std::unique_ptr<UIElement> load_items_panel() const;

private:
    std::unique_ptr<UIElement> panel_root_;
};

// ===========================================================================
// ItemContainerTemplate — the per-item container template (ItemContainerTemplate.cs
// : DataTemplate). DataTemplate already delivers the DataType + LoadContent
// contract (S500); this is the WPF-faithful item-container specialization (a
// template whose content is the per-item container, e.g. ListBoxItem). A REAL
// resource type. classify: not a visual element (resource).
// ===========================================================================
class VAML_CORE_EXPORT ItemContainerTemplate : public DataTemplate
{
public:
    ItemContainerTemplate();
};

// ===========================================================================
// GridView / GridViewColumn / GridViewHeaderRowPresenter — the ListView
// "GridView" detail view chrome (GridView.cs). A GridView owns an ordered
// GridViewColumn collection (header + width + a cell-template) + the
// row-presenter surface (GridViewRowPresenter/GridViewHeaderRowPresenter/
// GridViewRowPresenterBase) that arranges the columns. classify -> None (the
// header row presenter renders the chrome) / Solid (the column header cells).
// ===========================================================================
class VAML_CORE_EXPORT GridViewColumn
{
public:
    GridViewColumn() = default;
    GridViewColumn(std::string header, float width)
        : header_(std::move(header)), width_(width) {}

    [[nodiscard]] const std::string& header() const noexcept { return header_; }
    [[nodiscard]] float width() const noexcept { return width_; }
    void set_width(float w) noexcept { width_ = w; }

private:
    std::string header_ = {};
    float       width_  = 100.0f;
};

class VAML_CORE_EXPORT GridViewColumnCollection
{
public:
    GridViewColumnCollection() = default;
    [[nodiscard]] std::size_t size() const noexcept { return cols_.size(); }
    void add(GridViewColumn col);
    [[nodiscard]] const GridViewColumn& at(std::size_t i) const noexcept { return cols_[i]; }
    [[nodiscard]] const std::vector<GridViewColumn>& columns() const noexcept { return cols_; }

private:
    std::vector<GridViewColumn> cols_;
};

class VAML_CORE_EXPORT GridViewRowPresenterBase : public FrameworkElement
{
public:
    GridViewRowPresenterBase();
    ~GridViewRowPresenterBase() override;

    // --- Columns (owned reversed-view collection) --------------------------
    // The presenter arranges its columns; the header/content row chrome is the
    // GridViewHeaderRowPresenter (a cell header) / GridViewRowPresenter (a data
    // row). Both derive this base (WPF-faithful).
    void set_columns(GridViewColumnCollection cols);
    [[nodiscard]] const GridViewColumnCollection& columns() const noexcept;

protected:
    GridViewColumnCollection cols_;
};

class VAML_CORE_EXPORT GridViewRowPresenter final : public GridViewRowPresenterBase
{
public:
    GridViewRowPresenter();

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
};

class VAML_CORE_EXPORT GridViewHeaderRowPresenter final : public GridViewRowPresenterBase
{
public:
    GridViewHeaderRowPresenter();

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
};

class VAML_CORE_EXPORT GridViewColumnHeader final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_GridViewColumnHeader.inc"
    GridViewColumnHeader();

    // --- ColumnHeaderRole (REAL DP; Int32) ---------------------------------
    // The header cell role (Normal/Left/Right/Top/Floating). Stored Int32.
    [[nodiscard]] SetResult set_column_header_role(std::int32_t value);
    [[nodiscard]] std::int32_t column_header_role() const;

    void set_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* content() const noexcept;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    UIElement* content_ = nullptr;
};

class VAML_CORE_EXPORT GridView final : public DependencyObject
{
public:
    #include "vaml/core/generated/property/ids_GridView.inc"
    GridView();
    ~GridView() override;

    // --- Columns (owned GridViewColumnCollection) --------------------------
    void set_columns(GridViewColumnCollection cols);
    [[nodiscard]] const GridViewColumnCollection& columns() const noexcept;

    // --- ColumnHeaderContainerStyle (resource TargetType, optional) --------
    [[nodiscard]] SetResult set_column_header_container_style(std::string value);
    [[nodiscard]] std::string column_header_container_style() const;

private:
    GridViewColumnCollection cols_;
};

// ===========================================================================
// VirtualizingPanel — the virtualizing layout-panel base (VirtualizingPanel.cs,
// 533 lines). S1501 (dep:S1500): the S550 EMPTY FACADE is replaced by the real
// policy surface. It owns EIGHT attached dependency properties, every one of
// them attached to the ItemsControl that HOSTS the panel (not to the panel):
//
//   IsVirtualizingProperty         bool, default TRUE,  AffectsMeasure   :53-56
//   VirtualizationModeProperty     VirtualizationMode,  Standard, AffectsMeasure :87-90
//   IsVirtualizingWhenGroupingProperty bool, false, AffectsMeasure + coerce :119-123
//   ScrollUnitProperty             ScrollUnit, Item(=1), AffectsMeasure :151-154
//   CacheLengthProperty            VirtualizationCacheLength, AffectsMeasure :184-187
//   CacheLengthUnitProperty        VirtualizationCacheLengthUnit, Page(=2),
//                                  AffectsMeasure                        :219-222
//   IsContainerVirtualizableProperty bool, TRUE                    :251-254
//   ShouldCacheContainerSizeProperty bool (internal)               :283-286
//
// The child-mutation API the item generators drive is declared here too
// (AddInternalChild :409, InsertInternalChild :422, RemoveInternalChildRange
// :435 + the three static UIElementCollection overloads :441, :447, :453) and
// the internal virtuals the Panel hooks call (OnClearChildrenInternal ->
// OnClearChildren :486, OnItemsChangedInternal -> OnItemsChanged :464,
// GenerateChildren :397). Their bodies are part of the S1501-E/F generator work
// (recorded there); the SURFACE is real here so nothing is silently absent.
// ===========================================================================
class VAML_CORE_EXPORT VirtualizingPanel : public Panel
{
public:
    #include "vaml/core/generated/property/ids_VirtualizingPanel.inc"
    VirtualizingPanel();

    // --- IsVirtualizing (attached; VirtualizingPanel.cs:53-56) -------------
    [[nodiscard]] static SetResult set_is_virtualizing(DependencyObject& obj, bool value);
    [[nodiscard]] static bool is_virtualizing(const DependencyObject& obj);
    [[nodiscard]] static const DependencyProperty& is_virtualizing_property();

    // --- VirtualizationMode (attached; :87-90) -----------------------------
    [[nodiscard]] static SetResult set_virtualization_mode(DependencyObject& obj,
                                                           VirtualizationMode value);
    [[nodiscard]] static VirtualizationMode virtualization_mode(const DependencyObject& obj);
    [[nodiscard]] static const DependencyProperty& virtualization_mode_property();

    // --- IsVirtualizingWhenGrouping (attached; :119-123) -------------------
    [[nodiscard]] static SetResult set_is_virtualizing_when_grouping(DependencyObject& obj,
                                                                     bool value);
    [[nodiscard]] static bool is_virtualizing_when_grouping(const DependencyObject& obj);
    [[nodiscard]] static const DependencyProperty& is_virtualizing_when_grouping_property();

    // --- ScrollUnit (attached; :151-154) ----------------------------------
    [[nodiscard]] static SetResult set_scroll_unit(DependencyObject& obj, ScrollUnit value);
    [[nodiscard]] static ScrollUnit scroll_unit(const DependencyObject& obj);
    [[nodiscard]] static const DependencyProperty& scroll_unit_property();

    // --- CacheLength (attached; :184-187) ---------------------------------
    [[nodiscard]] static SetResult set_cache_length(DependencyObject& obj,
                                                    VirtualizationCacheLength value);
    [[nodiscard]] static VirtualizationCacheLength cache_length(const DependencyObject& obj);
    [[nodiscard]] static const DependencyProperty& cache_length_property();

    // --- CacheLengthUnit (attached; :219-222) -----------------------------
    [[nodiscard]] static SetResult set_cache_length_unit(DependencyObject& obj,
                                                         VirtualizationCacheLengthUnit value);
    [[nodiscard]] static VirtualizationCacheLengthUnit cache_length_unit(
        const DependencyObject& obj);
    [[nodiscard]] static const DependencyProperty& cache_length_unit_property();

    // --- IsContainerVirtualizable (attached; :251-254) --------------------
    [[nodiscard]] static SetResult set_is_container_virtualizable(DependencyObject& obj,
                                                                  bool value);
    [[nodiscard]] static bool is_container_virtualizable(const DependencyObject& obj);
    [[nodiscard]] static const DependencyProperty& is_container_virtualizable_property();

    // --- ShouldCacheContainerSize (attached, internal; :283-286) ----------
    [[nodiscard]] static SetResult set_should_cache_container_size(DependencyObject& obj,
                                                                   bool value);
    [[nodiscard]] static bool should_cache_container_size(const DependencyObject& obj);
    [[nodiscard]] static const DependencyProperty& should_cache_container_size_property();

    // --- Core virtuals (VirtualizingPanel.cs:29, :44) ---------------------
    [[nodiscard]] virtual bool can_hierarchically_scroll_and_virtualize_core() const;
    [[nodiscard]] virtual double get_item_offset_core(const UIElement& child) const;

    // --- Child mutation for the item generators (:409-453) ----------------
    // Ownership transfers in (the generator hands over the container it built).
    // These BYPASS the IsItemsHost user-child refusal (Panel.cs:82-85) because a
    // generator-owned container IS the items host's content.
    void add_internal_child(std::unique_ptr<UIElement> child);
    void insert_internal_child(std::size_t index, std::unique_ptr<UIElement> child);
    void remove_internal_child_range(std::size_t index, std::size_t count);
    static void add_internal_child(UIElement& items_control, std::unique_ptr<UIElement> child);
    static void insert_internal_child(UIElement& items_control, std::size_t index,
                                      std::unique_ptr<UIElement> child);
    static void remove_internal_child_range(UIElement& items_control, std::size_t index,
                                            std::size_t count);

    // --- Generator-facing virtuals (:464, :478, :486, :502) ---------------
    virtual void on_items_changed();
    [[nodiscard]] virtual bool should_items_change_affect_layout_core() const;
    virtual void on_clear_children();
    virtual void bring_index_into_view(int index);

protected:
    // Panel's internal generator hooks (Panel.cs:641-643, :645-666, :684-707).
    // They are declared here as the VirtualizingPanel-side counterparts; they
    // attach to the Panel hook surface at the S1501-E sub-step, when Panel's
    // ItemContainerGenerator rows land (a declared seam, not a silent absence).
    virtual void on_clear_children_internal();
    virtual void generate_children();
    virtual bool on_items_changed_internal(std::int32_t action, std::int32_t position,
                                           std::int32_t count);
};

// ===========================================================================
// VirtualizingStackPanel — (VirtualizingStackPanel.cs, 13052 lines).
// S1501 corrects three FALSE identities that shipped in the S550 scaffolding:
//   1. it is NOT a StackPanel (it is a VirtualizingPanel sibling —
//      VirtualizingStackPanel.cs:28). Cousins, not parent/child. The shared
//      stacking algorithm is reached through `StackPanel::stack_measure_helper` /
//      `stack_arrange_helper` (Stack.cs:543, :711), reached via IStackMeasure,
//      never by inheritance.
//   2. `IsVirtualizing` is NOT owned by this type. It is owned by
//      VirtualizingPanel (VirtualizingPanel.cs:53) and VSP merely ALIASES the
//      same DP identity (`public static new readonly DependencyProperty
//      IsVirtualizingProperty = VirtualizingPanel.IsVirtualizingProperty;`,
//      VirtualizingStackPanel.cs:1748-1749). The S550 registration of
//      ("IsVirtualizing","VirtualizingStackPanel") as an Int32 is DELETED.
//   3. its `Orientation` floor IS a genuine SECOND registration
//      (VirtualizingStackPanel.cs:1789-1796) — a distinct (name, owner) pair
//      from StackPanel's (Stack.cs:301-311), not an alias.
// The realization/recycling machinery (its own private 8-flag BoolField store at
// :11643, `_scrollData` at :11736-11790, the visual-order mutation at
// :1686-1698/:8714/:8726) is the S1501-F sub-step (recorded, not silent).
// ===========================================================================
class VAML_CORE_EXPORT VirtualizingStackPanel : public VirtualizingPanel
{
public:
    #include "vaml/core/generated/property/ids_VirtualizingStackPanel.inc"
    VirtualizingStackPanel();

    // --- Orientation (a REAL second registration; :1789-1796) --------------
    [[nodiscard]] SetResult set_orientation(Orientation value);
    [[nodiscard]] Orientation orientation() const;
    [[nodiscard]] static const DependencyProperty& orientation_property();

    // --- Aliases (NOT re-registrations; :1748-1756) ------------------------
    [[nodiscard]] static const DependencyProperty& is_virtualizing_property();
    [[nodiscard]] static const DependencyProperty& virtualization_mode_property();

    // --- IStackMeasure-style orientation overrides (:1772-1783) -----------
    [[nodiscard]] Orientation logical_orientation() const override;
    [[nodiscard]] bool has_logical_orientation() const override;
};

// ===========================================================================
// SelectiveScrollingGrid — (SelectiveScrollingGrid.cs:14).
// S1501 corrects the base chain: WPF declares
//   `public class SelectiveScrollingGrid : Grid`
// — NOT `: VirtualizingPanel` as the S550 scaffolding had it.
// ===========================================================================
class VAML_CORE_EXPORT SelectiveScrollingGrid : public Grid
{
public:
    #include "vaml/core/generated/property/ids_SelectiveScrollingGrid.inc"
    SelectiveScrollingGrid();

    // --- SelectiveScrollingOrientation (REAL DP; Int32, default None=0) ----
    [[nodiscard]] SetResult set_selective_scrolling_orientation(std::int32_t value);
    [[nodiscard]] std::int32_t selective_scrolling_orientation() const;
};

} // namespace vaml
