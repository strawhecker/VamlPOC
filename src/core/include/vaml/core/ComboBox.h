#pragma once
// S1500 — per-class header for ComboBox (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h" // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/Selector.h" // S1503 — WPF: `public class ComboBox : Selector` (ComboBox.cs:29)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// ComboBox — REAL control (S472, Sprint 11c). RESOLVES the S087 MINIMAL REAL
// seed at its own sprint (NO-GAP, not a backfill): re-based onto UIElement so
// it participates in the visual tree + hit-testing + routed events.
//
// S472 surface (the S472 title: "ItemsSource/Items + SelectionChanged +
// dropdown interaction"):
//   - Items / ItemsSource (REAL DPs; String owned items, the WPF-free owned
//     item container): the combo's selectable items. Items is a literal (the
//     authored comma/space list); ItemsSource is the app-supplied source
//     string. Items is the display source when set.
//   - SelectedIndex / SelectedItem (REAL DPs): the selection. SelectedIndex
//     defaults −1 (nothing selected); set + round-trip; a malformed index
//     clamps and is readable (never a throw).
//   - SELECTIONCHANGED (real routed event): a real selection change raises the
//     BUBBLING "SelectionChanged" event (source==this) + fires the
//     selection_changed Signal.
//   - DROPDOWN INTERACTION (the minimal interactive surface): `is_open`
//     (expand) + `open(dropdown=true)` / `select_item(display)` — the S8 input
//     + the S364 template compose here. select_item(display) selects the item
//     whose display matches + raises SelectionChanged.
//   - classify_merge_element -> MaterialKind::Solid (an EditField-style fill
//     box with a `→` arrow indicator via the S205 Solid path). The editable /
//     fully-styled chrome is the S649-list continuation, RECORDED NO-GAP (not
//     fabricated); the ComboBox DP surface + selection + change are REAL.
class VAML_CORE_EXPORT ComboBox final : public Selector
{
public:
    #include "vaml/core/generated/property/ids_ComboBox.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::ComboBox) }; }
    ComboBox();

    // --- Items / ItemsSource (REAL DPs; String) ---------------------------
    // Items is the literal/list source; ItemsSource the app-supplied string.
    // set_items also refreshes the display list.
    [[nodiscard]] SetResult set_items(std::string value);
    [[nodiscard]] std::string items() const;
    [[nodiscard]] SetResult set_items_source(std::string value);
    [[nodiscard]] std::string items_source() const;

    // --- SelectedIndex / SelectedItem (REAL DPs; Int32 / String) -----------
    [[nodiscard]] SetResult set_selected_index(std::int32_t index);
    [[nodiscard]] std::int32_t selected_index() const;
    [[nodiscard]] std::string selected_item() const;

    // --- Dropdown interaction (S472) ---------------------------------------
    [[nodiscard]] SetResult set_is_open(bool value);
    [[nodiscard]] bool is_open() const;
    // Opens or closes the dropdown. `open(true)` opens; `open(false)` closes.
    [[nodiscard]] bool open(bool dropdown);
    // Selects the item whose display equals `display` (raising SelectionChanged
    // on a real change). Returns true on a match.
    [[nodiscard]] bool select_item(const std::string& display);

    // --- SelectionChanged notification -------------------------------------
    [[nodiscard]] vaml::Signal<void()>& selection_changed() { return onSelectionChanged_; }

protected:
    // S472 real ComboBox algorithm: the default combo box slot; the rendered
    // field + arrow is the vulkan classifier.
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    vaml::Signal<void()> onSelectionChanged_;
    void apply_selection(std::int32_t newIndex);
    [[nodiscard]] std::vector<std::string> split_items() const;
};

} // namespace vaml
