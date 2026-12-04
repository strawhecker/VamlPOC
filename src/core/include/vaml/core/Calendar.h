#pragma once
// S1500 — per-class header for Calendar (segmented from Element.h).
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


// Calendar — the full calendar control (DisplayDate/SelectedDate/
// FirstDayOfWeek/SelectionMode + the blackout date ranges).
class VAML_CORE_EXPORT Calendar final : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_Calendar.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Calendar) }; }
    Calendar();

    [[nodiscard]] SetResult set_display_date(std::int64_t value);
    [[nodiscard]] std::int64_t display_date() const;
    [[nodiscard]] SetResult set_selected_date(std::int64_t value);
    [[nodiscard]] std::int64_t selected_date() const;
    [[nodiscard]] SetResult set_first_day_of_week(std::int32_t value);
    [[nodiscard]] std::int32_t first_day_of_week() const;
    [[nodiscard]] SetResult set_selection_mode(std::int32_t value);
    [[nodiscard]] std::int32_t selection_mode() const;

    // --- the authored blackout date ranges (real collection surface) --------
    void set_blackout_dates(CalendarBlackoutDatesCollection dates);
    [[nodiscard]] const CalendarBlackoutDatesCollection& blackout_dates() const noexcept;

    // --- SelectedDatesChanged notification -----------------------------------
    [[nodiscard]] vaml::Signal<void()>& selected_dates_changed() { return onSelectedDatesChanged_; }

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    CalendarBlackoutDatesCollection blackout_;
    vaml::Signal<void()> onSelectedDatesChanged_;
};

} // namespace vaml
