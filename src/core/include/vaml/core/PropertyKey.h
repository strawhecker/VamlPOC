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
//   - Keys are distinct (operator==) on all four fields, but the *pair*
//     (name, ownerTypeId) is the identity the store uniques on; ownerTypeId
//     stays as identity metadata inside the key, not a second dimension. This
//     gives S033 a crisp duplicate->throw contract.
//
// S1582 (S1582-4b) — NUMERIC-ONLY. The key stores NO text: one 4-byte
// `PropertyId` carries the identity, `ownerTypeId_` carries THIS key's owner
// (equal to `id_.owner()` for a declarer, distinct only for an AddOwner alias
// pair — exactly WPF's `FromNameKey(name, ownerType)` keying a shared
// `DependencyProperty`). The three string constructors, the string accessors
// (`owner_type_name()` / `ownerTypeId()`) and `describe()` are GONE: text is a
// COLD projection the codec (`codec::property_names` / `codec::diagnostic_*`)
// owns, so the identity type carries no owning string at all. One text source,
// one store, nothing to drift.

#include "vaml/core/PropertyFlags.h"
#include "vaml/core/PropertyId.h" // S1574: the numeric identity derived from the pair
#include "vaml/core/Value.h" // ValueType (property value type)

#include <string_view>

namespace vaml {

class VAML_CORE_EXPORT PropertyKey
{
public:
    // S1582 — THE ONE constructor. The numeric identity IS the key: `id` carries
    // the (declarer owner, slot) pair, `ownerTypeId` is THIS key's owner. No
    // string is taken, resolved or stored, so building a key is allocation-free
    // and cannot mint (the id is supplied, never derived here).
    //
    // Why the owner is a parameter rather than `id.owner()`: an AddOwner ALIAS
    // key carries the DECLARER's `id` while its owner is the SECONDARY type
    // (WPF keys `PropertyFromName` by `(name, secondaryOwner)` and points it at
    // the one declarer `DependencyProperty`). Deriving the owner from `id` would
    // erase that pair, which is the coexistence contract (S801/S804).
    PropertyKey(PropertyId id, ValueType type, OwnerID ownerTypeId, PropertyFlags flags);

    // --- Getters (immutable API) ---------------------------------------
    // S1582: the NAME is a COLD PROJECTION of the numeric identity `id_` (the
    // codec's decode of the manifest rows / the cold-seam arena), never a stored
    // field. Empty for an id no table or arena carries.
    [[nodiscard]] std::string_view name() const noexcept;
    [[nodiscard]] ValueType type() const noexcept { return type_; }

    // S1578_1 (D1b-1): the owner identity is NUMERIC. `owner_type_id()` is the
    // ONLY accessor — it projects THIS key's owner (`ownerTypeId_`, the
    // secondary/alias owner), NEVER the declarer (`id_`). The former string
    // projections are gone; a caller wanting text asks the codec
    // (`codec::owner_name(id)` / `codec::diagnostic_owner(id)`).
    [[nodiscard]] OwnerID owner_type_id() const noexcept { return ownerTypeId_; }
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

    // S1582 (S1582-4b): `describe()` is DELETED. It was an owning-string
    // diagnostic living on the IDENTITY type; the same text is composed from the
    // codec's cold edge (`codec::diagnostic_owner(id)` + `codec::diagnostic_name
    // (id)`) by the few call sites that print a property, so the identity type
    // owns no string and there is ONE text composition.

private:
    // S1582: NO stored name — the string is projected from `id_` on read.
    ValueType        type_;
    OwnerID          ownerTypeId_; // S1578_1: numeric owner identity (declaring class)
    PropertyFlags    flags_;
    PropertyId       id_;          // S1574: cold-seam numeric identity of (name, owner)
};

} // namespace vaml
