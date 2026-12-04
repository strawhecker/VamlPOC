#pragma once
// S1500 — per-class header for ListBox (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h" // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/Selector.h" // S1503 — WPF: `public class ListBox : Selector` (ListBox.cs:24)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// ListBox + ListView — REAL controls (S473, Sprint 11c). RESOLVE the S087
// MINIMAL REAL seeds at their own sprints (NO-GAP, not a backfill): re-based
// onto UIElement so they participate in the visual tree + hit-testing + routed
// events. ListView derives ListBox (the shared item-selection base).
//
// S473 surface (the S473 title: "Items/ItemsSource + SelectionChanged +
// ItemTemplate property-element authoring"):
//   - Items / ItemsSource (REAL DPs; String owned items) + SelectedIndex /
//     SelectedItem + a real SelectionChanged routed event (shared via ListBox).
//   - ITEM TEMPLATE: `ListBox.ItemTemplate` / `ListView.ItemTemplate` is a
//     property-element (the S452 grammar) that routes the authored template
//     into the S364 engine so items render authored per-item content. The
//     authored template's TEXT is stored on the ItemTemplate DP; `render_items`
//     instantiates one UIElement per item through the S364 `instantiate` seam
//     (the default selector output resolves the authored content). This is the
//     honest headless seam: authored content -> real element children, not raw
//     text.
//   - classify_merge_element -> MaterialKind::Solid (list fill).
class VAML_CORE_EXPORT ListBox : public Selector
{
public:
    #include "vaml/core/generated/property/ids_ListBox.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::ListBox) }; }
    ListBox();

    // --- Items / ItemsSource (REAL DPs; String) ---------------------------
    [[nodiscard]] SetResult set_items(std::string value);
    [[nodiscard]] std::string items() const;
    [[nodiscard]] SetResult set_items_source(std::string value);
    [[nodiscard]] std::string items_source() const;

    // --- SelectedIndex / SelectedItem (REAL DPs; Int32 / String) -----------
    [[nodiscard]] SetResult set_selected_index(std::int32_t index);
    [[nodiscard]] std::int32_t selected_index() const;
    [[nodiscard]] std::string selected_item() const;

    // --- SelectionChanged notification (shared via ListBox) ---------------
    [[nodiscard]] vaml::Signal<void()>& selection_changed() { return onSelectionChanged_; }

    // --- ItemTemplate (REAL DP; String — the authored template, S452/S364) --
    [[nodiscard]] SetResult set_item_template(std::string value);
    [[nodiscard]] std::string item_template() const;
    // S500 (Sprint 11f): the authored DataTemplate OBJECT (non-owning;
    // nullptr when none). The `<ListBox.ItemTemplate>` property-element stores
    // a real DataTemplate; this accessor exposes it for per-item rendering.
    [[nodiscard]] DataTemplate* item_template_object() const noexcept;
    void set_item_template_object(DataTemplate* templ);

    // --- Rendering (S473) ---------------------------------------------------
    // Instantiates the authored ItemTemplate through the S364 instantiate seam
    // producing one UIElement child per item (the "items render authored
    // content" headline). Returns the number of item elements built.
    [[nodiscard]] std::size_t render_items();

protected:
    // S473 real ListBox algorithm: the default list box slot.
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    vaml::Signal<void()> onSelectionChanged_;
    void apply_selection(std::int32_t newIndex);
    [[nodiscard]] std::vector<std::string> split_items() const;
    // S500: the authored DataTemplate observer (non-owning — the reader owns the
    // DataTemplate object). The prior programmatic itemTemplateOwned_ retained
    // the wrapped TextBlock; S500 keeps a typed DataTemplate accessor.
    DataTemplate* itemTemplateObject_ = nullptr;
    std::vector<std::unique_ptr<UIElement>> itemTemplateOwned_;
};

} // namespace vaml
