#pragma once
// S1502 — the REAL `ButtonBase` base (WPF ButtonBase.cs:20
// `public abstract class ButtonBase : ContentControl, ICommandSource`).
//
// Closes the phantom-owner gap for the `"ButtonBase"` DP owner: `Command` /
// `CommandParameter` / `CommandTarget` / `ClickMode` / `IsPressed` are owned
// under `(name, ownerType="ButtonBase")` (11s). This real class is that owner
// node and the WPF `ICommandSource` implementor; `dynamic_cast<ButtonBase*>`
// succeeds, and `Button : ButtonBase : ContentControl : Control : FrameworkElement`
// is 1:1 with the WPF source.
//
// ButtonBase implements the three `ICommandSource` query methods (reading the
// `"ButtonBase"`-owner DPs) so it is a concrete base — the derived Button/
// RepeatButton add `set_command` … + `raise_click`, ToggleButton/CheckBox/
// RadioButton inherit the neutral queries (a CheckBox carries Command via
// ButtonBase exactly as WPF, but does not execute it here).
//
// ZERO new locks (ADR-018). Base type only (not a built-in element).

#include "vaml/core/ContentControl.h"
#include "vaml/core/ICommandSource.h"

namespace vaml {

class VAML_CORE_EXPORT ButtonBase : public ContentControl, public ICommandSource
{
public:
    #include "vaml/core/generated/property/ids_ButtonBase.inc"
    ButtonBase();
    ~ButtonBase() override;

    // ICommandSource (WPF ButtonBase) — read the `"ButtonBase"`-owner DPs.
    [[nodiscard]] vaml::ICommand* source_command() const noexcept override;
    [[nodiscard]] vaml::Value source_command_parameter() const override;
    [[nodiscard]] DependencyObject* source_command_target() const noexcept override;
};

} // namespace vaml
