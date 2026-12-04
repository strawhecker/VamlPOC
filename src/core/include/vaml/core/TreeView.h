#pragma once
// S1500 — per-class header for TreeView (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h" // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// ===========================================================================
// TreeView / TreeViewItem (S552, dep:S551) — the TREE VIEW CONTROLS
// (ItemsControl/HeaderedItemsControl branch, WPF-real names).
// ===========================================================================
// TreeViewItem is the selectable + expandable item container: it hosts a
// header content slot + an ordered child-item slot (the nested TreeViewItems).
// TreeView is the root items host that loads child TreeViewItems from
// ItemsSource/item content and exposes SelectedItem/SelectedValue/
// SelectedValuePath. Both are REAL UIElements (structural children + DPs +
// S041 inheritance edge), registered, tested, classified Solid.
//
// Surface:
//   TreeView  — ItemsSource (String), SelectedItem (String), SelectedValue
//               (String), SelectedValuePath (String); routed Select/Unselect
//               bubble identities (SelectedChanged).
//   TreeViewItem — IsExpanded (Bool), IsSelected (Bool), Header (String); the
//               authored child TreeViewItems + a content header slot; the
//               routed Expanded/Collapsed/Selected/Unselected identities.
class VAML_CORE_EXPORT TreeView final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_TreeView.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::TreeView) }; }
    TreeView();

    // --- ItemsSource / SelectedItem / SelectedValue / SelectedValuePath -----
    [[nodiscard]] SetResult set_items_source(std::string value);
    [[nodiscard]] std::string items_source() const;
    [[nodiscard]] SetResult set_selected_item(std::string value);
    [[nodiscard]] std::string selected_item() const;
    [[nodiscard]] SetResult set_selected_value(std::string value);
    [[nodiscard]] std::string selected_value() const;
    [[nodiscard]] SetResult set_selected_value_path(std::string value);
    [[nodiscard]] std::string selected_value_path() const;

    // --- child TreeViewItem hosting (the tree's root items) -----------------
    void add_item(std::unique_ptr<UIElement> child);
    [[nodiscard]] std::size_t item_count() const;

    // --- SelectionChanged notification ---------------------------------------
    [[nodiscard]] vaml::Signal<void()>& selection_changed() { return onSelectionChanged_; }

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    vaml::Signal<void()> onSelectionChanged_;
};

} // namespace vaml
