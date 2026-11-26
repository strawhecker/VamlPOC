#pragma once
// S1503 — the REAL `MultiSelector` base (WPF Primitives\MultiSelector.cs:20
// `public abstract class MultiSelector : Selector`).
//
// MultiSelector is the base of the controls that support MULTIPLE selection
// (DataGrid / ListBox in its Extended/Multiple modes conceptually / etc.). It
// adds the multi-selection surface (CanSelectMultipleItems / SelectedItems /
// BeginUpdateSelectedItems / EndUpdateSelectedItems / IsUpdatingSelectedItems).
// This real type completes the WPF-true chain
//   <multi-select control> : MultiSelector : Selector : ItemsControl : Control
// so no owner-string is a fiction and the DAG ancestry is 1:1 with source.
//
// WPF `MultiSelector` is `abstract` with no pure members — the faithful C++
// idiom is a PROTECTED constructor.
//
// ZERO new locks (ADR-018). Abstract base type only (not a built-in element).

#include "vaml/core/Selector.h"

namespace vaml {

class VAML_CORE_EXPORT MultiSelector : public Selector
{
public:
    ~MultiSelector() override;

protected:
    // WPF `protected MultiSelector()` (MultiSelector.cs).
    MultiSelector();
};

} // namespace vaml
