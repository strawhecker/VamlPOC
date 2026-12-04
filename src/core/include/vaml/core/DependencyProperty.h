#pragma once
// VAML DependencyProperty — the global definitional authority for a dependency
// property: the (PropertyKey, PropertyMetadata) pair plus its registering
// landing site. S039 (dep:S038).
//
// S801 — the global identity is the COMPOSITE (name, owner) pair (WPF ground
// truth: DependencyProperty.cs `FromNameKey(name, ownerType)`). The companion
// GlobalTable is re-keyed from name-only onto the (name, ownerTypeId) pair, and
// Register/TryGet/Get take the owner explicitly. A same-name/different-owner
// pair registers as DISTINCT DependencyProperties (coexistence); a same-pair
// re-register throws PropertyAlreadyRegistered and stores nothing. NO owner-less
// (bare-name) DP lookup survives — the owner is always carried, exactly as WPF
// never resolves a bare name to a DP.
//
// Roles:
//   - DependencyProperty::Register(PropertyId, type, metadata) is the landing
//     site (S1582-8: the string overloads are DELETED). The caller holds the
//     COMMITTED numeric id (`::vaml::ids::<Owner>::<Name>`), so the composite
//     (name, ownerType) pair is already folded into the number; a same-id
//     re-register throws PropertyAlreadyRegistered and stores nothing — the
//     existing registration is left unchanged. Returns a const reference valid
//     for the process lifetime.
//   - FromId / TryGet(PropertyId) / Get(PropertyId) are the read path both the
//     public API and (internally) effective-value resolution use to obtain the
//     canonical flags + default. There is NO (name, owner) read path on this
//     type: (name, ownerType) -> id is the COLD seam's job
//     (`vaml/core/PropertyCodec.h`), exactly WPF's `PropertyFromName` cold key,
//     and the TEST HARNESS (`vaml_test::TryGet/Get`, test-only) is the only
//     other string face.
//   - The inheritance descriptor (registering flags + default) comes from THIS
//     type; the local value comes from the object's per-object store. S039's
//     resolution composes the two (see DependencyObject::GetEffectiveValue).
//
// S146 (refactor gate) — the pimpl is COLLAPSED: the definitional data is now
// plain by-value members. S1578_6 (D1b-6) reduced those members to NUMBERS ONLY
// — `PropertyMetadata metadata_` + `PropertyId id_`; the name string and the
// separate numeric owner member are DELETED (projections of `id_`). The
// companion GlobalTable (id -> unique_ptr<DependencyProperty>, in
// DependencyProperty.cpp) keeps the S143 content-keyed probe, re-keyed onto the
// numeric id (S1574). ADR-018: no lock added.

#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyCodec.h"
#include "vaml/core/PropertyKey.h" // PropertyKey — the (name,type,owner,flags) tuple
#include "vaml/core/PropertyMetadata.h" // PropertyMetadata, ValueTypeMismatch, MetadataSealed
#include "vaml/core/DependencyPropertyKey.h" // S1588c: the read-only authorization key
#include "vaml/core/detail/NameTable.h" // S146: promoted to public detail tree so the pimpl can collapse

#include <map>
#include <memory> // S1588c: std::unique_ptr<DependencyPropertyKey> (the owned read-only key)
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace vaml {

// S1578_2 (D1b-2) — the WPF OverrideMetadata/AddOwner validation exceptions,
// each mirroring a WPF SR message (DependencyProperty.cs SetupOverrideMetadata
// :444-490 + ProcessOverrideMetadata).

// The incoming metadata was already sealed (WPF `TypeMetadataAlreadyInUse`,
// DependencyProperty.cs:453-456). Distinct from MetadataSealed (Merge-time).
class VAML_CORE_EXPORT TypeMetadataAlreadyInUse : public std::invalid_argument
{
public:
    explicit TypeMetadataAlreadyInUse(const char* what) : std::invalid_argument(what) {}
};

// A metadata was already registered for this owner type (WPF
// `TypeMetadataAlreadyRegistered`, ProcessOverrideMetadata).
class VAML_CORE_EXPORT TypeMetadataAlreadyRegistered : public std::logic_error
{
public:
    explicit TypeMetadataAlreadyRegistered(const char* what) : std::logic_error(what) {}
};

// An override's metadata type is incompatible with the base metadata's (WPF
// `OverridingMetadataDoesNotMatchBaseMetadataType`, SetupOverrideMetadata:479-483).
// VAML analogue: the bound VALUE type (ValueType) must agree — VAML has a single
// metadata class, so the "metadata type" axis collapses to the bound value type.
class VAML_CORE_EXPORT OverridingMetadataDoesNotMatchBaseMetadataType : public std::invalid_argument
{
public:
    explicit OverridingMetadataDoesNotMatchBaseMetadataType(const char* what)
        : std::invalid_argument(what)
    {
    }
};

// `forType` is not a DependencyObject-derived owner (WPF
// `TypeMustBeDependencyObjectDerived`, SetupOverrideMetadata:458-461). VAML: the
// owner must be a known numeric owner (never the sentinel / an unknown id).
class VAML_CORE_EXPORT TypeMustBeDependencyObjectDerived : public std::invalid_argument
{
public:
    explicit TypeMustBeDependencyObjectDerived(const char* what) : std::invalid_argument(what) {}
};

// A read-only property's metadata cannot be overridden through the keyless
// `OverrideMetadata`/`AddOwner` path (WPF `ReadOnlyOverrideNotAllowed`).
class VAML_CORE_EXPORT ReadOnlyOverrideNotAllowed : public std::logic_error
{
public:
    explicit ReadOnlyOverrideNotAllowed(const char* what) : std::logic_error(what) {}
};

// S1588c — the supplied DependencyPropertyKey does not authorize THIS read-only
// property (WPF `ReadOnlyKeyNotAuthorized`, DependencyProperty.cs
// VerifyReadOnlyKey / the key.DependencyProperty != this arm of the keyed
// OverrideMetadata). `std::invalid_argument` matches WPF's ArgumentException.
class VAML_CORE_EXPORT ReadOnlyKeyNotAuthorized : public std::invalid_argument
{
public:
    explicit ReadOnlyKeyNotAuthorized(const char* what) : std::invalid_argument(what) {}
};

// S1588c — a keyed `OverrideMetadata` targeted a property that is NOT read-only
// (WPF `PropertyNotReadOnly`). The keyless overload must be used instead.
class VAML_CORE_EXPORT PropertyNotReadOnly : public std::logic_error
{
public:
    explicit PropertyNotReadOnly(const char* what) : std::logic_error(what) {}
};

class VAML_CORE_EXPORT DependencyProperty
{
public:
    // S1582_6 (D1b-6 numeric seam) — the NUMERIC 3-arg Register the migration
    // targets. The caller already holds the COMMITTED `PropertyId` (from the
    // generated `::vaml::ids::<Owner>::<Name>` constant), so no string owner is
    // taken. Name/owner are recovered from the id through the SAME cold seams
    // the 4-arg form uses (`::vaml::codec::diagnostic_name` + `owner_name_of`) and
    // it delegates to the 4-arg Register — one registration authority, no
    // parallel path: the pair resolves (manifest-first `cold_of`) to the SAME
    // committed id, so the declarer invariant / dedupe / validation are identical.
    [[nodiscard]] static DependencyProperty& Register(
        PropertyId id, ValueType type, PropertyMetadata metadata);

    // ===== S1588c — the WPF DependencyProperty.cs register FAMILY =====
    // 10 public overloads + the private RegisterCommon (DependencyProperty.cs
    // :30/:44/:59 Register x3, :86/:100 RegisterReadOnly x2, :200/:214/:229
    // RegisterAttached x3, :154/:164 RegisterAttachedReadOnly x2, :249
    // RegisterCommon). Translated onto the NUMERIC identity axis: `PropertyId`
    // folds the (name, ownerType) pair (`FromNameKey`); `ValueType` folds the
    // `System.Type` propertyType. Row count == source member count (10 public +
    // 1 private).
    //
    // WPF Register vs RegisterAttached: BOTH funnel into RegisterCommon (the
    // attach distinction — :200-215 RegisterAttached — is a naming CONVENTION on
    // the owner class, not a DP-level attribute; there is no "IsAttached" flag on
    // a WPF DependencyProperty). They differ ONLY in how a supplied metadata is
    // applied: Register's becomes an owner OVERRIDE (:59-77), RegisterAttached's
    // becomes the DEFAULT (:214-233). VAML has a SINGLE metadata descriptor per
    // DP (the declarer/default), so both fold onto RegisterCommon identically —
    // faithful to the collapse already recorded for DependencyProperty::Register
    // (the caller still names the same committed id either way; no second
    // authority).
    [[nodiscard]] static DependencyProperty& Register(PropertyId id, ValueType type);
    [[nodiscard]] static DependencyProperty& Register(
        PropertyId id, ValueType type, PropertyMetadata metadata,
        PropertyMetadata::ValidateFunc validate);

    // RegisterReadOnly (:86/:100) -> the read-only AUTHORIZATION KEY. Marks the
    // property ReadOnly (PropertyFlags::ReadOnly + the owned key) and returns the
    // key a caller stores to later authorize a Set. RegisterAttachedReadOnly
    // (:154/:164) forwards here (attach == convention, per the note above).
    [[nodiscard]] static DependencyPropertyKey& RegisterReadOnly(
        PropertyId id, ValueType type, PropertyMetadata metadata);
    [[nodiscard]] static DependencyPropertyKey& RegisterReadOnly(
        PropertyId id, ValueType type, PropertyMetadata metadata,
        PropertyMetadata::ValidateFunc validate);
    [[nodiscard]] static DependencyPropertyKey& RegisterAttachedReadOnly(
        PropertyId id, ValueType type, PropertyMetadata metadata);
    [[nodiscard]] static DependencyPropertyKey& RegisterAttachedReadOnly(
        PropertyId id, ValueType type, PropertyMetadata metadata,
        PropertyMetadata::ValidateFunc validate);

    // RegisterAttached (:200/:214/:229) -> forwards to Register (the collapse).
    [[nodiscard]] static DependencyProperty& RegisterAttached(PropertyId id, ValueType type);
    [[nodiscard]] static DependencyProperty& RegisterAttached(
        PropertyId id, ValueType type, PropertyMetadata metadata);
    [[nodiscard]] static DependencyProperty& RegisterAttached(
        PropertyId id, ValueType type, PropertyMetadata metadata,
        PropertyMetadata::ValidateFunc validate);

    // WPF `public bool ReadOnly { get { return (_readOnlyKey != null); } }`
    // (:966-972). VAML: true when THIS property carries an owned read-only key
    // OR its metadata declares ReadOnly (a data-only read-only property).
    [[nodiscard]] bool ReadOnly() const noexcept;

    // WPF `internal void VerifyReadOnlyKey(DependencyPropertyKey candidateKey)`
    // (:990-999): throws ReadOnlyKeyNotAuthorized unless `candidateKey` IS this
    // property's owned key (identity compare).
    void VerifyReadOnlyKey(const DependencyPropertyKey& candidateKey) const;


    // S1574: the NUMERIC read path — the global DependencyProperty for `id`, or
    // nullptr. A binary search over the id-keyed GlobalTable: no string_view, no
    // content fold, no transient key material. This is what
    // DependencyObject::resolve_global uses on every Get/Set.
    //
    // S1578_5 (D1b-5) — `FromId` is the CANONICAL spelling of this lookup (the
    // object-model resolution entry); `TryGet(PropertyId)` is kept as the
    // forwarding alias the existing hot-path call sites already use.
    [[nodiscard]] static const DependencyProperty* FromId(PropertyId id) noexcept;

    // S1574: the NUMERIC read path (alias of FromId — retained for the existing
    // hot-path callers). Identical body; never allocates, never touches a string.
    [[nodiscard]] static const DependencyProperty* TryGet(PropertyId id) noexcept;

    // S1582 C: the NUMERIC throwing accessor. The DP object model is numeric
    // (identity == PropertyId); a name is a COLD codec concern, never reaching
    // this path. Throws PropertyNotFound if `id` is unregistered. This is what
    // registration-time element accessors use (replacing Get(name, owner)).
    [[nodiscard]] static const DependencyProperty& Get(PropertyId id);

    // --- Immutable accessors (S1578_6: NUMBERS ONLY) --------------------
    //
    // S1578_6 (D1b-6) — THE DP STORES NUMBERS ONLY. The pre-S1578_6 members
    // `std::string name_` and `OwnerID ownerTypeId_` are GONE: the object model
    // holds exactly ONE identity field, the numeric `PropertyId id_`
    // (`(OwnerID << 16) | ObjectID`, S1574). Everything else is a projection of
    // it:
    //   - the NAME axis  -> `name_id()`  (the `ObjectID` per-owner slot),
    //   - the OWNER axis -> `owner_type_id()` (the `OwnerID` declarer),
    //   - the PAIR       -> `property_id()`.
    // A property NAME therefore never survives registration IN THE OBJECT MODEL:
    // the `name -> number` bijection lives in the RESOLUTION MAP, not on the DP —
    // BOTH the generated committed tables (::vaml::codec::cold_of / find) AND the
    // RUNTIME PropertyRegistry (name,owner)-keyed store, the WPF `PropertyFromName`
    // analogue that Register/AddOwner populate at runtime (incl. minted/test pairs
    // — see PropertyId.cpp cold_of's registry consult) — never a stored name field
    // on the DP. Text is produced ONLY at the explicit cold edge
    // (`describe()` / `diagnostic_*`) for the rare emitting paths — serializer,
    // golden, error message, introspection. WPF ground truth for the same
    // disposition: `DependencyProperty._name` is a `string` used for
    // `ToString()`/diagnostics, while identity is `FromNameKey(name, ownerType)`
    // — i.e. a name is never the lookup key of the object model. There is NO
    // string accessor on this type (`name()` does not exist — asserted by a
    // detection-idiom static_assert in the S1578_6 suite).
    [[nodiscard]] PropertyId property_id() const noexcept;            // S1574: the numeric identity (name+owner)
    [[nodiscard]] ObjectID name_id() const noexcept;                  // S1578_6: the numeric NAME (per-owner slot)
    [[nodiscard]] OwnerID owner_type_id() const noexcept;             // S1578_6: the numeric OWNER (declarer)
    [[nodiscard]] const PropertyMetadata& metadata() const noexcept;  // flags + default + callbacks
    [[nodiscard]] PropertyFlags flags() const noexcept;               // shorthand for metadata().flags()

    // --- S1578_2 (D1b-2): the WPF object model -------------------------
    // AddOwner(OwnerID, PropertyMetadata) — WPF DependencyProperty.AddOwner
    // (DependencyProperty.cs:745-770): register a SECONDARY owner of THIS
    // property that SHARES its numeric id (one id, many owners). Faithful order:
    //   (1) pair-precheck: an already-registered (name, ownerType) throws
    //       PropertyAlreadyRegistered BEFORE any metadata change (WPF :754-757);
    //   (2) OverrideMetadata(ownerType, metadata) — validation + Merge + Seal,
    //       may throw leaving NO pair registered (WPF :762);
    //   (3) register the alias pair via PropertyRegistry::register_alias — the
    //       secondary (name, ownerType) resolves to THIS declarer (A1/A3);
    //   (4) return *this (owner() stays the DECLARER — one id, many owners).
    DependencyProperty& AddOwner(OwnerID ownerType, PropertyMetadata metadata);

    // AddOwner(OwnerID) — WPF DependencyProperty.AddOwner(ownerType) (:730,
    // forwards a null metadata): register the secondary-owner alias WITHOUT a
    // metadata override (no Merge/Seal; GetMetadata(secondary) walks up to THIS
    // declarer's metadata). Returns *this.
    DependencyProperty& AddOwner(OwnerID ownerType);

    // OverrideMetadata(OwnerID, PropertyMetadata) — WPF DependencyProperty
    // .OverrideMetadata (DependencyProperty.cs:493): validate (sealed-incoming,
    // known-owner, default-if-modified, base-metadata type coherence, read-only)
    // then store+merge+seal into the per-owner map. Throws on any violation.
    void OverrideMetadata(OwnerID forType, PropertyMetadata metadata);

    // OverrideMetadata(OwnerID, PropertyMetadata, DependencyPropertyKey) — WPF
    // DependencyProperty.OverrideMetadata(forType, typeMetadata, key)
    // (DependencyProperty.cs:520-556): the KEY-AUTHORIZED path for a read-only
    // property. Requires ReadOnly (else PropertyNotReadOnly), checks
    // key.DependencyProperty == this (:539-543, ReadOnlyKeyNotAuthorized) then
    // VerifyReadOnlyKey, then ProcessOverrideMetadata. Same validations as the
    // keyless overload except the read-only arm is satisfied by the key.
    void OverrideMetadata(OwnerID forType, PropertyMetadata metadata,
                          const DependencyPropertyKey& key);

    // GetMetadata(OwnerID) — WPF DependencyProperty.GetMetadata (numeric
    // BaseType walk): the exact per-owner override if present, else the nearest
    // ANCESTOR owner's override (via `parent_of`), else THIS declarer's
    // metadata_ (the merge base / default metadata). Never throws.
    [[nodiscard]] const PropertyMetadata& GetMetadata(OwnerID forType) const;

    // Public destructor: the companion GlobalTable deletes its
    // unique_ptr<DependencyProperty> members at process exit, so the dtor must
    // be reachable from std::default_delete (S146).
    ~DependencyProperty();

private:
    // S1588c — RegisterCommon(DependencyProperty.cs:249): the single registration
    // authority every public Register* overload funnels into. Performs the
    // type/metadata coherence check, the default-value ValidateFunc check, the
    // registry dedupe (PropertyAlreadyRegistered on a duplicate pair), and the
    // GlobalTable insert; returns the process-lifetime DependencyProperty.
    static DependencyProperty& RegisterCommon(
        PropertyId id, ValueType type, PropertyMetadata defaultMetadata);

    // S1588c — the two WPF helpers RegisterCommon consults when no metadata is
    // supplied (DependencyProperty.cs AutoGenerateDefaultValue :269-293 /
    // AutoGeneratePropertyMetadata :295-321): a default-constructed value for
    // `type` (WPF `Activator.CreateInstance(propertyType)`), and a metadata
    // carrying it as its default. VAML correlates the value TYPE with the
    // metadata's bound type, so AutoGenerateDefaultValue returns a correctly-
    // TAGGED zero/null per ValueType (Value::Null() only for the Null tag).
    [[nodiscard]] static Value AutoGenerateDefaultValue(ValueType type);
    [[nodiscard]] static PropertyMetadata AutoGeneratePropertyMetadata(ValueType type);

    // S1588c — the shared core of the keyless/keyed OverrideMetadata overloads.
    // Runs the WPF SetupOverrideMetadata validations (sealed-incoming, known-
    // owner, default-if-modified coherence, base-metadata type coherence) and the
    // read-only arm. `readOnlyAuthorized` selects the keyed behavior: when false
    // a read-only target throws ReadOnlyOverrideNotAllowed (the keyless path);
    // when true `key` must match this property (VerifyReadOnlyKey). Steps 1-5 of
    // the WPF contract are identical in both overloads; only the read-only gate
    // differs.
    void OverrideMetadataCore(OwnerID forType, PropertyMetadata metadata,
                              bool readOnlyAuthorized, const DependencyPropertyKey* key);

    // S146: pimpl collapsed — the definitional data is plain by-value members.
    // S1578_6 (D1b-6) — NUMBERS ONLY: `metadata_` (the move-only PropertyMetadata
    // definition = flags + default + callbacks) and `id_` (the numeric identity)
    // are the ENTIRE stored state. The name string and the owner id members are
    // DELETED (they are projections: `name_id()` / `owner_type_id()`); nothing in
    // the object model retains a property NAME.
    PropertyMetadata   metadata_;
    PropertyId         id_; // S1574: the numeric identity (resolved once, cold seam)

    // S1578_2 (D1b-2): per-owner metadata overrides (WPF `_metadataMap`). Keyed
    // by the numeric `OwnerID` (never a string). The DECLARER's metadata is
    // `metadata_` (the merge base / default); AddOwner/OverrideMetadata add
    // secondary-owner entries here. OwnerID ordering (operator<) makes this a
    // keyed map; move-only because PropertyMetadata is move-only. Single-threaded
    // (ADR-018: ZERO new locks).
    std::map<OwnerID, PropertyMetadata> metadataMap_;

    // S1588c — the OWNED read-only authorization key (WPF `_readOnlyKey`).
    // nullptr for a normal (settable) DP. For a RegisterReadOnly/Register-
    // AttachedReadOnly property, this holds the one DependencyPropertyKey whose
    // GetDependencyProperty() == this; DependencyObject::Set verifies a caller-
    // supplied key against it (VerifyReadOnlyKey) before honoring a read-only
    // write. Owned here so the key lives for the process lifetime with the DP in
    // the GlobalTable; the caller stores a REFERENCE (see RegisterReadOnly).
    std::unique_ptr<DependencyPropertyKey> readOnlyKey_;

    // Built ONLY through the COLLAPSED ctor below (internal; Register()'s
    // GlobalTable stores DependencyProperty via unique_ptr). move-only (copy
    // deleted) because metadata_ is move-only.
    //
    // S1578_6: the ctor takes the ALREADY-RESOLVED numeric identity (the
    // registrar's `PropertyKey::id()`) — it stores NO name and NO separate owner,
    // so a single cold `cold_of` at registration is the only name<->number step.
    DependencyProperty(PropertyMetadata metadata, PropertyId id);
    DependencyProperty(DependencyProperty&&) noexcept;
    DependencyProperty& operator=(DependencyProperty&&) noexcept;
    DependencyProperty(const DependencyProperty&) = delete;
    DependencyProperty& operator=(const DependencyProperty&) = delete;
};

} // namespace vaml
