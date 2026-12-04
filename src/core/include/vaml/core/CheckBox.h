#pragma once
// S1500 — per-class header for CheckBox (segmented from Element.h).
#include "vaml/core/ElementTypes.h"
#include "vaml/core/Brush.h"          // S643b-1 — Brush (object paint accessors)
#include "vaml/core/DependencyObject.h"
#include "vaml/core/FlowDocument.h" // 11k_12 — the RichTextBox flow-content model (FlowDocument/Paragraph/Run/Span/Section), WPF Documents\*.cs
#include "vaml/core/GridLength.h" // GridLength, RowDefinition, ColumnDefinition (S131)
#include "vaml/core/TextLayout.h" // S400 — text_layout_plan / default_text_metric (Measure basis)
#include "vaml/core/UIElement.h"  // StackPanel/Grid's base (S129/S131 re-base — RESOLVED seeds)
#include "vaml/core/ToggleButton.h"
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


// CheckBox — REAL control (S404). RESOLVES the S087 MINIMAL REAL seed at its own
// sprint (NO-GAP, not a backfill): re-based onto UIElement so it participates
// in the visual tree + hit-testing + routed events.
//
// S404 surface (the S404 title: "toggle + IsChecked two-way binding"):
//   - IsChecked (REAL DP; INULLABLE bool, the WPF-FAITHFUL third state —
//     `bool?` confirmed from E:\GitRepos\wpf ToggleButton.IsCheckedProperty —
//     carried on the Int32 payload as {0=unchecked, 1=checked, 2=indeterminate}):
//     the checked state, TWO-WAY BOUND (S244; a toggle writes the new state
//     back to the VM).
//   - IsThreeState (REAL DP; Bool via Int32, default false): when true the
//     toggle CYCLES checked -> indeterminate -> unchecked (WPF on-toggle cycle);
//     when false it toggles checked <-> unchecked (indeterminate unreachable).
//   - TOGGLE: a hit/release on the CheckBox (or a programmatic `toggle()`) calls
//     the WPF on-toggle cycle (source-confirmed): true+IsThreeState->null,
//     true+!IsThreeState->false, false->true, null->false.
//   - The rendered check-box glyph (a Solid box with the check/indeterminate
//     marker) is the vulkan classifier; the toggle + IsChecked + two-way binding
//     are the S404 real algorithm (core, headless-tested).
//
// SCOPE (recorded NOT silent): the rendered check glyph (the Solid box + the
// check marker) is the vulkan classifier (deferred to S409_1 for the live draw);
// the IsChecked toggle + two-way binding + tri-state are the S404 real algorithm.
class VAML_CORE_EXPORT CheckBox final : public ToggleButton
{
public:
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::builtin_type_ids::CheckBox) }; }
    CheckBox();

    // The nullable bool surface (the WPF-faithful third state). 0=unchecked,
    // 1=checked, 2=indeterminate. set_checked accepts any of the three;
    // is_checked() returns the state.
    [[nodiscard]] SetResult set_checked(std::int32_t state); // 0/1/2
    [[nodiscard]] std::int32_t checked() const;              // 0/1/2

    // IsThreeState (real DP; Bool, default false) — toggles on/off the third
    // (indeterminate) state.
    [[nodiscard]] SetResult set_is_three_state(bool value);
    [[nodiscard]] bool is_three_state() const;

    // --- Toggle (S404) ------------------------------------------------------
    // The WPF on-toggle cycle (source-confirmed from ToggleButton.cs):
    //   IsThreeState==true : checked(1) -> indeterminate(2) -> unchecked(0) -> checked(1)
    //   IsThreeState==false: checked(1) <-> unchecked(0) (indeterminate unreachable)
    // A real change raises the BUBBLING "CheckedChanged" routed event +
    // fires the checked_changed Signal + writes back through the S244 two-way
    // IsChecked binding. Returns the new state.
    [[nodiscard]] std::int32_t toggle();

    // --- Value-changed notification ----------------------------------------
    [[nodiscard]] vaml::Signal<void()>& checked_changed() { return onCheckedChanged_; }

protected:
    // S404 real CheckBox algorithm: the default check-box slot box; the rendered
    // glyph is the vulkan classifier. The S123 finalizer applies the rule.
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    vaml::Signal<void()> onCheckedChanged_;
    void apply_change(std::int32_t newState);
};

} // namespace vaml
