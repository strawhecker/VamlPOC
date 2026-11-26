#pragma once
// S1502 — the REAL `ToggleButton` base (WPF ToggleButton.cs:18
// `public class ToggleButton : ButtonBase`).
//
// Closes the phantom-owner gap for the `"ToggleButton"` DP owner: `IsChecked` /
// `IsThreeState` are owned under `(name, ownerType="ToggleButton")` (11s). This
// real class is that owner node; `dynamic_cast<ToggleButton*>`,
// `dynamic_cast<ButtonBase*>`, `dynamic_cast<ContentControl*>`,
// `dynamic_cast<Control*>` all succeed on a CheckBox/RadioButton, and
// `CheckBox : ToggleButton : ButtonBase : ContentControl : Control : FrameworkElement`
// is 1:1 with the WPF source. The CheckBox/RadioButton keep their own
// IsChecked/three-state/toggle behavior; ToggleButton is the shared owner node.
//
// ZERO new locks (ADR-018). Base type only (not a built-in element).

#include "vaml/core/ButtonBase.h"

namespace vaml {

class VAML_CORE_EXPORT ToggleButton : public ButtonBase
{
public:
    #include "vaml/core/generated/property/ids_ToggleButton.inc"
    ToggleButton();
    ~ToggleButton() override;
};

} // namespace vaml
