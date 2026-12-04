#pragma once
// S1500 — per-class header for MenuItem (segmented from Element.h).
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


// Menu + MenuItem + ContextMenu — REAL menu controls (S491). WPF-faithful:
// Menu is an ItemsControl with an IsMainMenu surface; MenuItem is a
// HeaderedItemsControl (Header + nested items + Click + Checkable) carrying
// the S464 Command/CommandParameter hand-off; ContextMenu is a popup host
// (IsOpen + Placement). MenuItem.Click raises the BUBBLING "Click" event.
class VAML_CORE_EXPORT MenuItem final : public FrameworkElement, public ICommandSource
{
public:
    #include "vaml/core/generated/property/ids_MenuItem.inc"
    [[nodiscard]] ::vaml::ElementTypeId gettype() const noexcept override { return ::vaml::ElementTypeId{ static_cast<std::uint16_t>(::vaml::OwnerIDS::MenuItem) }; }
    MenuItem();

    // --- Header (REAL DP; String, default "") -------------------------------
    [[nodiscard]] SetResult set_header(std::string value);
    [[nodiscard]] std::string header() const;

    // --- Command / CommandParameter (REAL DPs; String) — the S464 surface ---
    // The authored Command name is resolved + EXECUTED through the S464 command
    // registry (RegisterCommand/ExecuteCommand). CommandParameter is the Value
    // passed on execute. The reader's attribute-authoring stores the names; the
    // exposure to a command registry is via execute_command(name, param).
    [[nodiscard]] SetResult set_command(std::string value);
    [[nodiscard]] std::string command() const;
    [[nodiscard]] SetResult set_command_parameter(std::string value);
    [[nodiscard]] std::string command_parameter() const;

    // --- ICommandSource (11n-2) -------------------------------------------
    // A MenuItem is ALSO a real command-holding object (WPF MenuItem :
    // HeaderedItemsControl, ICommandSource). command_object holds the REAL
    // `vaml::ICommand*` (DECISION-1: ONE S246 interface); when set,
    // raise_click executes it (CanExecute-gated) IN ADDITION to the S464
    // string-command surface.
    [[nodiscard]] vaml::ICommand* source_command() const noexcept override;
    [[nodiscard]] vaml::Value source_command_parameter() const override;
    [[nodiscard]] DependencyObject* source_command_target() const noexcept override;

    [[nodiscard]] SetResult set_command_object(vaml::ICommand* cmd);
    [[nodiscard]] vaml::ICommand* command_object() const noexcept;
    [[nodiscard]] SetResult set_command_parameter_object(vaml::Value value);


    // --- Checkable / IsChecked (REAL DPs; Bool via Int32, default false) ----
    [[nodiscard]] SetResult set_is_checkable(bool value);
    [[nodiscard]] bool is_checkable() const;
    [[nodiscard]] SetResult set_is_checked(bool value);
    [[nodiscard]] bool is_checked() const;

    // --- IsSubmenuOpen / Role (REAL DPs) ------------------------------------
    [[nodiscard]] SetResult set_is_submenu_open(bool value);
    [[nodiscard]] bool is_submenu_open() const;
    [[nodiscard]] SetResult set_role(std::int32_t value);
    [[nodiscard]] std::int32_t role() const;

    // --- Nested items + Command execution -----------------------------------
    // add_item adopts an owned nested MenuItem (a submenu). A click raises the
    // BUBBLING "Click" event and, when a Command is authored, executes it via
    // the provided registry/execute-seam. Returns a handled flag.
    void add_item(std::unique_ptr<MenuItem> item);
    [[nodiscard]] std::size_t item_count() const noexcept;
    // Raises the Click routed event; when Command is non-empty this is the
    // S464 execute seam (the caller supplies the execute callback that resolves
    // the command). Returns true if any handler handled the route.
    [[nodiscard]] bool raise_click();

    [[nodiscard]] vaml::Signal<void()>& checked_changed() { return onCheckedChanged_; }

protected:
    vaml::Size MeasureOverride(const vaml::Size& available) override;

private:
    vaml::Signal<void()> onCheckedChanged_;
    void apply_checked(bool newState);
};

} // namespace vaml
