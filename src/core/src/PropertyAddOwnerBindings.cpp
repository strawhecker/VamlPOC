// VAML PropertyAddOwnerBindings — S1579 (dep:S1578_6): the runtime AddOwner
// binding table implementation.
//
// WPF ground truth (E:\GitRepos\wpf DependencyProperty.cs):
//   * `AddOwner(Type)` :730-734  -> forwards null -> :761 override SKIPPED.
//   * `AddOwner(Type, PropertyMetadata)` :742-772 -> :754-757 pair-precheck throws
//     `PropertyAlreadyRegistered`; :761-764 `OverrideMetadata` (validation +
//     Merge + Seal); :766-769 register the pair.
//   * ONE DependencyProperty / ONE global index per DP (:1050-1064), so an alias
//     is a SECOND PAIR on the declarer's id — never a second id.
//
// The table is emitted by tools/property_id_gen.py from
// src/core/generated/property_id_addowner.tsv, from the SAME assignment that
// emitted the ordered alias anchors (`PropertyConstants.h`,
// `PropertyIdManifestCheck.inc`), so the compile-time anchors and the runtime
// bindings are one source.

#include "vaml/core/PropertyAddOwnerBindings.h"

#include "vaml/core/PropertyCodec.h"    // the ONE name<->number source (the pair's name)
#include "vaml/core/PropertyRegistry.h" // PropertyAlreadyRegistered / the runtime pair map

#include <array>
#include <stdexcept>
#include <string>
#include <utility>

namespace vaml {
namespace {

// The installed metadata CONTENT supplier (nullptr == none installed).
AddOwnerMetadataFactory& factory_slot() noexcept
{
    static AddOwnerMetadataFactory factory = nullptr;
    return factory;
}

// Emitted by `property_id_gen.py --emit`. A zero-row table is a legal
// zero-length `std::array` -- no sentinel row, so the census stays exact.
#include "vaml/core/generated/PropertyAddOwnerBindings.inc"

constexpr std::size_t kGeneratedCount = kGeneratedAddOwnerBindings.size();

} // namespace

AddOwnerMetadataFactory set_addowner_metadata_factory(AddOwnerMetadataFactory factory) noexcept
{
    AddOwnerMetadataFactory previous = factory_slot();
    factory_slot() = factory;
    return previous;
}

std::size_t generated_add_owner_binding_count() noexcept
{
    return kGeneratedCount;
}

ApplyOutcome apply_addowner_binding(const AddOwnerBinding& binding)
{
    const PropertyId declarerId = binding.declarer_id();

    // (1) The DECLARER must be live. Startup ordering must never be load-bearing,
    //     so a not-yet-registered declarer is COUNTED and skipped, never thrown:
    //     the pair simply stays unaliased until the declarer exists.
    //     (The node is process-lifetime and explicitly mutable — S1577 delta C2
    //     hands out a non-const reference for exactly this AddOwner/metadata
    //     mutation; `FromId` is the const view of the same node.)
    DependencyProperty* declarer =
        const_cast<DependencyProperty*>(DependencyProperty::FromId(declarerId));
    if (declarer == nullptr)
    {
        return ApplyOutcome::declarer_not_registered;
    }

    // (2) The pair's NAME — cold, zero-alloc (the emitted tables), because the DP
    //     stores numbers only (S1578_6).
    const std::optional<codec::PropertyNames> names = codec::property_names(declarerId);
    if (!names)
    {
        throw std::logic_error(
            "PropertyAddOwnerBindings: the declarer id has no textual identity (a "
            "binding row may only name an assigned manifest pair)");
    }

    // (3) IDEMPOTENCE / COLLISION. WPF's pair-precheck (:754-757) throws
    //     `PropertyAlreadyRegistered` when the pair exists; the ONLY benign
    //     repeat is a re-apply of a pair that already maps to THIS declarer
    //     (identical state), which is counted and skipped.
    const PropertyId existing = PropertyRegistry::global().try_id(names->name, binding.secondary);
    if (existing.valid())
    {
        if (existing == declarerId)
        {
            return ApplyOutcome::already_aliased_identical;
        }
        throw PropertyAlreadyRegistered(
            "PropertyAddOwnerBindings: the (name, ownerType) pair is already registered to a "
            "DIFFERENT property (WPF PropertyAlreadyRegistered, DependencyProperty.cs:754-757)");
    }

    // (4) Apply the FAITHFUL overload for this row's metadata PRESENCE. Presence
    //     is per row because WPF's two AddOwner overloads differ per call site; a
    //     global switch could not express a mixed set. A presence MISMATCH is a
    //     hard error (never a silent downgrade to the other overload).
    switch (binding.metadata)
    {
        case MetadataPresence::supplied:
        {
            const AddOwnerMetadataFactory factory = factory_slot();
            if (factory == nullptr)
            {
                throw std::logic_error(
                    "PropertyAddOwnerBindings: metadata PRESENCE mismatch — this row was "
                    "authored from AddOwner(ownerType, metadata) but no metadata factory is "
                    "installed (never silently downgrade to AddOwner(ownerType))");
            }
            std::optional<PropertyMetadata> metadata = factory(declarerId, binding.secondary);
            if (!metadata)
            {
                throw std::logic_error(
                    "PropertyAddOwnerBindings: metadata PRESENCE mismatch — this row was "
                    "authored from AddOwner(ownerType, metadata) but the factory supplied none");
            }
            declarer->AddOwner(binding.secondary, std::move(*metadata));
            break;
        }
        case MetadataPresence::none:
            // WPF :730-734 — the null-metadata overload. The factory is NEVER
            // consulted for a `none` row, so no override can be installed by
            // accident (proved behaviourally: GetMetadata(secondary) stays the
            // declarer's metadata).
            declarer->AddOwner(binding.secondary);
            break;
    }
    return ApplyOutcome::applied;
}

ApplyReport apply_addowner_bindings(std::span<const AddOwnerBinding> table)
{
    ApplyReport report;
    for (const AddOwnerBinding& binding : table)
    {
        switch (apply_addowner_binding(binding))
        {
            case ApplyOutcome::applied:
                ++report.applied;
                break;
            case ApplyOutcome::declarer_not_registered:
                ++report.declarer_not_registered;
                break;
            case ApplyOutcome::already_aliased_identical:
                ++report.already_aliased_identical;
                break;
        }
    }
    return report;
}

ApplyReport apply_addowner_bindings()
{
    return apply_addowner_bindings(
        std::span<const AddOwnerBinding>(kGeneratedAddOwnerBindings.data(),
                                         kGeneratedAddOwnerBindings.size()));
}

} // namespace vaml
