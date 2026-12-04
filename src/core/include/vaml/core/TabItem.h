#pragma once
// S1500 — per-class header for TabItem (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h" // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/HeaderedContentControl.h" // S1503 — WPF: `public class TabItem : HeaderedContentControl` (TabItem.cs:24)
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// ---------------------------------------------------------------------------
// SPRINT 11e (S490–S495) — the container + menu controls. All are REAL re-based
// UIElements (not seeds): each participates in the visual tree + Measure/
// Arrange + the classifier (ADR-011 — "how to render" stays in the vulkan
// classifier). No new MaterialKind; they reuse Solid / Border / Text / None.
// No ContentControl / ItemsControl / Selector abstract base is introduced here
// (the S649 continuation, recorded NO-GAP not silent); each control is
// self-contained exactly like Button/DockPanel/TextBox before it. All new DPs
// are owner-scoped (a reused name under a different owner would be ambiguous,
// per the S043/S131 precedent). classify: TabControl/TabItem/Menu/MenuItem/
// ContextMenu/ToolTip/Popup/GridSplitter -> Solid.
// ---------------------------------------------------------------------------

// TabControl + TabItem — REAL container controls (S490). WPF-faithful:
// TabControl is a Selector over TabItem headers; TabItem is a
// HeaderedContentControl (Header + content). TabControl owns the tab strip +
// the selected TabItem's content track; TabItem = header + a single content
// slot + IsSelected. Selection raises the BUBBLING "SelectionChanged" event
// (source==the TabControl). classify -> Solid (the tab strip + content chrome).
class VAML_CORE_EXPORT TabItem final : public HeaderedContentControl
{
public:
    #include "vaml/core/generated/property/ids_TabItem.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::TabItem) }; }
    TabItem();

    // --- Header (REAL DP; String, default "") ---------------------------
    [[nodiscard]] SetResult set_header(std::string value);
    [[nodiscard]] std::string header() const;

    // --- IsSelected (REAL DP; Bool via Int32, default false) -------------
    [[nodiscard]] SetResult set_is_selected(bool value);
    [[nodiscard]] bool is_selected() const;

    // --- TabStripPlacement (REAL DP; Int32, default Top=0) ---------------
    [[nodiscard]] SetResult set_tab_strip_placement(std::int32_t value);
    [[nodiscard]] std::int32_t tab_strip_placement() const;

    // --- Content child (single-content slot, the Window/Border precedent) -
    void set_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* content() const noexcept;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;
    vaml::Size ArrangeOverride(vaml::Size finalSize) override;

private:
    UIElement* content_ = nullptr;
};

} // namespace vaml
