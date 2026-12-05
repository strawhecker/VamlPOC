#pragma once
// VAML Freezable — the immutable/animatable content base
// (WPF System.Windows.Freezable). 11n-3-adjacent base; consumed by
// InputBinding (11n-2: InputBinding : Freezable) and by Animatable
// (11n-5: Model3D/Geometry3D : Animatable : Freezable).
//
// WPF-faithful shape: Freezable owns a Freeze state (IsFrozen) + the
// changed/Changed notifications; a frozen Freezable is IMMUTABLE (reads are
// safe; writes throw InvalidOperationException — WPF's
// "Cannot change a Freezable after it has been frozen").
//
// VAML keeps it MINIMAL-faithful (REAL surface, not a STUB / not MINIMAL
// REAL in the scaffold sense — this is a kept base, forward-extended by the
// 11n-2 InputBinding + 11n-5 Animatable steps). It derives from
// DependencyObject (the effective-value/value-store host) so a Freezable can
// carry DPs (e.g. InputBinding's Command/CommandParameter/CommandTarget,
// Geometries' properties).
//
// ADR-018: ZERO new locks (single-threaded affinity; the Freeze state is a
// plain member, not atomic — reads/writes on the affinity thread only).

#include "vaml/core/DependencyObject.h"
#include "vaml/core/export.h"

#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace vaml {

class VAML_CORE_EXPORT Freezable : public DependencyObject
{
public:
    bool is_frozen() const noexcept { return frozen_; }

    // Freezes this Freezable (irreversible — WPF-faithful). After Freeze(),
    // is_frozen() is true and any value write throws InvalidOperationException
    // (the WPF "cannot change a frozen Freezable" guard). The Changed
    // notification is suppressed once frozen (a frozen Freezable cannot
    // change — WPF suppresses Changed on frozen objects).
    void Freeze();

    // --- Changed notification (weak-lifetime contract; the 11n-4
    //     IWeakEventListener subscription-lifetime seam). -------------------
    // Fires when the Freezable's content CHANGES (only while not frozen;
    // frozen objects cannot change, so no Changed fires). REGISTRATION ORDER,
    // copy-before-invoke — the codebase-established token pattern. A subscriber
    // that needs the weak-lifetime contract subscribes via IWeakEventListener
    // (11n-4) rather than holding this owner directly.
    using ChangedHandler = std::function<void()>;
    using ChangedToken   = std::size_t;

    [[nodiscard]] ChangedToken add_changed(ChangedHandler handler);
    void remove_changed(ChangedToken token);

    // --- Clone (WPF Freezable.Clone / CloneCore / CreateInstanceCore) -----
    // A deep, unfrozen structural copy: CreateInstanceCore() makes a fresh
    // instance of the concrete type, then CloneCore() copies content. The
    // returned object is owned by the caller. WPF keeps Clone() non-virtual
    // and dispatches through the virtual CreateInstanceCore/CloneCore pair —
    // mirrored here exactly.
    [[nodiscard]] Freezable* clone() const
    {
        Freezable* copy = create_instance_core();
        copy->clone_core(*this);
        return copy;
    }

protected:
    // WPF Freezable.CreateInstanceCore() — abstract in WPF. Here it has a
    // LOUDLY-FAILING default (throws) so a concrete Freezable that has not yet
    // translated Clone support fails visibly rather than returning a silently
    // wrong/empty copy. Types that participate in cloning override this.
    [[nodiscard]] virtual Freezable* create_instance_core() const
    {
        throw std::logic_error(
            "Freezable::CreateInstanceCore not implemented for this type");
    }

    // WPF Freezable.CloneCore(Freezable source) — copies content from source
    // into this freshly-created instance. Base copies the DependencyObject
    // value store; subclasses extend with their own members.
    virtual void clone_core(const Freezable& source);
    // Fires the Changed notification (subclasses call this after mutating
    // content while not frozen). No-op when frozen.
    void fire_changed();

    // Subclasses must reject writes after Freeze() — this helper centralizes the
    // WPF "cannot change a frozen Freezable" throw so every value DP on a
    // Freezable-derived type enforces the freeze invariant uniformly.
    // NOT [[noreturn]]: it only throws when already frozen (a conditional
    // thrower that returns normally while unfrozen).
    void throw_if_frozen(const char* what) const;

private:
    std::vector<std::pair<ChangedToken, ChangedHandler>> changed_;
    ChangedToken next_changed_token_ = 1;
    bool frozen_ = false;
};

} // namespace vaml
