#pragma once
// S1503 — the REAL `Selector` base (WPF Primitives\Selector.cs:28
// `public abstract class Selector : ItemsControl`).
//
// Closes the phantom-owner gap for the `"Selector"` DP owner: before this
// class existed, `ElementDpFidelity.cpp` registered the shared selection DPs
// (IsSelectionActive / IsSynchronizedWithCurrentItem / SelectedValue /
// SelectedValuePath …) under the owner string "Selector" while NO `Selector`
// C++ class existed — the exact "owner string names a fiction" phantom the
// project forbids. With this real type in the tree every `"Selector"`-owner
// registration names a REAL class, `dynamic_cast<Selector*>` succeeds, and
// `ListBox : Selector : ItemsControl : Control : FrameworkElement` is a 1:1
// translation of the WPF source hierarchy.
//
// WPF `Selector` is `abstract` but declares NO abstract/pure members — the
// faithful C++ idiom for that is a PROTECTED constructor (never instantiable
// on its own, only through a concrete Selector). The concrete Selector-owned
// DP surface (SelectedIndex/SelectedItem/SelectedValue/SelectedValuePath/
// IsSynchronizedWithCurrentItem/IsSelectionActive + SelectionChanged) is
// registered once under the composite `(name, ownerType="Selector")` identity
// (11s) by the DP-fidelity closure / concrete construction path; this base is
// the WPF-true owner node they key against.
//
// Selector : ItemsControl (WPF Selector.cs:28). It re-bases ItemsControl so a
// `Selector`-derived control (ListBox/ComboBox/TabControl) also derives the
// real `ItemsControl : Control : FrameworkElement` chain.
//
// ZERO new locks (ADR-018). Abstract base type only (not a built-in element).

#include "vaml/core/ItemsControl.h"

namespace vaml {

class VAML_CORE_EXPORT Selector : public ItemsControl
{
public:
    #include "vaml/core/generated/property/ids_Selector.inc"
    ~Selector() override;

protected:
    // WPF `protected Selector()` (Selector.cs) — abstract with no pure members;
    // the protected-ctor C++ idiom forbids standalone instantiation while
    // letting ListBox/ComboBox/TabControl (MultiSelector) derive + construct.
    Selector();

    // WPF ItemContainerGenerator-driven selection core + selection change
    // notification are delivered by the concrete selector controls (S1503 /
    // their own sprints). This base is the WPF-true owner node + type-tree edge.
};

} // namespace vaml
