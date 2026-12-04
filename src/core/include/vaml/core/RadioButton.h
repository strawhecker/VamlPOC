#pragma once
// S1500 — per-class header for RadioButton (segmented from Element.h).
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


// [MINIMAL REAL] Element CheckBox — RESOLVED BY S404 (Sprint 10). Do NOT extend silently; do NOT backfill.

// RadioButton — REAL control (S471, Sprint 11c). RESOLVES the S087 MINIMAL
// REAL seed at its own sprint (NO-GAP, not a backfill): re-based onto UIElement
// so it participates in the visual tree + hit-testing + routed events.
//
// S471 surface (the S471 title: "IsChecked + group semantics + Checked/Unchecked"):
//   - IsChecked (REAL DP; Bool via Int32, default false): the checked state.
//   - GROUP SEMANTICS (the honest single-parent model): a GROUPLESS RadioButton
//     (no GroupName) excludes ONLY its sibling RadioButtons under the SAME
//     visual parent. `set_checked(true)` on a button CLEARS every sibling
//     RadioButton's IsChecked (exclusive within the parent) — WPF-faithful for
//     the common single-group case. True `GroupName` string grouping is
//     recorded NO-GAP to a later step (not fabricated here).
//   - ROUTED Checked/Unchecked events (the Sprint-8 RoutedEvent engine):
//     checking raises the BUBBLING "Checked" event, unchecking raises
//     "Unchecked" (source==this), on a REAL check/uncheck.
//   - The rendered check-glyph (a Solid fill on the shared Background brush,
//     mirroring the S401 Button default template via the S364 visual-state
//     engine) is the vulkan classifier; the IsChecked + exclusive-group +
//     checked-changed are the S471 real algorithm (core, headless-tested).
class VAML_CORE_EXPORT RadioButton final : public ToggleButton
{
public:
    #include "vaml/core/generated/property/ids_RadioButton.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::RadioButton) }; }
    RadioButton();

    // --- IsChecked (REAL DP; Bool via Int32, default false) ----------------
    // Checking clears all SIBLING RadioButtons under the same visual parent
    // (exclusive group). A real change raises Checked/Unchecked + fires the
    // checked_changed Signal.
    [[nodiscard]] SetResult set_checked(bool value);
    [[nodiscard]] bool is_checked() const;

    // --- Checked/Unchecked routed events -----------------------------------
    [[nodiscard]] vaml::Signal<void()>& checked_changed() { return onCheckedChanged_; }

protected:
    // S471 real RadioButton algorithm: the default check-box slot box; the
    // rendered glyph is the vulkan classifier.
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    vaml::Signal<void()> onCheckedChanged_;
    void apply_change(bool newState);
};

} // namespace vaml
