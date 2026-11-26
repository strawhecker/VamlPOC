#pragma once
// S1504 (dep:S1503) — the REAL `RangeBase` base (WPF
// Primitives\RangeBase.cs:19 `public abstract class RangeBase : Control`).
//
// Closes the phantom-owner gap for the `"RangeBase"` DP owner: before this
// class existed, ElementDpFidelity.cpp registered LargeChange/SmallChange
// under the owner string "RangeBase" while NO `RangeBase` C++ class existed —
// the exact "owner string names a fiction" phantom the project forbids. With
// this real type in the tree every `"RangeBase"`-owner registration names a
// REAL class, `dynamic_cast<RangeBase*>` succeeds, and
// `Slider/ProgressBar/ScrollBar : RangeBase : Control : FrameworkElement` is a
// 1:1 translation of the WPF source hierarchy (Slider.cs:31, ProgressBar.cs:29,
// ScrollBar.cs:46 all `: RangeBase`).
//
// WPF `RangeBase` is `abstract` but declares NO abstract/pure members — the
// faithful C++ idiom is a PROTECTED constructor (never instantiable on its own,
// only through a concrete range control). The shared RangeBase DP surface
// (Value/Minimum/Maximum/SmallChange/LargeChange + the ValueChanged routed
// event) is registered once, guarded, under the composite
// `(name, ownerType="RangeBase")` identity (11s) by
// `detail::ensure_rangebase_properties_registered()` — invoked from this base
// constructor so any concrete range control's construction guarantees it.
//
// WPF-RANGE DEFAULTS (RangeBase.cs): Minimum 0.0, Maximum 1.0, Value 0.0,
// SmallChange 0.1, LargeChange 1.0. The derived controls OVERRIDE the Maximum
// default (Slider 10.0 — Slider.cs:56; ProgressBar 100.0 — ProgressBar.cs:40;
// ScrollBar inherits 1.0) — that per-type default override + the
// coerce/validate pipeline (CoerceMaximum/ConstrainToRange/IsValidDoubleValue/
// IsValidChange) is the S1504-C/B continuation (recorded NO-GAP, not silent).
//
// S1504-A increment: real class + type-tree edge + base DP registration +
// canonical typed accessors. The `Value`/`Minimum`/`Maximum` axis still lives
// under the per-control owners until S1504-C re-homes it onto this single base
// owner (the accessors below read the `"RangeBase"` pair; the concrete
// controls keep their own owner pair until the C re-home, so both coexist).
//
// ZERO new locks (ADR-018). Abstract base type only (not a built-in element).

#include "vaml/core/Control.h"          // RangeBase : Control (RangeBase.cs:19)
#include "vaml/core/DependencyObject.h" // Set/Get/SetResult/PropertyId
#include "vaml/core/Value.h"            // Value::Double
#include "vaml/core/Signal.h"          // the value-changed Signal anchor

namespace vaml {

class VAML_CORE_EXPORT RangeBase : public Control
{
public:
    #include "vaml/core/generated/property/ids_RangeBase.inc"
    ~RangeBase() override;

    // --- Value / Minimum / Maximum (WPF RangeBase DPs; Double) -------------
    // Canonical (owner "RangeBase") accessors. Value is clamped to
    // [Minimum, Maximum] on Set (the S1504-C coerce pipeline is the full
    // RangeBase.ConstrainToRange; here the clamp is applied at the accessor,
    // preserving the observable invariant headlessly).
    [[nodiscard]] SetResult set_value(double v);
    [[nodiscard]] double value() const;
    [[nodiscard]] SetResult set_minimum(double v);
    [[nodiscard]] double minimum() const;
    [[nodiscard]] SetResult set_maximum(double v);
    [[nodiscard]] double maximum() const;

    // --- SmallChange / LargeChange (WPF RangeBase DPs; Double) -------------
    [[nodiscard]] SetResult set_small_change(double v);
    [[nodiscard]] double small_change() const;
    [[nodiscard]] SetResult set_large_change(double v);
    [[nodiscard]] double large_change() const;

    // --- ValueChanged (WPF RangeBase.ValueChanged bubbled routed event) ----
    // The concrete range controls own the LIVE change path until S1504-C
    // re-homes it here; this base exposes the canonical signal anchor so a
    // RangeBase-typed observer has the WPF-true surface.
    [[nodiscard]] vaml::Signal<void()>& value_changed() { return range_value_changed_; }

protected:
    // WPF `protected RangeBase()` (RangeBase.cs) — abstract with no pure
    // members; the protected-ctor C++ idiom forbids standalone instantiation
    // while letting Slider/ProgressBar/ScrollBar derive + construct. Registers
    // the shared RangeBase DP surface once (guarded).
    RangeBase();

private:
    // Distinct member name (NOT `onValueChanged_`) so a derived control's own
    // `onValueChanged_` does not shadow this base member (-Wshadow clean).
    vaml::Signal<void()> range_value_changed_;
};

} // namespace vaml
