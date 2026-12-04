#pragma once
// S1500 — per-class header for ContextMenu (segmented from Element.h).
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


class VAML_CORE_EXPORT ContextMenu final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_ContextMenu.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::ContextMenu) }; }
    ContextMenu();

    // --- IsOpen / Placement / PlacementTarget (REAL DPs) --------------------
    [[nodiscard]] SetResult set_is_open(bool value);
    [[nodiscard]] bool is_open() const;
    [[nodiscard]] SetResult set_placement(std::int32_t value);
    [[nodiscard]] std::int32_t placement() const;
    // PlacementTarget is a UIElement identity (UntypedPtr, the ContextMenu is
    // attached to). Stored as a raw observer pointer (the target owns the
    // menu, so no ownership edge).
    void set_placement_target(UIElement* target);
    [[nodiscard]] UIElement* placement_target() const noexcept;
    // HorizontalOffset/VerticalOffset (REAL DPs; Double, default 0).
    [[nodiscard]] SetResult set_horizontal_offset(double value);
    [[nodiscard]] double horizontal_offset() const;
    [[nodiscard]] SetResult set_vertical_offset(double value);
    [[nodiscard]] double vertical_offset() const;

    // --- Open/close routed surface ------------------------------------------
    // open(true) opens; open(false) closes; a real open/close raises the
    // BUBBLING "Opened"/"Closed" routed events + the signals.
    [[nodiscard]] bool open(bool value);
    [[nodiscard]] vaml::Signal<void()>& opened() { return onOpened_; }
    [[nodiscard]] vaml::Signal<void()>& closed() { return onClosed_; }

    // --- Items --------------------------------------------------------------
    void add_item(std::unique_ptr<MenuItem> item);
    [[nodiscard]] std::size_t item_count() const noexcept;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    vaml::Signal<void()> onOpened_;
    vaml::Signal<void()> onClosed_;
    UIElement* placementTarget_ = nullptr;
    void apply_open(bool value);
};

} // namespace vaml
