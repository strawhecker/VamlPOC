#pragma once
// VAML PropertyAddOwnerBindings — S1579 (dep:S1578_6): the RUNTIME AddOwner
// binding table.
//
// ===========================================================================
// WHY THIS EXISTS
// ===========================================================================
// WPF's `DependencyProperty.AddOwner` (E:\GitRepos\wpf DependencyProperty.cs)
// has TWO overloads whose behaviour differs PER CALL SITE:
//
//   AddOwner(Type ownerType)                    :730-734
//       forwards a NULL propertyMetadata, so SetupOverrideMetadata's
//       `if (typeMetadata != null)` (:761) SKIPS the override; then
//       `PropertyFromName[key] = this` (:766-769) registers the pair.
//
//   AddOwner(Type ownerType, PropertyMetadata)  :742-772
//       pair-precheck (:754-757, `PropertyAlreadyRegistered`), then
//       `OverrideMetadata(ownerType, metadata)` (:761-764 — validation + Merge +
//       Seal), then the same pair registration.
//
// Both share ONE DependencyProperty and ONE global index
// (`GetUniqueGlobalIndex`, :1050-1064) — an alias adds NO id and NO slot.
//
// The codegen emits this table from `src/core/generated/property_id_addowner.tsv`
// through the SAME assignment that emits the ordered alias anchors, so the
// compile-time anchors and the runtime bindings cannot drift.
//
// WHAT THE TABLE CARRIES — AND WHAT IT CANNOT
//   * It carries the metadata PRESENCE bit per row (`MetadataPresence`), because
//     presence is a per-call fact (the two overloads above). A single global
//     switch could not express a mixed set.
//   * It CANNOT carry the metadata CONTENT: `PropertyMetadata` is MOVE-ONLY
//     (PropertyMetadata.h — the callbacks are std::function members) and is built
//     from C++ callbacks. The content therefore comes from an installed
//     `AddOwnerMetadataFactory`. The codegen owns PRESENCE, the code owns CONTENT.
//
// SKIP SET (strictly enumerated — everything else throws)
//   * `declarer_not_registered`: the declarer DP is not live yet (startup order
//     must never be load-bearing). Counted, never thrown.
//   * `already_aliased_identical`: the pair already resolves to the SAME
//     declarer id (an idempotent re-apply; no state change). Counted.
//   * anything else — notably a pair already registered to a DIFFERENT DP — is a
//     HARD ERROR, exactly as WPF :754-757.
//
// ZERO new locks (ADR-018): startup / registration is single-threaded by the same
// affinity contract every other registration surface obeys.

#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyMetadata.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace vaml {

// The WPF overload a row was authored from: `none` == AddOwner(ownerType)
// (:730-734, null metadata, NO OverrideMetadata) / `supplied` ==
// AddOwner(ownerType, metadata) (:742-772, :761 merge+seal).
enum class MetadataPresence : std::uint8_t
{
    none = 0,
    supplied = 1,
};

// ONE emitted binding: the DECLARER's identity (the pair whose id is shared), the
// SECONDARY owner that aliases it, and the metadata presence bit.
struct AddOwnerBinding
{
    OwnerID          declarer;
    ObjectID         slot;
    OwnerID          secondary;
    MetadataPresence metadata;

    // The DECLARER's numeric id — `PropertyId::make(slot, declarer)`. This is also
    // the alias pair's id (one id, many pairs).
    [[nodiscard]] constexpr PropertyId declarer_id() const noexcept
    {
        return PropertyId::make(slot, declarer);
    }
};

// The metadata CONTENT supplier. Returns `std::nullopt` when it has no metadata
// for this row; `std::optional<PropertyMetadata>` keeps the move-only contract
// (`PropertyMetadata` cannot be copied, so a `const PropertyMetadata*` provider
// could not hand one over).
using AddOwnerMetadataFactory = std::optional<PropertyMetadata> (*)(PropertyId declarer,
                                                                   OwnerID secondary);

// Install (or clear, with nullptr) the factory consulted for `supplied` rows.
// Returns the previous factory. Startup-only; zero locks.
AddOwnerMetadataFactory set_addowner_metadata_factory(AddOwnerMetadataFactory factory) noexcept;

// How one row was applied.
enum class ApplyOutcome : std::uint8_t
{
    applied = 0,
    declarer_not_registered = 1,
    already_aliased_identical = 2,
};

struct ApplyReport
{
    std::size_t applied = 0;
    std::size_t declarer_not_registered = 0;
    std::size_t already_aliased_identical = 0;

    [[nodiscard]] constexpr std::size_t total() const noexcept
    {
        return applied + declarer_not_registered + already_aliased_identical;
    }
};

// Apply ONE row (the shared engine behind both overloads below). Throws on a
// genuine collision (`PropertyAlreadyRegistered`, WPF :754-757) and on a metadata
// PRESENCE mismatch (never a silent downgrade).
ApplyOutcome apply_addowner_binding(const AddOwnerBinding& binding);

// Apply an explicit table (the test/replay entry point).
ApplyReport apply_addowner_bindings(std::span<const AddOwnerBinding> table);

// Apply the GENERATED table (`PropertyAddOwnerBindings.inc`).
ApplyReport apply_addowner_bindings();

// The generated table's row count (census; `--check` proves it equals the input
// row count, so a hand-edited inc is a red gate).
[[nodiscard]] std::size_t generated_add_owner_binding_count() noexcept;

// S1580_1.0 - the production AGGREGATOR. Registers every DECLARER the committed
// AddOwner table references (Panel.Background, StackPanel.Orientation,
// Popup.StaysOpen, Viewbox.Stretch/StretchDirection, WrapPanel.* - root->leaf),
// installs the production metadata CONTENT factory (Orientation => Horizontal +
// AffectsMeasure; Background secondaries => the declarer's own metadata), and
// applies the generated table EXACTLY ONCE (idempotent). Returns the first
// apply's report so callers/tests can assert `applied == row count`,
// `declarer_not_registered == 0`.
ApplyReport ensure_all_element_properties_registered();

} // namespace vaml
