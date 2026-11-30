// S032 + S143 (B3, dep:S140/S141) + S146 + S801 — PropertyRegistry out-of-line
// definitions. Maps the (NAME, OWNER) COMPOSITE key -> PropertyKey and enforces
// PAIR uniqueness (dedupe) — the S801 central re-key that resolves the S033/S039
// name-only contract drift at its source (WPF `FromNameKey(name, ownerType)`:
// strict pair identity; same-name/different-owner is DISTINCT, same-pair throws).
//
// S143 re-keyed the internal index OFF std::unordered_map and ONTO the
// S141-pattern content-keyed probe store (vaml::detail::NameTable). S801 re-keys
// that store's key from a single string to the (name, owner) composite. Lookup
// takes (std::string_view name, std::string_view owner) and materializes NO
// transient std::string. The registry OWNS its key storage (the NameTable's
// stable composite nodes, process lifetime for the global registry) and keys by
// CONTENT — never pointer. This is the S140 DECISION 1 resolution for the global
// dedupe master: a global / cross-thread table cannot hold thread-local intern
// views, so it stays content-keyed with self-owned stable storage. ADR-018: no
// lock added.
//
// S146 (refactor gate): the pimpl (class Impl + impl_) is COLLAPSED — the
// NameTable<PropertyKey, CompositeKey> member is now held BY VALUE in the
// registry (see PropertyRegistry.h).

#include "vaml/core/PropertyRegistry.h"

#include <string>
#include <utility>

namespace vaml {

VAML_CORE_EXPORT
PropertyRegistry::PropertyRegistry() = default;

VAML_CORE_EXPORT
PropertyRegistry::~PropertyRegistry() = default;

VAML_CORE_EXPORT
PropertyRegistry::PropertyRegistry(PropertyRegistry&&) noexcept = default;

VAML_CORE_EXPORT
PropertyRegistry& PropertyRegistry::operator=(PropertyRegistry&&) noexcept = default;

VAML_CORE_EXPORT
const PropertyKey& PropertyRegistry::register_key(PropertyKey key)
{
    // Capture name + owner up front for a clear error message AND because the
    // NameTable insert() would otherwise re-copy them from the key's live
    // buffers while `key` is simultaneously being MOVED as the value (the order
    // of argument evaluation is unspecified — the copy could see a moved-from
    // empty key). Copying first keeps the NameTable's owned composite key
    // correct. (S146: the NameTable is the BY-VALUE member; S801: composite;
    // S1578_1: the owner is a numeric OwnerID.)
    // S1582: the key stores NO text; `name()` is a COLD projection of the numeric
    // id (codec decode), so the store's owned composite key is materialized HERE
    // from that projection. The owner text in the diagnostic is the codec's cold
    // owner decode of THIS key's owner (`owner_type_id()`, the secondary for an
    // alias pair) — one text source, no stored string on the identity type.
    std::string ownerName(codec::owner_name(key.owner_type_id()));
    OwnerID     ownerId   = key.owner_type_id();
    std::string name(key.name());
    std::string original  = name;
    std::string origOwner = ownerName;

    const PropertyKey* stored = table_.insert(std::move(name), ownerId, std::move(key));
    if (stored == nullptr)
    {
        std::string msg = "property already registered: '" + original + "' owned by '" + origOwner + "'";
        throw PropertyAlreadyRegistered(msg.c_str());
    }
    // S1574: index the stored key by its numeric id (cold registration only).
    if (byId_.insert(stored->id(), stored) == nullptr)
    {
        // Two distinct (name, owner) pairs resolving to one numeric id would be
        // an assignment defect — the S1573 injectivity proof makes it
        // impossible, so surface it rather than silently keep the first.
        throw PropertyAlreadyRegistered(
            "property id collision: two (name, owner) pairs assigned one PropertyId");
    }
    return *stored;
}

VAML_CORE_EXPORT
const PropertyKey& PropertyRegistry::register_alias(PropertyKey key)
{
    // S1577 (D1a) — capture identity up front (before the key is moved into the
    // store, the S146 argument-evaluation discipline), and the shared id.
    std::string ownerName(codec::owner_name(key.owner_type_id()));
    OwnerID     ownerId   = key.owner_type_id();
    std::string name(key.name());
    std::string original  = name;
    std::string origOwner = ownerName;

    // --- PHASE 1: VALIDATE (no side effects) --------------------------------
    // (a) The pair must be absent from the (name, owner) store — re-registering
    //     an existing pair (alias or real) is a hard error, store unchanged.
    if (table_.find(name, ownerId) != nullptr)
    {
        std::string msg = "alias already registered: '" + original + "' owned by '" + origOwner + "'";
        throw PropertyAlreadyRegistered(msg.c_str());
    }
    // (b) S1579: the runtime mint-registry bind pre-check is GONE with the bind
    //     itself (`detail::bind_alias_id` demolished). The pair->id knowledge has
    //     ONE authority now: the committed AddOwner table, which `cold_of` reads
    //     through `codec::alias_property_id` BEFORE it ever consults this
    //     registry — so the adversarial "cold_of-before-register_alias" state can
    //     no longer mint a second id for an aliased pair.

    // --- PHASE 2: COMMIT (validated; cannot partially apply) ----------------
    const PropertyKey* stored = table_.insert(std::move(name), ownerId, std::move(key));
    if (stored == nullptr)
    {
        // Defensive (phase-1 (a) already ruled this out): keep store untouched.
        std::string msg = "alias already registered: '" + original + "' owned by '" + origOwner + "'";
        throw PropertyAlreadyRegistered(msg.c_str());
    }
    // A3 (S1577, unchanged by S1579): NO byId_ insert — the alias is
    // table_-only, which is what makes `TryGet(name, secondary)` bridge the
    // alias key's `id()` (the DECLARER's) to the declarer DP via FromId, while
    // `FromId(alias id)` still resolves the declarer itself.
    return *stored;
}

VAML_CORE_EXPORT
const PropertyKey* PropertyRegistry::try_find(std::string_view name,
                                              OwnerID owner) const noexcept
{
    return table_.find(name, owner);
}

VAML_CORE_EXPORT
const PropertyKey& PropertyRegistry::find(std::string_view name,
                                          OwnerID owner) const
{
    const PropertyKey* stored = table_.find(name, owner);
    if (stored == nullptr)
    {
        std::string msg = "property not found: '" + std::string(name) + "' owned by '" +
                          std::string(owner_name_of(owner)) + "'";
        throw PropertyNotFound(msg.c_str());
    }
    return *stored;
}

VAML_CORE_EXPORT
PropertyId PropertyRegistry::id_of(std::string_view name, OwnerID owner) const
{
    const PropertyKey* stored = table_.find(name, owner);
    if (stored == nullptr)
    {
        std::string msg = "property not found: '" + std::string(name) + "' owned by '" +
                          std::string(owner_name_of(owner)) + "'";
        throw PropertyNotFound(msg.c_str());
    }
    // S1574: the numeric id resolved ONCE at key construction (the cold seam) —
    // no string round-trip, no re-derivation.
    return stored->id();
}

VAML_CORE_EXPORT
PropertyId PropertyRegistry::try_id(std::string_view name, OwnerID owner) const noexcept
{
    const PropertyKey* stored = table_.find(name, owner);
    // Unregistered pair -> invalid id; caller distinguishes via
    // PropertyId::valid().
    return stored == nullptr ? PropertyId{} : stored->id();
}

VAML_CORE_EXPORT
const PropertyKey* PropertyRegistry::try_find(PropertyId id) const noexcept
{
    // S1574: the NUMERIC lookup over the registry's id index (registered by
    // register_key). Never materializes a string.
    const PropertyKey* const* slot = byId_.find(id);
    return (slot != nullptr) ? *slot : nullptr;
}

VAML_CORE_EXPORT
std::size_t PropertyRegistry::size() const noexcept
{
    return table_.size();
}

VAML_CORE_EXPORT
PropertyRegistry& PropertyRegistry::global() noexcept
{
    // Meyers singleton: function-local static is constructed on first use and
    // destroyed in reverse construction order at program exit. This is the
    // global (name, owner) -> key dedupe master consumed by
    // DependencyProperty::Register (S039). No static-init-order fiasco.
    static PropertyRegistry instance;
    return instance;
}

} // namespace vaml
