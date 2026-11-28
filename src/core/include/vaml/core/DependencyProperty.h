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
//   - DependencyProperty::Register(name, type, ownerTypeId, metadata) is the
//     landing site. It inserts a PropertyKey into PropertyRegistry::global()
//     keyed on (name, ownerTypeId); a same-pair re-register throws
//     PropertyAlreadyRegistered and stores nothing — the existing registration
//     is left unchanged. Keeps the FULL DependencyProperty (key + metadata,
//     i.e. flags + default) in a companion (name, owner)-keyed table. Returns a
//     const reference valid for the process lifetime.
//   - TryGet(name, owner) / Get(name, owner) look the DependencyProperty up by
//     its composite pair. They are the read path both the public API and
//     (internally) effective-value resolution use to obtain the canonical flags
//     + default.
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
#include "vaml/core/PropertyKey.h" // PropertyKey — the (name,type,owner,flags) tuple
#include "vaml/core/PropertyMetadata.h" // PropertyMetadata, ValueTypeMismatch, MetadataSealed
#include "vaml/core/detail/NameTable.h" // S146: promoted to public detail tree so the pimpl can collapse

#include <map>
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

class VAML_CORE_EXPORT DependencyProperty
{
public:
    // --- Registration landing site (S039) -------------------------------
    // Registers `name` globally (pair-unique via PropertyRegistry::global(); a
    // duplicate (name, ownerTypeId) PAIR throws PropertyAlreadyRegistered and
    // stores nothing — the existing registration is left unchanged, WPF-style;
    // a same-name/different-owner pair is a DISTINCT property). Type coherence
    // enforced: `type` must equal metadata.boundType() (else ValueTypeMismatch,
    // NO-LAZY guard). Stores the full (key, metadata) definition including
    // flags (Inherits) and the defaultValue.
    //
    // S1577 (D1a, delta C2): returns a NON-CONST reference to the stable
    // process-lifetime node (the S1578 object model mutates AddOwner/metadata on
    // it). A duplicate (name, owner) pair AND any id-collision on the companion
    // table are HARD ERRORS (throw, store unchanged) — there is NO keep-existing
    // path.
    [[nodiscard]] static DependencyProperty& Register(
        std::string_view name, ValueType type, std::string_view ownerTypeId,
        PropertyMetadata metadata);

    // --- Read path ------------------------------------------------------
    // Returns the global DependencyProperty for the (name, owner) PAIR, or
    // nullptr if not registered. Never throws.
    //
    // S1574: this is the COLD read path (registration / parse seam / tests).
    // The HOT path resolves by numeric id — see FromId / TryGet(PropertyId).
    //
    // S1578_5 (D1b-5) — SCOPE PIN: every STRING-taking resolution here
    // (`TryGet(name, owner)`, `Get(name, owner)`, `ResolveForElement(name, …)`)
    // is the COLD SEAM (registration / authoring-parse / diagnostics). The
    // OBJECT MODEL resolves NUMERICALLY via `FromId(PropertyId)`; there is
    // deliberately NO `FromName` on this type — WPF's `DependencyProperty`
    // carries the named resolution for legacy callers, but a four-library scan
    // (Microsoft.Xaml.Behaviors / MaterialDesignThemes / Input.Toolkit /
    // gong-wpf-dragdrop, ~1240 .cs files) found ZERO `DependencyProperty.FromName`
    // use, so VAML confines the name→id step to `PropertyId::cold_of` (the
    // codec/decoder seam, S1578_7) and exposes the numeric lookup instead. A
    // name therefore never reaches an identity decision through this API.
    [[nodiscard]] static const DependencyProperty* TryGet(std::string_view name,
                                                          std::string_view owner) noexcept;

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

    // Returns the global DependencyProperty for the (name, owner) PAIR, or
    // throws PropertyNotFound.
    [[nodiscard]] static const DependencyProperty& Get(std::string_view name,
                                                       std::string_view owner);

    // S803 — the COMPOSITE owner-chain resolver (the permanent replacement for
    // the S803-removed unique-name bridge). Resolves a property attribute key
    // against an element TYPE-NAME:
    //   * a BARE name walks that element's DECLARED OWNER-CHAIN (WPF's XAML
    //     type-inheritance DP resolution: a DP's owner is its declaring type, so
    //     `Padding` on a Button hits owner "Control", `Text` on a TextBlock hits
    //     owner "TextBlock"), calling TryGet(name, owner) at each level
    //     (most-derived first);
    //   * a DOTTED `Owner.Property` key is split on the last dot and resolved as
    //     TryGet(tail, owner) directly (the owner is stated — NO chain walk),
    //     exactly as the reader's authored `<Owner.Property>` form.
    // `elementTypeName` is the authored element's type-name (the concrete owner
    // root) and is unused for the dotted form. Shared by the S2 reader, the S7
    // compiler/validators, and the release VBamlReader (single authority for the
    // owner-chain table; see DependencyProperty.cpp). Returns nullptr when no
    // owner resolves the key. No bare-name global lookup survives; never
    // silently picks among ambiguous names.
    [[nodiscard]] static const DependencyProperty* ResolveForElement(
        std::string_view name, std::string_view elementTypeName) noexcept;

    // Returns the global DependencyProperty for the (name, owner) PAIR, or
    // throws PropertyNotFound.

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
    // A property NAME therefore never survives registration anywhere in the
    // object model: the `name -> number` bijection lives ONLY in the generated
    // cold tables (PropertyId::cold_of / find, the S1578_7 codec K-V) and the
    // generated enum, and text is produced ONLY at the explicit cold edge
    // (`describe()` / `diagnostic_*`) for the rare emitting paths — serializer,
    // golden, error message, introspection. WPF ground truth for the same
    // disposition: `DependencyProperty._name` is a `string` used for
    // `ToString()`/diagnostics, while identity is `FromNameKey(name, ownerType)`
    // — i.e. a name is never the lookup key of the object model. There is NO
    // string accessor on this type (`name()` does not exist — asserted by a
    // detection-idiom static_assert in the S1578_6 suite).
    [[nodiscard]] PropertyId property_id() const noexcept;            // S1574: the numeric identity (name+owner)
    [[nodiscard]] ObjectID name_id() const noexcept;                  // S1578_6: the numeric NAME (per-owner slot)
    [[nodiscard]] const PropertyMetadata& metadata() const noexcept;  // flags + default + callbacks
    [[nodiscard]] PropertyFlags flags() const noexcept;               // shorthand for metadata().flags()

    // S043: the DECLARING type's identity (the "owner" of the attached
    // property). For an attached dependency property the owner is the class
    // that defines the key (A); the value may be stored on any other object
    // (B) — owner != class. Exposes the DECLARING owner (WPF `_ownerType`,
    // DependencyProperty.cs:1137) as NUMERIC identity (`OwnerID`) via
    // owner_type_id() == `id_.owner()` (single authority — no stored duplicate),
    // and as a display string via owner_type_name() (a cold `owner_name_of`
    // projection — never a second authority).
    [[nodiscard]] OwnerID owner_type_id() const noexcept;
    [[nodiscard]] std::string owner_type_name() const;

    // S1578_6 (D1b-6) — THE EXPLICIT EDGE `id -> text` (the ONLY text-emitting
    // path on the object model). Returns the canonical dotted `Owner.Name` form
    // (e.g. "Control.Padding") through the COLD diagnostic seam
    // (`PropertyId::diagnostic_owner` + `diagnostic_name`), never from stored
    // text. Not noexcept and not on any hot path: it allocates, and it exists
    // for the serializer / golden / error / introspection edges only. WPF's
    // `ToString()`/`Name` accessor is the same .NET convenience at the same
    // edge — VAML produces it here and stores nothing.
    [[nodiscard]] std::string describe() const;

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

    // S1578_6: the COLD name recovery — `id -> name` through the generated
    // diagnostic table. PRIVATE and cold-only: the registration/alias seams
    // (Register / AddOwner) need the pair's name to build a PropertyKey, and
    // they ask the cold seam for it rather than storing it. A minted (dynamic)
    // id answers its minted name; a declarer id answers its manifest name.
    // Never called from a hot path.
    [[nodiscard]] std::string cold_name() const;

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
