#pragma once
#include "vaml/core/MultiSelector.h"  // S1582_2 rebase: WPF DataGrid : MultiSelector (DataGrid.cs:28)
// S1500 — per-class header for DataGrid (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h" // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/MultiSelector.h" // S1582_2' — WPF DataGrid : MultiSelector (DataGrid.cs:28)
#include "vaml/core/MultiSelector.h"    // S1582_2' — WPF DataGrid.cs:28 `public class DataGrid : MultiSelector` (DataGrid inherits Selector + ItemsControl surface)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// S1582_2' — RE-BASE to the WPF ground truth (DataGrid.cs:28
// `public class DataGrid : MultiSelector`). DataGrid is a MultiSelector, so it
// INHERITS SelectedItem/SelectedIndex (Selector.cs) and Items/ItemsSource
// (ItemsControl.cs); it declares NO such DPs of its own.
class VAML_CORE_EXPORT DataGrid final : public MultiSelector
{
public:
    #include "vaml/core/generated/property/ids_DataGrid.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::DataGrid) }; }
    DataGrid();

    // --- Items / ItemsSource (REAL DPs; String) -----------------------------
    [[nodiscard]] SetResult set_items(std::string value);
    [[nodiscard]] std::string items() const;
    [[nodiscard]] SetResult set_items_source(std::string value);
    [[nodiscard]] std::string items_source() const;

    // --- Columns (owned typed set) ------------------------------------------
    void set_columns(std::vector<DataGridColumn> cols);
    [[nodiscard]] const std::vector<DataGridColumn>& columns() const noexcept;
    // Adds one column; returns the new count. The typed DataGrid*Column authoring
    // (TextColumn/CheckBoxColumn/ComboBoxColumn/TemplateColumn) is exposed via
    // this owned set + the auto-generate helper below.
    [[nodiscard]] std::size_t add_column(DataGridColumn col);

    // --- Selection (SelectedIndex / SelectedItem) ---------------------------
    [[nodiscard]] SetResult set_selected_index(std::int32_t index);
    [[nodiscard]] std::int32_t selected_index() const;
    [[nodiscard]] std::string selected_item() const;

    // --- SelectionUnit / IsReadOnly (REAL DPs; Int32 / Bool via Int32) ------
    [[nodiscard]] SetResult set_selection_unit(std::int32_t value);
    [[nodiscard]] std::int32_t selection_unit() const;
    [[nodiscard]] SetResult set_is_read_only(bool value);
    [[nodiscard]] bool is_read_only() const;

    // --- HeadersVisibility / AutoGenerateColumns (REAL DPs; Int32) ----------
    [[nodiscard]] SetResult set_headers_visibility(std::int32_t value);
    [[nodiscard]] std::int32_t headers_visibility() const;
    [[nodiscard]] SetResult set_auto_generate_columns(bool value);
    [[nodiscard]] bool auto_generate_columns() const;

    // --- CurrentCell / Fraction ---------------------------------------------
    // The editing/selection surface: the current cell (row, column) + the
    // fill-fraction proof (the "list/grid fill" the classifier consumes).
    void set_current_cell(std::int32_t row, std::int32_t col);
    [[nodiscard]] std::int32_t current_row() const noexcept;
    [[nodiscard]] std::int32_t current_column() const noexcept;

    [[nodiscard]] vaml::Signal<void()>& selection_changed() { return onSelectionChanged_; }

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    vaml::Signal<void()> onSelectionChanged_;
    std::vector<DataGridColumn> cols_;
    void apply_selection(std::int32_t newIndex);
};

} // namespace vaml
