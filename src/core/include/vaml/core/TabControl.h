#pragma once
// S1500 — per-class header for TabControl (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h" // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/Selector.h" // S1503 — WPF: `public class TabControl : Selector` (TabControl.cs:28)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include "vaml/core/TabItem.h"  // S1503 — add_tab(std::unique_ptr<TabItem>) / tab_at -> TabItem*
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


class VAML_CORE_EXPORT TabControl final : public Selector
{
public:
    #include "vaml/core/generated/property/ids_TabControl.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::TabControl) }; }
    TabControl();

    // --- SelectedIndex / SelectedItem (REAL DPs; Int32 / String) ----------
    [[nodiscard]] SetResult set_selected_index(std::int32_t index);
    [[nodiscard]] std::int32_t selected_index() const;
    [[nodiscard]] std::string selected_item() const; // the selected TabItem's Header

    // --- TabStripPlacement (REAL DP; Int32, default Top=0) ----------------
    [[nodiscard]] SetResult set_tab_strip_placement(std::int32_t value);
    [[nodiscard]] std::int32_t tab_strip_placement() const;

    // --- Tabs --------------------------------------------------------------
    // The owned TabItem children are the tabs. add_tab adopts an owned TabItem
    // (an alias over add_child that also preserves the item index for
    // selection). SelectionChanged is raised on a real change.
    void add_tab(std::unique_ptr<TabItem> tab);
    [[nodiscard]] std::size_t tab_count() const noexcept;
    [[nodiscard]] TabItem* tab_at(std::size_t index) const noexcept;

    // Selects the TabItem at `index` (clamped); raises SelectionChanged on a
    // real change. Returns the index selected.
    [[nodiscard]] std::int32_t select_index(std::int32_t index);

    // --- SelectionChanged notification -------------------------------------
    [[nodiscard]] vaml::Signal<void()>& selection_changed() { return onSelectionChanged_; }

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    vaml::Signal<void()> onSelectionChanged_;
    void apply_selection(std::int32_t newIndex);
};

} // namespace vaml
