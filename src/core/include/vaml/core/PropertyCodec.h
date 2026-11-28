#pragma once
// VAML PropertyCodec -- S1578_7 (D1b-7, dep:S1578_1)
//
// ===========================================================================
// THE ONE NAME <-> NUMBER SOURCE.
// ===========================================================================
//
// The runtime object model is NUMERIC ONLY (S1574 `PropertyId`; S1578_1 numeric
// owner axis; S1578_6 a `DependencyProperty` that stores numbers and nothing
// else). Text therefore has exactly ONE legal life: it is *encoded* into numbers
// when a document is LOADED and *decoded* back out when a document is WRITTEN or
// an error/golden/introspection edge emits it. That bijection is this codec.
//
// WHAT THIS IS NOT (scope pin -- load-bearing):
//   * NOT a `DependencyProperty` API. There is no `FromName` on the object model
//     (`DependencyProperty::FromId(PropertyId)` is the only lookup; S1578_5).
//   * NOT an identity authority. The generated tables below are emitted from the
//     committed manifest by `tools/property_id_gen.py`; the manifest is the
//     single authority and the numbers are ASSIGNED, never hashed (S1574).
//   * NOT a hot-path facility. Every entry point is COLD and ZERO-ALLOC:
//     a `constexpr` sorted array + binary search, returning `std::optional` /
//     `std::string_view`. No owned string is ever constructed, no lock is taken
//     (ADR-018), nothing is cached mutable.
//
// THE THREE DOMAINS (both directions each):
//   1. owner/type NAME        <-> `OwnerID`   (`owner_id` / `owner_name`)
//   2. property NAME (+owner) <-> `PropertyId` (`property_id` / `property_names`)
//   3. object/type NAME       <-> `OwnerID`   (`type_id`  / `type_name`)
//
// PLUS the S1579 ALIAS domain inside domain 2: a SECONDARY owner's pair encodes
// to its DECLARER's id (`alias_property_id`), exactly as WPF `AddOwner` makes one
// DependencyProperty answer to many (name, ownerType) pairs.
//
// DOMAIN 3 IS DOMAIN 1 -- DELIBERATELY, AND NOT SILENTLY:
//   In the WPF model a property's declaring owner IS a CLR `Type`
//   (`DependencyProperty.cs`: `private Type _ownerType`, `:1137`; the identity
//   key is `FromNameKey(string name, Type ownerType)`, `:1043-1044`). VAML models
//   that `Type` as `OwnerID`, so the "object/type name -> ObjectID" surface in
//   the S1578_7 plan is the SAME table as the owner-name surface: a VAML object
//   type is a declaring owner, and its id is its `OwnerID`. Emitting a second,
//   parallel type table would be a SECOND AUTHORITY over the same names -- i.e.
//   a drift class. `type_id`/`type_name` are therefore thin, documented aliases
//   over the one emitted owner map, not a distinct lookup.
//   (`ObjectID` is NOT a type id in this codebase: it is the per-owner property
//   SLOT inside a `PropertyId` -- `(owner << 16) | slot`. The slot's textual
//   projection is the property NAME, which domain 2 owns.)
//
// WHAT THIS CODEC NEITHER KNOWS NOR MINTS:
//   * A pair the manifest does not carry returns `std::nullopt` / `PropertyId{}`.
//     It never mints. (Runtime slot minting -- `PropertyId::cold_of`, the
//     registration/parse seam -- is a DIFFERENT, stateful facility; the codec is
//     the pure build-time table.)
//   * An ALIAS pair (a secondary owner sharing a declarer's id, S1577/S1579)
//     resolves to the DECLARER's `PropertyId`, because that is what the table
//     carries. Decoding an id therefore reports the DECLARER's `owner`/`name`
//     pair -- WPF `OwnerType`/`Name` belong to the declarer (one id, many
//     pairs).
//
// CONSUMERS: the VBAML reader/writer (Sprint 11dh), the `describe()` text edge
// (S1578_6, via `PropertyId::diagnostic_*`), and the tests/gates. `PropertyId`'s
// own cold seam is implemented ON TOP of this codec -- one binary search per
// domain, one authority, no second implementation to drift.

#include "vaml/core/PropertyId.h"

#include <cstddef>
#include <optional>
#include <string_view>

namespace vaml {
namespace codec {

// A property's decoded text identity: the DECLARER's owner name + the property
// name. Both views point at generated static storage (immortal); the minted-name
// case points at the mint registry's stable storage. Never an owned string.
struct PropertyNames
{
    std::string_view owner;
    std::string_view name;

    friend constexpr bool operator==(const PropertyNames& a,
                                     const PropertyNames& b) noexcept
    {
        return a.owner == b.owner && a.name == b.name;
    }
};

// --- domain 1: owner/type NAME <-> OwnerID ---------------------------------
// Encode an owner name. The EMPTY name is a live, reserved key ("no explicit
// owner", `OwnerID{0xFFFE}`) -- it encodes successfully, exactly as the seam
// does. An unknown name is `std::nullopt`: the codec NEVER invents an owner
// (a minted owner is a phantom that breaks the numeric `parent_of` hierarchy).
[[nodiscard]] std::optional<OwnerID> owner_id(std::string_view owner) noexcept;

// Decode an owner id: the emitted name, "" for the reserved empty owner, and
// "<unknown-owner>" for an id that is not in the manifest (never throws).
[[nodiscard]] std::string_view owner_name(OwnerID owner) noexcept;

// --- domain 3: object/type NAME <-> OwnerID (the same one table) -----------
[[nodiscard]] std::optional<OwnerID> type_id(std::string_view type) noexcept;
[[nodiscard]] std::string_view type_name(OwnerID type) noexcept;

// --- domain 2: property NAME (+ owner) <-> PropertyId ----------------------
// Encode the WPF identity pair `(name, ownerType)`. Table lookup only: a pair
// the manifest does not carry is `std::nullopt` (never mints).
[[nodiscard]] std::optional<PropertyId> property_id(std::string_view name,
                                                    OwnerID owner) noexcept;

// --- S1579 (dep:S1578_6): the ALIAS domain --------------------------------
//
// WPF ground truth (DependencyProperty.cs): `AddOwner(Type, PropertyMetadata)`
// :742-772 registers a SECONDARY (name, ownerType) pair for the SAME
// DependencyProperty -- one id, many pairs -- and `FromNameKey(name, ownerType)`
// :1022-1046 keys on the composite pair, so the alias pair RESOLVES. An alias
// therefore gets NO second id and NO second slot (`GetUniqueGlobalIndex` runs
// once, :1050-1064).
//
// `alias_property_id` is the ONE encode for that shape: the COMMITTED manifest
// first (a declarer's own pair), then the committed AddOwner table (an alias
// pair), else `std::nullopt`. It NEVER mints -- the probe has no side effect, so
// `PropertyId::cold_of` can ask "is this pair known?" before deciding to mint.
//
// This is the SOLE alias authority: there is no runtime id-binding store
// (the S1577 `detail::bind_alias_id` seam is DEMOLISHED -- it would have been a
// second authority over a decision the committed table already makes).
//
// An alias id IS its declarer's id, so `property_names(alias id)` reports the
// DECLARER's (owner, name) -- WPF's `OwnerType`/`Name` belong to the declarer.
struct AliasPair
{
    std::string_view name;
    OwnerID          secondary; // the AddOwner'd (secondary) owner
    PropertyId       id;        // the DECLARER's id (one id, many pairs)
};

[[nodiscard]] std::optional<PropertyId> alias_property_id(std::string_view name,
                                                          OwnerID secondary) noexcept;

// Census + row enumeration of the alias table (the EXHAUSTIVE proof surface, the
// same discipline as `property_pair_at`). Zero alias rows is a legal zero-length
// table -- there is NO sentinel row, so the census stays exact.
[[nodiscard]] std::size_t alias_pair_count() noexcept;
[[nodiscard]] AliasPair alias_pair_at(std::size_t index) noexcept;

// Encode the canonical VAML dotted form `Owner.Name` -- the exact inverse of
// `PropertyNames` as emitted by `DependencyProperty::describe()` (S1578_6) and
// by the serializer. Both halves must resolve; a string without a '.' or with an
// unknown half is `std::nullopt`. (WPF itself has no dotted form -- this is the
// VAML text edge, and it is parsed here so the text edge has ONE parser.)
[[nodiscard]] std::optional<PropertyId> property_id_dotted(std::string_view dotted) noexcept;

// Decode an id to the DECLARER's `(owner, name)` pair (manifest, or the minted
// pair's numeric owner + stored name). `std::nullopt` for `PropertyId{}` and for
// ids that are neither manifest nor minted.
[[nodiscard]] std::optional<PropertyNames> property_names(PropertyId id) noexcept;

// --- census (what the codec covers; used by gates + exhaustive tests) ------
[[nodiscard]] std::size_t owner_pair_count() noexcept;    // (owner-name -> OwnerID) rows
[[nodiscard]] std::size_t property_pair_count() noexcept; // (name, owner -> raw) rows

// --- row enumeration (the EXHAUSTIVE proof surface) ------------------------
// `*_pair_count()` and `*_pair_at()` expose the emitted rows themselves, so a
// test or a gate can round-trip EVERY row instead of trusting a sample, and so
// the 11dh serializer can emit the table it decodes against. The views point at
// generated static storage (immortal). An out-of-range index is UB by contract —
// callers iterate `0 .. count()`.
struct OwnerPair
{
    std::string_view name;
    OwnerID          id;
};

struct PropertyPair
{
    std::string_view name;
    OwnerID          owner;
    PropertyId       id;
};

[[nodiscard]] OwnerPair owner_pair_at(std::size_t index) noexcept;       // sorted by name
[[nodiscard]] PropertyPair property_pair_at(std::size_t index) noexcept; // sorted by (name, owner)

} // namespace codec
} // namespace vaml
