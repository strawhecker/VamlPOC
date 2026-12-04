#pragma once
// S1500 — per-class header for Button (segmented from Element.h).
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
#include "vaml/core/ControlTemplate.h" // S1502b — complete VisualState (dissolved Impl needs the type)
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace vaml {


// Button — REAL control (S401). RESOLVES the S087 MINIMAL REAL seed at its own
// sprint (NO-GAP, not a backfill): re-based onto UIElement so it participates
// in the visual tree + Measure/Arrange + input hit-testing + routed events.
//
// S401 surface (the S401 title: "template, hover/pressed visual, Click routed
// event, IsEnabled"):
//   - TEMPLATE / VISUAL STATES: a Button carries a ControlTemplate (S364) whose
//     VisualState set is Normal / Hover / Pressed (the templated Button restyle
//     already proven at S365). The DEFAULT implicit Button template (built on
//     S363/S367) has Normal=neutral gray / Hover=lighter / Pressed=darker fills
//     driven through the shared "Background" Color DP (registered by the S364
//     visual-state engine). set_visual_state(name) / visual_state() expose the
//     live swap + the current state.
//   - CLICK (routed event): a Button raises the BUBBLING ClickEvent (S320/S321)
//     when a press+release hit-tests the button itself — the S324 click flow
//     already raises Click on the hit element, and a re-based Button IS a
//     hit-testable UIElement, so a click on a Button automatically raises
//     ClickEvent with source==the Button. `raise_click()` lets a control /
//     markup raise it explicitly (e.g. IsEnabled-gated). `Click="OnClick"`
//     markup wiring (S322) already resolves ClickEvent handlers on real
//     UIElements.
//   - ISENABLED (REAL DP; Bool via Int32, default true): gates the Click
//     routing — an IsEnabled=false Button does NOT raise Click (WPF-faithful),
//     and reports the visual Disabled state (recorded: a disabled visual tint is
//     S401's default; the S205 shader-level disabled fade is the render step).
//     A disabled Button is not pressable (the input marshaller still hit-tests,
//     but raise_click is gated off).
//
// SCOPE (recorded, NOT silent): the FULL templated content tree + the Template
// Binding re-skin of a Button restyled by app markup is the S364/S365 machinery
// (already real); the S401 Button supplies its OWN default implicit template +
// the hover/pressed/disabled visual states. The rendered quad (the default
// fill + the hover/pressed swap at the renderer) is emitted by the vulkan
// classify_merge_element (a Button classifies to MaterialKind::Solid, the
// default Button material); the live per-state brush re-render is the
// [s401-live]/S409_1 path — recorded NO-GAP, not silent.
class VAML_CORE_EXPORT Button final : public ButtonBase
{
public:
    #include "vaml/core/generated/property/ids_Button.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::Button) }; }
    Button();
    // S1502a/S1502b — the former pimpl is DISSOLVED; the VisualState set is a
    // direct member (VisualState is now complete via ControlTemplate.h). The
    // destructor stays out-of-line (default in Button.cpp) for stable
    // VAML_CORE_EXPORT ABI; the vector<VisualState> member is fully defined here.
    ~Button() override;

    // --- IsEnabled (REAL DP; Bool via Int32, default true) ----------------
    // Gates the Click routing: false -> raise_click is a no-op (WPF-faithful).
    [[nodiscard]] SetResult set_is_enabled(bool value);
    [[nodiscard]] bool is_enabled() const;

    // --- Click routed event (S401) -----------------------------------------
    // Raises the BUBBLING ClickEvent with source==this button, UNLESS the
    // button is disabled (is_enabled()==false -> no-op, WPF-faithful). The
    // S324/S323 input flow hit-tests the button and raises Click on it; this
    // accessor lets a control / markup raise it explicitly. A handled return
    // reflects whether any handler stopped the route.
    [[nodiscard]] bool raise_click();

    // --- Visual states (S401 template / hover / pressed) -------------------
    // The WPF-faithful named state: "Normal" / "Hover" / "Pressed" / "Disabled".
    // set_visual_state enters that state (swapping the Background brush color
    // through the S364 visual-state engine against the default implicit
    // template); visual_state() reports the current one (default "Normal").
    // The input flow (hovered/pressed from InputMarshaller) drives the Hover/
    // Pressed transitions; raise_click is IsEnabled-gated.
    [[nodiscard]] SetResult set_visual_state(std::string name);
    [[nodiscard]] std::string visual_state() const;

    // --- ICommandSource (anchor 11n-2) --------------------------------------
    // DECISION-1: Command is the REAL `vaml::ICommand*` (ONE S246 interface),
    // stored via the UntypedPtr DP. A Button is now a command-holding object:
    // when invoked (raise_click) it executes its Command.CanExecute-gated
    // Execute(CommandParameter). CommandParameter is a Value (the VAML value
    // domain; string literals stay Value::String). CommandTarget is
    // DependencyObject* (the target the command is routed to; null => self).
    [[nodiscard]] vaml::ICommand* source_command() const noexcept override;
    [[nodiscard]] vaml::Value source_command_parameter() const override;
    [[nodiscard]] DependencyObject* source_command_target() const noexcept override;

    [[nodiscard]] SetResult set_command(vaml::ICommand* cmd);
    [[nodiscard]] vaml::ICommand* command() const noexcept;
    [[nodiscard]] SetResult set_command_parameter(vaml::Value value);
    [[nodiscard]] vaml::Value command_parameter() const;
    [[nodiscard]] SetResult set_command_target(DependencyObject* target);
    [[nodiscard]] DependencyObject* command_target() const noexcept;

protected:
    // S401 real Button algorithm: a Button measures at its natural (content)
    // size — it defers to its VisualState/Background for the render fill and
    // reports a bounded default box (the S400_1 nominal 20x16 button slot). The
    // base ArrangeOverride is the no-op (a leaf places nothing); the default
    // fill quad is emitted by the vulkan classifier (MaterialKind::Solid).
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    // S1502a — DISSOLVED Impl. WPF's ButtonBase carries its visual state
    // directly on the control; the pimpl was a C++-only ownership indirection,
    // not a WPF fidelity artifact. The four default states (Normal/Hover/
    // Pressed/Disabled) + the current state name are now plain Button members.
    // Normal=neutral gray / Hover=lighter / Pressed=darker / Disabled=faded
    // (the S205-level fade is the render step). Built once by ensure_states().
    std::vector<VisualState> states_;
    std::string              current_ = "Normal";
    void ensure_states();   // builds the four default template states on first use
};

} // namespace vaml
