#pragma once
// S1500 — per-class header for RepeatButton (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/FrameworkElement.h" // S824 — the REAL FrameworkElement base (Control : FrameworkElement in WPF, so every element class derives it)
#include "vaml/core/ButtonBase.h"
#include "vaml/core/ICommand.h"      // S246 — the ONE command interface (Button : ICommandSource)
#include "vaml/core/ICommandSource.h"// 11n-2 — the command-invoking touchpoint anchor
#include "vaml/core/Value.h"         // Value — the command-parameter domain
#include "vaml/core/StickyNote.h"    // 11k-A — the StickyNote annotation control (+ CAF engine)
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace vaml {


// RepeatButton — REAL control (11k-2). The toolkit NumericUpDown/NumUpDown
// SPIN-BUTTON base: a ButtonBase-faithful Click + Delay/Interval + IsPressed.
// WPF-faithful branch: RepeatButton : ButtonBase (Click + Command + IsPressed).
// The auto-repeat TIMER loop (fires Click repeatedly while pressed) is the
// S649/11k-11 continuation (recorded NO-GAP not silent); the Click raise +
// Delay/Interval/IsPressed surface is the real 11k-2 core.
class VAML_CORE_EXPORT RepeatButton final : public ButtonBase
{
public:
    #include "vaml/core/generated/property/ids_RepeatButton.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::RepeatButton) }; }
    RepeatButton();

    // --- Click routed event (ButtonBase-faithful) -------------------------
    // Raises the BUBBLING ClickEvent (S320/S321) with source==this; a handled
    // return reflects whether any handler stopped the route.
    [[nodiscard]] bool raise_click();

    // --- Delay / Interval (REAL DPs; Int32, milliseconds) -----------------
    [[nodiscard]] SetResult set_delay(std::int32_t v);
    [[nodiscard]] std::int32_t delay() const;
    [[nodiscard]] SetResult set_interval(std::int32_t v);
    [[nodiscard]] std::int32_t interval() const;

    // --- IsPressed (REAL DP; Bool via Int32, default false) ---------------
    [[nodiscard]] SetResult set_is_pressed(bool value);
    [[nodiscard]] bool is_pressed() const;

    // --- ICommandSource (11n-2) -------------------------------------------
    // A RepeatButton is a command-holding button: on raise_click it executes
    // its Command (CanExecute-gated), exactly like Button (WPF
    // RepeatButton : ButtonBase).
    [[nodiscard]] vaml::ICommand* source_command() const noexcept override;
    [[nodiscard]] vaml::Value source_command_parameter() const override;
    [[nodiscard]] DependencyObject* source_command_target() const noexcept override;

    [[nodiscard]] SetResult set_command(vaml::ICommand* cmd);
    [[nodiscard]] vaml::ICommand* command() const noexcept;
    [[nodiscard]] SetResult set_command_parameter(vaml::Value value);
    [[nodiscard]] vaml::Value command_parameter() const;

protected:
    // 11k-2 real RepeatButton algorithm: a bounded default button box; the
    // S123 finalizer applies the stretch-vs-wrap. The repeat timer loop is the
    // S649 continuation.
    vaml::Size MeasureOverride(const vaml::Size& available) override;
};

} // namespace vaml
