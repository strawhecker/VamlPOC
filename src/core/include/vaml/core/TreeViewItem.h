#pragma once
// S1500 — per-class header for TreeViewItem (segmented from Element.h).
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


class VAML_CORE_EXPORT TreeViewItem final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_TreeViewItem.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::TreeViewItem) }; }
    TreeViewItem();

    // --- IsExpanded / IsSelected / Header (REAL DPs) ------------------------
    [[nodiscard]] SetResult set_is_expanded(bool value);
    [[nodiscard]] bool is_expanded() const;
    [[nodiscard]] SetResult set_is_selected(bool value);
    [[nodiscard]] bool is_selected() const;
    [[nodiscard]] SetResult set_header(std::string value);
    [[nodiscard]] std::string header() const;

    // --- nested child TreeViewItems + the header content slot ---------------
    void add_item(std::unique_ptr<UIElement> child);
    [[nodiscard]] std::size_t item_count() const;
    void set_header_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* header_content() const noexcept;

    // --- expand/collapse child visibility (real, drives measure) ------------
    [[nodiscard]] bool children_visible() const noexcept { return is_expanded(); }

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    UIElement* headerContent_ = nullptr;
};

} // namespace vaml
