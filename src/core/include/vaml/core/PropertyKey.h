#pragma once
// VAML PropertyKey — immutable identifier for a registered dependency
// property. S032 (dep:S031). Foundation for the DP property system.
//
// A PropertyKey is the canonical (name, type, owner-type id, flags) tuple from
// the roadmap. It is immutable once constructed; the registry (S032's
// PropertyRegistry, S033's full register/lookup suite) owns the mapping from
// property NAME to a key and enforces name uniqueness.
//
// Design choices (recorded for forward steps):
//   - owner-type id is a std::string type-name (e.g. "Button"). There is no
//     cheap portable runtime type_of in C++ that survives library boundaries;
//     a stable name is debuggable and satisfies S043 (attached properties,
//     where owner != the class the value is stored on). S033's constexpr-safe
//     static id layers on top of this without changing the fields.
//   - Keys are distinct (operator==) on all four fields, but the *registry*
//     uniques on NAME alone (WPF-style global uniqueness); ownerTypeId stays as
//     identity metadata inside the key, not a second registry dimension. This
//     gives S033 a crisp duplicate->throw contract.

#include "vaml/core/PropertyFlags.h"
#include "vaml/core/PropertyId.h" // S1574: the numeric identity derived from the pair
#include "vaml/core/Value.h" // ValueType (property value type)

#include <string>

namespace vaml {

class VAML_CORE_EXPORT PropertyKey
{
public:
    PropertyKey(std::string name, ValueType type, std::string ownerTypeId, PropertyFlags flags);

    // S1577 (D1a) — EXPLICIT-ID constructor: carries a caller-supplied numeric
    // identity (typically the DECLARER's id) instead of resolving one through
    // `cold_of`. This is the ALIAS-key path: a secondary-owner `(name, owner)`
    // pair whose `id()` is the declarer's — so building the alias key never
    // `cold_of`s the secondary pair (which would mint a second id). The four
    // identity fields still describe the alias pair (its own name + owner);
    // only `id_` is the shared declarer id. Registered via
    // `PropertyRegistry::register_alias`.
    PropertyKey(std::string name, ValueType type, std::string ownerTypeId, PropertyFlags flags,
                PropertyId id);

    // S1578_2 (D1b-2) — NUMERIC-OWNER explicit-id constructor. Same ALIAS-key
    // path as above, but the owner is already a resolved `OwnerID` (never
    // re-projected through `owner_id_of(name)`). This keeps the owner axis
    // DE-STRINGED end-to-end: `DependencyProperty::AddOwner(OwnerID, md)` builds
    // the secondary-owner alias key with the declarer's `id()` and the secondary
    // `OwnerID` directly. No `cold_of`, no string owner round-trip.
    PropertyKey(std::string name, ValueType type, OwnerID ownerTypeId, PropertyFlags flags,
                PropertyId id);

    // --- Getters (immutable API) ---------------------------------------
    [[nodiscard]] const std::string& name() const noexcept { return name_; }
    [[nodiscard]] ValueType type() const noexcept { return type_; }

    // S1578_1 (D1b-1): the owner identity is NUMERIC. `owner_type_id()` is the
    // canonical accessor (an `OwnerID`); `owner_type_name()` is the DIAGNOSTIC
    // name projection (via the generated owner table) — it projects THIS key's
    // owner (`ownerTypeId_`, the secondary/alias owner), NEVER the declarer
    // (`id_`). `ownerTypeId()` is retained as a string alias of the projection
    // for the diagnostics/error-message call sites.
    [[nodiscard]] OwnerID owner_type_id() const noexcept { return ownerTypeId_; }
    [[nodiscard]] std::string owner_type_name() const
    {
        return std::string(owner_name_of(ownerTypeId_));
    }
    [[nodiscard]] std::string ownerTypeId() const { return owner_type_name(); }
    [[nodiscard]] PropertyFlags flags() const noexcept { return flags_; }

    // S1574: the numeric identity of this key's (name, owner) pair, resolved
    // ONCE at construction through the cold seam (the build-time name<->id
    // table; a table miss mints a process-stable id). Every hot consumer
    // (the per-object store, the global table) keys on this, never on a string.
    [[nodiscard]] PropertyId id() const noexcept { return id_; }

    // --- Equality (all four fields) -------------------------------------
    [[nodiscard]] bool operator==(const PropertyKey& other) const noexcept;
    [[nodiscard]] bool operator!=(const PropertyKey& other) const noexcept
    {
        return !(*this == other);
    }

    // Human-readable "Name (Type, owner 'Owner') [+flags]" line for error
    // messages and diagnostics. Defined out-of-line in PropertyKey.cpp.
    [[nodiscard]] std::string describe() const;

private:
    std::string      name_;
    ValueType        type_;
    OwnerID          ownerTypeId_; // S1578_1: numeric owner identity (declaring class)
    PropertyFlags    flags_;
    PropertyId       id_;          // S1574: cold-seam numeric identity of (name, owner)
};

} // namespace vaml
