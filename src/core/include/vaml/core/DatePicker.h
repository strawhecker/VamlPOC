#pragma once
// S1500 — per-class header for DatePicker (segmented from Element.h).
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


// DatePicker — the full date-picker control (SelectedDate/DisplayDate/
// IsDropDownOpen + the routed SelectedDateChanged identity).
class VAML_CORE_EXPORT DatePicker final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_DatePicker.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::DatePicker) }; }
    DatePicker();
    [[nodiscard]] SetResult set_selected_date(std::int64_t value);
    [[nodiscard]] std::int64_t selected_date() const;
    [[nodiscard]] SetResult set_display_date(std::int64_t value);
    [[nodiscard]] std::int64_t display_date() const;
    [[nodiscard]] SetResult set_is_drop_down_open(bool value);
    [[nodiscard]] bool is_drop_down_open() const;

    // --- SelectedDateChanged notification ------------------------------------
    [[nodiscard]] vaml::Signal<void()>& selected_date_changed() { return onSelectedDateChanged_; }

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    vaml::Signal<void()> onSelectedDateChanged_;
};

} // namespace vaml
