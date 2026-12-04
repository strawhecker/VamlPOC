#pragma once
// ===========================================================================
// VAML DependencyPropertyKey — 1:1 with
//   WindowsBase/System/Windows/DependencyPropertyKey.cs
//   (`public sealed class DependencyPropertyKey`).
//
// ROLE (WPF ground truth): the AUTHORIZATION key for a READ-ONLY dependency
// property. Acquired via DependencyProperty.RegisterReadOnly /
// RegisterAttachedReadOnly and required by DependencyObject.SetValue to write a
// value the property's own owner otherwise forbids. It carries exactly ONE
// field — the DependencyProperty it unlocks (`_dp`, DependencyPropertyKey.cs).
//
// MAPPING — DependencyPropertyKey  vs  PropertyKey (PropertyKey.h): these are
// DIFFERENT concepts and MUST NOT be conflated (recorded, not assumed):
//   * `PropertyKey`   — the (name, type, owner, flags) IDENTITY tuple; the
//                       numeric `PropertyId` is its identity. It says "which
//                       property this is".
//   * `DependencyPropertyKey` — this type — a capability TOKEN bound to ONE
//                       DependencyProperty instance; possession authorizes a
//                       read-only write. It says "may I set it". WPF keeps them
//                       distinct (`FromNameKey`/`PropertyFromName` = identity;
//                       `_readOnlyKey` = capability).
// So a DependencyPropertyKey wraps a `const DependencyProperty*` (a projection
// of the property's numeric identity, reached through DependencyProperty), NOT
// a PropertyKey. Distinction preserved for source fidelity.
//
// Transient state (WPF comment): `_dp` may be null between construction and
// SetDependencyProperty (the `new DependencyPropertyKey(null)` placeholder the
// RegisterReadOnly path creates first, so `_readOnlyKey != null` marks the
// property read-only even if later initialization fails — "fail securely").
// A key with a null dp unlocks nothing (== WPF `NoAccess`).
// ===========================================================================

#include "vaml/core/export.h"

namespace vaml {

class DependencyProperty;
class PropertyMetadata;
struct OwnerID;

class VAML_CORE_EXPORT DependencyPropertyKey
{
public:
    // WPF `internal DependencyPropertyKey(DependencyProperty dp)` and the
    // placeholder `new DependencyPropertyKey(null)`. Public here because the
    // VAML registration surface (DependencyProperty::RegisterReadOnly) and unit
    // tests construct it directly (WPF `internal` == C++ `public` on the class is
    // the translation contract, matching the TextSchema :798 precedent).
    DependencyPropertyKey() noexcept = default;
    explicit DependencyPropertyKey(DependencyProperty* dp) noexcept : dp_(dp) {}

    // WPF `public DependencyProperty DependencyProperty { get; }` — the property
    // this key authorizes (null for a placeholder / NoAccess key). Returned as a
    // const projection; the key itself retains a MUTABLE pointer so its
    // OverrideMetadata can reach the non-const DependencyProperty method (WPF's
    // `_dp.OverrideMetadata(...)` is a mutable call).
    [[nodiscard]] const DependencyProperty* get_DependencyProperty() const noexcept { return dp_; }

    // WPF `public void OverrideMetadata(Type forType, PropertyMetadata typeMetadata)`:
    // forwards to the key-authorized DependencyProperty::OverrideMetadata. Throws
    // when this key is a null placeholder (WPF `if (_dp == null) throw new
    // InvalidOperationException();`).
    void OverrideMetadata(OwnerID forType, PropertyMetadata typeMetadata);

    // WPF `internal void SetDependencyProperty(DependencyProperty dp)` — the one
    // post-construction setter the RegisterReadOnly path uses to bind the key to
    // the just-registered property (a placeholder starts null). WPF asserts it is
    // only used to fill a null placeholder; VAML mirrors that contract in the
    // caller (single call, immediately after registration).
    void SetDependencyProperty(DependencyProperty* dp) noexcept { dp_ = dp; }

    // WPF `static readonly DependencyPropertyKey NoAccess` — a key that unlocks
    // nothing (null dp). Used where an API needs a key that must never authorize.
    static const DependencyPropertyKey NoAccess;

private:
    // The one field (WPF `private DependencyProperty _dp = null;`). NON-OWNING:
    // the DependencyProperty lives for the process lifetime in the global table
    // (DependencyProperty.cpp GlobalTable); this key never owns it. MUTABLE so the
    // key's OverrideMetadata reaches the non-const DependencyProperty method.
    DependencyProperty* dp_ = nullptr;
};

inline const DependencyPropertyKey DependencyPropertyKey::NoAccess{};

} // namespace vaml
