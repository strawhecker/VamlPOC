// S039 — DependencyProperty out-of-line definitions: the Register landing
// site + global companion table + the read path. This is the authored,
// resolved S036-re-scope global static registry surface (recorded NOT silent).
// S801 re-keys the companion GlobalTable + read path onto the COMPOSITE
// (name, owner) pair (WPF `FromNameKey(name, ownerType)` ground truth; S033/S039
// name-only drift resolved at its source).
//
// S146 (refactor gate): the pimpl (class Impl) is COLLAPSED — DependencyProperty
// holds its definitional data as plain by-value members. S1578_6 (D1b-6) reduced
// those members to NUMBERS ONLY (`PropertyMetadata metadata_` + `PropertyId id_`):
// the name string and the separate numeric owner member are DELETED (they are
// projections of `id_`; text exists only at the cold `describe()` edge). The
// companion GlobalTable below keeps the S143 content-keyed store, re-keyed onto
// the numeric id (S1574).

#include "vaml/core/DependencyProperty.h"

#include "vaml/core/DependencyObject.h"  // S810_2: InvalidPropertyValueException (DefaultValueInvalid)
#include "vaml/core/PropertyRegistry.h"
#include "vaml/core/PropertyCodec.h"
#include "vaml/core/detail/IdTable.h"   // S1574: the NUMERIC-id GlobalTable
#include "vaml/core/detail/NameTable.h" // S143 (B4): retained for the S801 unique-name bridge

#include <sstream>
#include <optional>
#include <string>
#include <utility>
#include <vector> // S803: owner-chain resolution (std::vector<owner> chain)

namespace vaml {

// S810_2 helper: render the offending default Value to a readable one-line
// diagnostic for InvalidPropertyValueException::value(). Mirrors the primitive
// rendering in DependencyObject.cpp (registration-time defaults are primitives
// in practice); anything else falls back to the tag name.
namespace {
std::string render_default_for_diagnostic(const Value& v)
{
    switch (v.type())
    {
        case ValueType::Bool:    return v.get<bool>() ? "true" : "false";
        case ValueType::Int32:   return std::to_string(v.get<std::int32_t>());
        case ValueType::Int64:   return std::to_string(v.get<std::int64_t>());
        case ValueType::Float:   { std::ostringstream os; os << v.get<float>(); return os.str(); }
        case ValueType::Double:  { std::ostringstream os; os << v.get<double>(); return os.str(); }
        case ValueType::String:  return "\"" + v.get<std::string>() + "\"";
        default:                 return "<" + std::to_string(static_cast<int>(v.type())) + ">";
    }
}
} // namespace

VAML_CORE_EXPORT
DependencyProperty::DependencyProperty(PropertyMetadata metadata, PropertyId id)
    : metadata_(std::move(metadata))
    , id_(id)
{
    // S1578_6 (D1b-6) — NUMBERS ONLY. The node stores the numeric identity and
    // nothing else: no name string, no separate owner member. `owner_type_id()`
    // is `id_.owner()` and the name axis is `id_.obj()`, so the one stored field
    // is the sole identity authority (no duplicate to drift). The caller
    // (Register) resolved `id_` from the PropertyKey — the single cold
    // `cold_of(name, owner)` step in the whole registration path.
}

VAML_CORE_EXPORT
DependencyProperty::DependencyProperty(DependencyProperty&&) noexcept = default;

VAML_CORE_EXPORT
DependencyProperty& DependencyProperty::operator=(DependencyProperty&&) noexcept = default;

VAML_CORE_EXPORT
DependencyProperty::~DependencyProperty() = default;

// The companion static table: PropertyId -> the full DependencyProperty
// definition. Lives for the process lifetime alongside PropertyRegistry::global().
// Function-local static => no static-init-order fiasco.
//
// S143 (B4) re-keyed this table off std::unordered_map onto the S141-pattern
// content-keyed probe store; S801 re-keyed that store onto the (name, owner)
// composite; **S1574 re-keys it onto the NUMERIC `PropertyId`** (detail::IdTable:
// a sorted-u32 binary search). The hot read path
// (`DependencyObject::resolve_global` -> effective-value resolution) therefore
// touches no string and materializes no key. The COLD string pair survives only
// in TryGet(name, owner), which routes through PropertyRegistry::global()'s
// content-keyed index to obtain the id — never a mint, never a scan here.
namespace {

struct GlobalTable
{
    vaml::detail::IdTable<std::unique_ptr<DependencyProperty>> byId;

    static GlobalTable& instance()
    {
        static GlobalTable table;
        return table;
    }

};

} // namespace

VAML_CORE_EXPORT
OwnerID DependencyProperty::owner_type_id() const noexcept
{
    // S1578_6: the OWNER axis IS the numeric identity — `id_.owner()`. No
    // separate stored member survives (single authority; nothing to drift).
    return id_.owner();
}

VAML_CORE_EXPORT
const DependencyProperty* DependencyProperty::FromId(PropertyId id) noexcept
{
    // S1578_5 (D1b-5) — THE object-model resolution entry: one binary search over
    // the id-sorted table. Numeric ids are the identity (S1574); a name never
    // reaches this path, so `FromId` is the whole of the object model's lookup
    // surface (there is no `FromName` — see the header's SCOPE PIN).
    std::unique_ptr<DependencyProperty>* found = GlobalTable::instance().byId.find(id);
    if (found == nullptr || *found == nullptr)
    {
        return nullptr;
    }
    return found->get();
}

VAML_CORE_EXPORT
const DependencyProperty& DependencyProperty::Get(PropertyId id)
{
    // S1582 C: numeric throwing accessor — the object model resolves by id only.
    const DependencyProperty* dp = FromId(id);
    if (dp == nullptr)
    {
        throw PropertyNotFound("DependencyProperty::Get: no property registered for this PropertyId");
    }
    return *dp;
}

VAML_CORE_EXPORT
DependencyProperty& DependencyProperty::Register(
    PropertyId id, ValueType type, PropertyMetadata metadata)
{
    if (type != metadata.boundType())
    {
        throw ValueTypeMismatch(
            "DependencyProperty::Register: key type does not match metadata's bound value type");
    }
    if (!metadata.validate(metadata.defaultValue()))
    {
        // S1582: no id->string conversion for identity; the dotted text is a
        // cold diagnostic projection only (never stored, never the registration key).
        const std::string dotted =
            codec::diagnostic_owner(id) + "." + codec::diagnostic_name(id);
        throw InvalidPropertyValueException(
            "DependencyProperty::Register: default value for property " + dotted +
                " failed its ValidateFunc at registration (DefaultValueInvalid)",
            dotted,
            render_default_for_diagnostic(metadata.defaultValue()));
    }

    PropertyRegistry& registry = PropertyRegistry::global();
    // S1582: build the key NUMERICALLY (id is the sole identity). The registry
    // projects the (name, owner) text from id_ when it populates its cold
    // FromName map — no string conversion happens here in the DP.
    PropertyKey key(id, type, id.owner(), metadata.flags());
    const PropertyId resolved = key.id();
    const OwnerID ownerId = key.owner_type_id();
    (void)registry.register_key(std::move(key));
    if (resolved.owner() != ownerId || resolved != id)
    {
        throw PropertyAlreadyRegistered(
            "DependencyProperty::Register(PropertyId): the id resolved by the (name, owner) cold "
            "seam differs from the supplied committed id (assignment defect)");
    }

    GlobalTable& table = GlobalTable::instance();
    auto node = std::unique_ptr<DependencyProperty>(
        new DependencyProperty(std::move(metadata), id));
    std::unique_ptr<DependencyProperty>* stored = table.byId.insert(id, std::move(node));
    if (stored == nullptr)
    {
        throw PropertyAlreadyRegistered(
            "DependencyProperty::Register: id collision on the companion table "
            "(duplicate (name, owner) pair or assigned-id defect)");
    }
    return **stored;
}

VAML_CORE_EXPORT
const DependencyProperty* DependencyProperty::TryGet(PropertyId id) noexcept
{
    // S1574 numeric read (S1578_5: forwarding alias of FromId).
    return DependencyProperty::FromId(id);
}

VAML_CORE_EXPORT
PropertyId DependencyProperty::property_id() const noexcept
{
    // S1574: the numeric identity, resolved ONCE at construction through the
    // cold seam (assigned by the manifest, or minted for an unregistered pair).
    return id_;
}

VAML_CORE_EXPORT
ObjectID DependencyProperty::name_id() const noexcept
{
    // S1578_6 (D1b-6): the NAME axis, numerically — the per-owner slot id
    // (`_name`'s replacement). The pre-S1578_6 `std::string name_` is GONE; a
    // name is recoverable only at the cold seam (`cold_name()` / `describe()`).
    return id_.obj();
}

VAML_CORE_EXPORT
const PropertyMetadata& DependencyProperty::metadata() const noexcept
{
    return metadata_;
}

VAML_CORE_EXPORT
PropertyFlags DependencyProperty::flags() const noexcept
{
    return metadata_.flags();
}

// ===========================================================================
// S1578_2 (D1b-2) — the WPF object model over NUMERIC owners.
// ===========================================================================

VAML_CORE_EXPORT
const PropertyMetadata& DependencyProperty::GetMetadata(OwnerID forType) const
{
    // (1) exact per-owner override; (2) numeric `parent_of` BaseType walk
    // (most-derived first); (3) this declarer's metadata_ (merge base / default).
    auto it = metadataMap_.find(forType);
    if (it != metadataMap_.end())
    {
        return it->second;
    }
    const std::uint16_t parent = parent_of(forType.value());
    if (parent != PARENT_OF_ROOT)
    {
        return GetMetadata(OwnerID{parent});
    }
    return metadata_;
}

VAML_CORE_EXPORT
void DependencyProperty::OverrideMetadata(OwnerID forType, PropertyMetadata metadata)
{
    // (1) TypeMetadataAlreadyInUse — the INCOMING metadata is already sealed
    //     (WPF SetupOverrideMetadata :453-456).
    if (metadata.is_sealed())
    {
        throw TypeMetadataAlreadyInUse(
            "DependencyProperty::OverrideMetadata: the supplied metadata is already sealed "
            "(TypeMetadataAlreadyInUse)");
    }
    // (2) TypeMustBeDependencyObjectDerived — `forType` must be a known numeric
    //     owner (never the sentinel / an unknown id). Every real owner derives
    //     from DependencyObject; the sentinel + unknown ids are the sole
    //     non-DO values (WPF :458-461).
    if (forType.value() == PARENT_OF_ROOT ||
        owner_name_of(forType) == std::string_view("<unknown-owner>"))
    {
        throw TypeMustBeDependencyObjectDerived(
            "DependencyProperty::OverrideMetadata: forType is not a DependencyObject-derived owner "
            "(TypeMustBeDependencyObjectDerived)");
    }
    // (3) DefaultValueInvalid — validate the default ONLY when the override
    //     actually supplies one (WPF runs ValidateMetadataDefaultValue only when
    //     IsDefaultValueModified; :466-471). A callback-only override inherits
    //     the base default and is not re-validated here.
    if (metadata.is_default_modified() && !metadata.validate(metadata.defaultValue()))
    {
        throw InvalidPropertyValueException(
            "DependencyProperty::OverrideMetadata: override default failed its ValidateFunc "
            "(DefaultValueInvalid)",
            codec::diagnostic_owner(id_) + "." + codec::diagnostic_name(id_),
            render_default_for_diagnostic(metadata.defaultValue()));
    }
    // (4) baseMetadata = GetMetadata(parent_of(forType)) — the numeric
    //     `dType.BaseType` lookup (WPF :476).
    const PropertyMetadata& baseMetadata = GetMetadata(OwnerID{parent_of(forType.value())});
    // (5) OverridingMetadataDoesNotMatchBaseMetadataType — bound value-type
    //     coherence (WPF metadata-class assignability :479-483; VAML has one
    //     metadata class, so the analogue is the bound ValueType).
    if (baseMetadata.boundType() != metadata.boundType())
    {
        throw OverridingMetadataDoesNotMatchBaseMetadataType(
            "DependencyProperty::OverrideMetadata: override metadata value type does not match the base "
            "metadata's (OverridingMetadataDoesNotMatchBaseMetadataType)");
    }
    // (6) ReadOnlyOverrideNotAllowed — a read-only property cannot be overridden
    //     through the keyless path (WPF ReadOnlyOverrideNotAllowed).
    if (has_flag(metadata_.flags(), PropertyFlags::ReadOnly))
    {
        throw ReadOnlyOverrideNotAllowed(
            "DependencyProperty::OverrideMetadata: read-only property cannot be overridden without a key "
            "(ReadOnlyOverrideNotAllowed)");
    }
    // (7) ProcessOverrideMetadata — store throw-if-present, then Merge + Seal
    //     (WPF :550). Merge/Seal mutate only the LOCAL metadata, so a throw
    //     leaves metadataMap_ UNCHANGED (atomic).
    if (metadataMap_.find(forType) != metadataMap_.end())
    {
        throw TypeMetadataAlreadyRegistered(
            "DependencyProperty::OverrideMetadata: metadata already registered for this owner "
            "(TypeMetadataAlreadyRegistered)");
    }
    metadata.Merge(baseMetadata);
    metadata.Seal();
    metadataMap_.try_emplace(forType, std::move(metadata));
}

VAML_CORE_EXPORT
DependencyProperty& DependencyProperty::AddOwner(OwnerID ownerType, PropertyMetadata metadata)
{
    // WPF order (DependencyProperty.cs:745-770): pair-precheck -> OverrideMetadata
    // -> register pair -> return *this. A rejected override leaves NO pair.
    //
    // S1578_6: the pair's NAME is recovered from the COLD seam (`cold_name()`)
    // because the object model no longer stores it — the alias key needs the
    // name, and registration is a cold path.
    const std::string name = codec::diagnostic_name(id_);
    if (PropertyRegistry::global().try_find(name, ownerType) != nullptr)
    {
        throw PropertyAlreadyRegistered(
            "DependencyProperty::AddOwner: (name, owner) pair already registered");
    }
    OverrideMetadata(ownerType, std::move(metadata));
    const PropertyMetadata& merged = GetMetadata(ownerType);
    // S1582: numeric PropertyKey — the DECLARER's id + THIS pair's owner (the
    // secondary). The name is not stored; the registry projects it cold.
    PropertyKey aliasKey(id_, merged.boundType(), ownerType, merged.flags());
    (void)PropertyRegistry::global().register_alias(std::move(aliasKey));
    return *this;
}

VAML_CORE_EXPORT
DependencyProperty& DependencyProperty::AddOwner(OwnerID ownerType)
{
    // WPF AddOwner(ownerType) forwards a null metadata (:730): register the pair
    // WITHOUT an override (GetMetadata(secondary) walks up to the declarer).
    // S1578_6: name via the cold seam (never stored).
    const std::string name = codec::diagnostic_name(id_);
    if (PropertyRegistry::global().try_find(name, ownerType) != nullptr)
    {
        throw PropertyAlreadyRegistered(
            "DependencyProperty::AddOwner: (name, owner) pair already registered");
    }
    PropertyKey aliasKey(id_, metadata_.boundType(), ownerType, metadata_.flags());
    (void)PropertyRegistry::global().register_alias(std::move(aliasKey));
    return *this;
}

} // namespace vaml
