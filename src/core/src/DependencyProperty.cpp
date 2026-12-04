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
DependencyProperty& DependencyProperty::RegisterCommon(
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

// ===========================================================================
// S1588c — the WPF DependencyProperty.cs register FAMILY, on the numeric axis.
// Every public overload funnels into RegisterCommon (the single registration
// authority); no second path, no second authority.
// ===========================================================================

VAML_CORE_EXPORT
Value DependencyProperty::AutoGenerateDefaultValue(ValueType type)
{
    // WPF AutoGenerateDefaultValue (DependencyProperty.cs:269-293): a value type
    // yields `Activator.CreateInstance(propertyType)` (its default value); a
    // reference type yields null. VAML correlates the metadata's bound type with
    // its default value's TAG, so the auto default must carry the CORRECT tag per
    // ValueType (not Value::Null, which is the Null tag only). A default-
    // constructed payload of the right tag == WPF's default-constructed value.
    switch (type)
    {
        case ValueType::Bool:         return Value::Bool(false);
        case ValueType::Int32:        return Value::Int32(0);
        case ValueType::Int64:        return Value::Int64(0);
        case ValueType::Float:        return Value::Float(0.0f);
        case ValueType::Double:       return Value::Double(0.0);
        case ValueType::String:       return Value::String(std::string{});
        case ValueType::Color:        return Value::Color(vaml::Color{});
        case ValueType::Thickness:    return Value::Thickness(vaml::Thickness{});
        case ValueType::GridLength:   return Value::GridLength(vaml::GridLength{});
        case ValueType::Matrix2D:     return Value::Matrix2D(vaml::Matrix2D{});
        case ValueType::Point:        return Value::Point(vaml::Point{});
        case ValueType::BrushId:      return Value::BrushId(0);
        case ValueType::UntypedPtr:   return Value::UntypedPtr(nullptr);
        case ValueType::Brush:        return Value::Brush(nullptr);
        case ValueType::Transform:    return Value::Transform(nullptr);
        case ValueType::Geometry:     return Value::Geometry(nullptr);
        case ValueType::ItemCollection: return Value::ItemCollection(nullptr);
        case ValueType::FlowDocument: return Value::FlowDocument(nullptr);
        case ValueType::Object:       return Value::Object(std::string{});
        case ValueType::Null:
        default:                      return Value::Null();
    }
}

VAML_CORE_EXPORT
PropertyMetadata DependencyProperty::AutoGeneratePropertyMetadata(ValueType type)
{
    // WPF AutoGeneratePropertyMetadata (DependencyProperty.cs:295-321): a fresh
    // metadata carrying the auto default. VAML passes no flags (the caller's
    // overload adds ReadOnly for the read-only variants).
    return PropertyMetadata::WithDefault(AutoGenerateDefaultValue(type), PropertyFlags::None);
}

VAML_CORE_EXPORT
DependencyProperty& DependencyProperty::Register(
    PropertyId id, ValueType type, PropertyMetadata metadata)
{
    // The 3-arg workhorse (DependencyProperty.cs:59) — forwards to RegisterCommon.
    return RegisterCommon(id, type, std::move(metadata));
}

VAML_CORE_EXPORT
DependencyProperty& DependencyProperty::Register(PropertyId id, ValueType type)
{
    // DependencyProperty.cs:30 — Register(name, propertyType, ownerType): no
    // metadata supplied, so RegisterCommon auto-generates one.
    return RegisterCommon(id, type, AutoGeneratePropertyMetadata(type));
}

VAML_CORE_EXPORT
DependencyProperty& DependencyProperty::Register(
    PropertyId id, ValueType type, PropertyMetadata metadata,
    PropertyMetadata::ValidateFunc validate)
{
    // DependencyProperty.cs:59 + the validateValueCallback arm: install the
    // validator into the metadata (VAML keeps validate on the metadata) then
    // RegisterCommon runs it against the default (default-invalid -> throw).
    return RegisterCommon(id, type, std::move(metadata).with_validate(std::move(validate)));
}

VAML_CORE_EXPORT
DependencyPropertyKey& DependencyProperty::RegisterReadOnly(
    PropertyId id, ValueType type, PropertyMetadata metadata)
{
    // DependencyProperty.cs:86-149. WPF creates the (null) key FIRST so the
    // property is marked read-only immediately ("fail securely"), then
    // RegisterCommon, then binds the key. VAML marks read-only by ORing the
    // ReadOnly flag into the stored metadata (RegisterCommon stores it) AND by
    // owning the key; RegisterCommon's duplicate-pair throw leaves no partial
    // state.
    PropertyMetadata ro = std::move(metadata).with_added_flags(PropertyFlags::ReadOnly);
    DependencyProperty& dp = RegisterCommon(id, type, std::move(ro));
    auto key = std::make_unique<DependencyPropertyKey>(&dp);
    dp.readOnlyKey_ = std::move(key);
    return *dp.readOnlyKey_;
}

VAML_CORE_EXPORT
DependencyPropertyKey& DependencyProperty::RegisterReadOnly(
    PropertyId id, ValueType type, PropertyMetadata metadata,
    PropertyMetadata::ValidateFunc validate)
{
    return RegisterReadOnly(id, type, std::move(metadata).with_validate(std::move(validate)));
}

VAML_CORE_EXPORT
DependencyPropertyKey& DependencyProperty::RegisterAttachedReadOnly(
    PropertyId id, ValueType type, PropertyMetadata metadata)
{
    // DependencyProperty.cs:154-198 — attach is a convention; folds to ReadOnly.
    return RegisterReadOnly(id, type, std::move(metadata));
}

VAML_CORE_EXPORT
DependencyPropertyKey& DependencyProperty::RegisterAttachedReadOnly(
    PropertyId id, ValueType type, PropertyMetadata metadata,
    PropertyMetadata::ValidateFunc validate)
{
    return RegisterReadOnly(id, type, std::move(metadata), std::move(validate));
}

VAML_CORE_EXPORT
DependencyProperty& DependencyProperty::RegisterAttached(PropertyId id, ValueType type)
{
    // DependencyProperty.cs:200 — attach == Register (folds to RegisterCommon).
    return Register(id, type);
}

VAML_CORE_EXPORT
DependencyProperty& DependencyProperty::RegisterAttached(
    PropertyId id, ValueType type, PropertyMetadata metadata)
{
    // DependencyProperty.cs:214 — attach == Register (metadata as the descriptor).
    return Register(id, type, std::move(metadata));
}

VAML_CORE_EXPORT
DependencyProperty& DependencyProperty::RegisterAttached(
    PropertyId id, ValueType type, PropertyMetadata metadata,
    PropertyMetadata::ValidateFunc validate)
{
    // DependencyProperty.cs:229.
    return Register(id, type, std::move(metadata), std::move(validate));
}

VAML_CORE_EXPORT
bool DependencyProperty::ReadOnly() const noexcept
{
    // WPF (_readOnlyKey != null) OR the VAML data-only ReadOnly flag.
    return readOnlyKey_ != nullptr || has_flag(metadata_.flags(), PropertyFlags::ReadOnly);
}

VAML_CORE_EXPORT
void DependencyProperty::VerifyReadOnlyKey(const DependencyPropertyKey& candidateKey) const
{
    // WPF (:990-999): the candidate must BE this property's owned key.
    if (readOnlyKey_.get() != &candidateKey)
    {
        throw ReadOnlyKeyNotAuthorized(
            "DependencyProperty::VerifyReadOnlyKey: the supplied key does not authorize this "
            "read-only property (ReadOnlyKeyNotAuthorized)");
    }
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
void DependencyProperty::OverrideMetadataCore(
    OwnerID forType, PropertyMetadata metadata, bool readOnlyAuthorized,
    const DependencyPropertyKey* key)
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
    // (6) Read-only gate. A read-only property (owned key OR ReadOnly flag)
    //     cannot be overridden through the keyless path: ReadOnlyOverrideNotAllowed
    //     (WPF :504-509). The KEYED path requires ReadOnly (:538-542), the key's
    //     DependencyProperty == this (:539-543, ReadOnlyKeyNotAuthorized), then
    //     VerifyReadOnlyKey (:151-156). S1588c.
    if (has_flag(metadata_.flags(), PropertyFlags::ReadOnly) || readOnlyKey_ != nullptr)
    {
        if (!readOnlyAuthorized)
        {
            throw ReadOnlyOverrideNotAllowed(
                "DependencyProperty::OverrideMetadata: read-only property cannot be overridden without a key "
                "(ReadOnlyOverrideNotAllowed)");
        }
        // keyed path: key must be non-null (caller contract), bind to THIS prop,
        // and be this property's owned key.
        if (key == nullptr || key->get_DependencyProperty() != this)
        {
            throw ReadOnlyKeyNotAuthorized(
                "DependencyProperty::OverrideMetadata(key): the key does not authorize this read-only "
                "property (ReadOnlyKeyNotAuthorized)");
        }
        VerifyReadOnlyKey(*key);
    }
    else if (readOnlyAuthorized)
    {
        // WPF :549-552 — the keyed overload on a non-read-only property.
        throw PropertyNotReadOnly(
            "DependencyProperty::OverrideMetadata(key): this property is not read-only (PropertyNotReadOnly)");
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
void DependencyProperty::OverrideMetadata(OwnerID forType, PropertyMetadata metadata)
{
    // Keyless path — a read-only target throws ReadOnlyOverrideNotAllowed.
    OverrideMetadataCore(forType, std::move(metadata), false, nullptr);
}

VAML_CORE_EXPORT
void DependencyProperty::OverrideMetadata(OwnerID forType, PropertyMetadata metadata,
                                          const DependencyPropertyKey& key)
{
    // Key-authorized path (WPF :520) — the key satisfies the read-only arm.
    OverrideMetadataCore(forType, std::move(metadata), true, &key);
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
