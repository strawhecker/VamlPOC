#pragma once
// S1502 — the REAL `Control` base (WPF Control.cs:20 `public class Control : FrameworkElement`).
//
// This closes the phantom-owner gap for the `"Control"` DP owner: before this
// class existed, `ElementDpFidelity.cpp` registered DPs (Background / BorderBrush /
// BorderThickness / Foreground / the Font* family / Template …) under the owner
// string "Control" while NO `Control` C++ class existed — the exact "owner string
// names a fiction" phantom the project forbids. With this real type in the tree,
// every `"Control"`-owner registration names a REAL class, `dynamic_cast<Control*>`
// succeeds, and `Button : ButtonBase : ContentControl : Control : FrameworkElement`
// is a 1:1 translation of the WPF source hierarchy.
//
// The shared Control DP surface (Background/Foreground/Font*/Padding/Border*/
// Template …) is owned under the composite `(name, ownerType="Control")` identity
// (11s). Those DPs are registered once (guarded) by the fidelity closure / the
// concrete-control construction path; this base type is the WPF-true owner node
// they key against (NOT a stub — it is the permanent, forward-extendable base the
// whole Control branch derives from).
//
// ZERO new locks (ADR-018). Not a built-in element (base type only).

#include "vaml/core/FrameworkElement.h"

namespace vaml {

class VAML_CORE_EXPORT Control : public FrameworkElement
{
public:
    #include "vaml/core/generated/property/ids_Control.inc"
    Control();
    ~Control() override;
};

} // namespace vaml
