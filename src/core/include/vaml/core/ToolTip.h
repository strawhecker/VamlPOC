#pragma once
// S1500 — per-class header for ToolTip (segmented from Element.h).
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


// ToolTip + Popup — REAL popup-host controls (S492). Deferred show: the open/
// close is change-driven (a show request does not paint until the change-driven
// pass); placement resolves to a target rect. Opened/Closed are BUBBLING routed
// events. classify -> Solid (the tooltip/popup panel).
class VAML_CORE_EXPORT ToolTip final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_ToolTip.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::ToolTip) }; }
    ToolTip();

    [[nodiscard]] SetResult set_is_open(bool value);
    [[nodiscard]] bool is_open() const;
    [[nodiscard]] SetResult set_placement(std::int32_t value);
    [[nodiscard]] std::int32_t placement() const;
    [[nodiscard]] SetResult set_horizontal_offset(double value);
    [[nodiscard]] double horizontal_offset() const;
    [[nodiscard]] SetResult set_vertical_offset(double value);
    [[nodiscard]] double vertical_offset() const;

    // Deferred show: open(true) requests the show; the visible flag flips on
    // the change-driven pass (visible() is false until the next applied pass —
    // the deferred-show contract). Returns the requested state.
    [[nodiscard]] bool open(bool value);
    // The CURRENT applied-visible state (deferred show proof).
    [[nodiscard]] bool visible() const;

    [[nodiscard]] vaml::Signal<void()>& opened() { return onOpened_; }
    [[nodiscard]] vaml::Signal<void()>& closed() { return onClosed_; }

    void set_content(std::unique_ptr<UIElement> child);
    [[nodiscard]] UIElement* content() const noexcept;

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    vaml::Signal<void()> onOpened_;
    vaml::Signal<void()> onClosed_;
    UIElement* content_ = nullptr;
    bool requested_ = false;
    bool applied_   = false;
};

} // namespace vaml
