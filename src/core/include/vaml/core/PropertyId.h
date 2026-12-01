#pragma once
// VAML PropertyId — the NUMERIC, constexpr-safe, collision-free identity of a
// dependency property. S033 established the name-token; S800 made it the
// composite `(name, owner)` pair; **S1574 (dep:S1573_1) re-keys it onto the
// assigned numeric id** — the atomic landing the S1573 assignment proved.
//
// THE IDENTITY (unchanged contract, new representation)
//   A dependency property is identified by the composite `(name, ownerType)`
//   pair — WPF ground truth: `DependencyProperty.cs` keys on
//   `FromNameKey(name, ownerType)` and `FromName(string name, Type ownerType)`
//   requires BOTH. A same-name/different-owner pair is a DISTINCT property.
//
//   S1574 represents that pair as ONE 32-bit integer:
//
//       raw = (owner_id << 16) | slot16        == make(ObjectID, OwnerID)
//
//   - `OwnerID`   : the DECLARING TYPE's id — a dense manifest ordinal
//                   (`vaml::OwnerIDS`, product owners in [0, VAML_LIMIT),
//                   test owners at >= TEST_BLOCK).
//   - `ObjectID`  : the per-owner slot id — the property's ordinal within its
//                   declaring type (`<Owner>::Slot`).
//   Both are DISTINCT struct types (deliberately NOT `using` aliases of
//   `uint16_t`): a call that mixes them up does not compile.
//
//   Ids are ASSIGNED, never hashed: the S1573 tool proves the pair<->raw
//   bijection in-process (`sort | uniq -d`-empty), so there is no collision
//   class, no birthday risk, and no cross-TU nondeterminism.
//
// WHAT S1574 DELETES (the string API)
//   - `PropertyId::of(name, owner)`: GONE. A literal call site is now the
//     emitted constant (`::vaml::ids::FrameworkElement::Width`, or `::vaml::ids::Owner::Name`
//     where the identifier would shadow a type name).
//   - `.name()` / `.owner()` returning `string_view`: GONE — an id carries no
//     string. Property NAMING is NOT deleted; it moves to the COLD seam below.
//
// THE COLD SEAM (the ONLY place a property name meets an id)
//   `cold_of(name, owner)`  — the cold `name -> id` resolve, consulted at the
//                             REGISTRATION / PARSE seam. It is a THREE-STEP
//                             resolve, in this order:
//                               (1) the COMMITTED manifest pair (`alias_property_id`);
//                               (2) the RUNTIME registry (`PropertyRegistry::
//                                   try_find`) — WPF's `PropertyFromName` is
//                                   itself a runtime map (DependencyProperty.cs
//                                   :1169) that `Register`/`AddOwner` populate;
//                               (3) the COLD-SEAM ARENA (`mint_lookup_pair` /
//                                   `MintRow`), which ALLOCATES the next slot
//                                   for this owner the first time it sees the
//                                   pair and is IDEMPOTENT thereafter.
//                             Step (3) is this port's `GetUniqueGlobalIndex`
//                             (DependencyProperty.cs:1090-1110): WPF does NOT
//                             have compile-time property ids — it MINTS a
//                             monotonic counter in the DP constructor. Minting is
//                             therefore DELIBERATE and WPF-faithful, and it is
//                             bounded exactly as WPF bounds it: past 0xFFFF slots
//                             (`Flags.GlobalIndexMask`) the mint THROWS instead of
//                             wrapping (:1099-1108).
//   `find(name, owner)`     — the manifest + alias tables ONLY: hit or
//                             `kInvalid`. Never mints.
//   `diagnostic_name(id)` / `diagnostic_owner(id)` — the COLD `id -> info`
//                             decode (manifest row, else mint arena), for
//                             diagnostics only; a valid-but-undecodable id yields
//                             an explicit `<unmapped>` placeholder, never an
//                             empty segment.
//
//   `runtime string -> id` is therefore STRUCTURALLY confined to the cold
//   seam: the hot store path (`DependencyObject::Store`) has no `string_view`
//   slot and no way to reach a name.
//
// S520 CONTRACT (binding, see vaml/core/generated/OwnerIds.h)
//   The COMMITTED id space (owner ordinals, manifest slots) is fixed at compile
//   time and OWNER ids are never minted at runtime: a manifest-bypassing owner
//   id fails the static_asserts in OwnerIds.h — the overlap becomes a red build,
//   not a silent aliasing bug. Only the per-owner SLOT of a pair nobody
//   committed is allocated at run time, and only through the cold seam above,
//   in the reserved mint band (>= 0x4000) that the manifest never occupies.

#include "vaml/core/generated/OwnerIds.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace vaml {

// The DECLARING TYPE's id (the manifest owner ordinal). Distinct type — never
// `uint16_t`, never interchangeable with ObjectID.
struct OwnerID
{
    constexpr OwnerID() noexcept = default;
    explicit constexpr OwnerID(std::uint16_t id) noexcept : value_(id) {}

    [[nodiscard]] constexpr std::uint16_t value() const noexcept { return value_; }

    friend constexpr bool operator==(OwnerID a, OwnerID b) noexcept
    {
        return a.value_ == b.value_;
    }
    friend constexpr bool operator!=(OwnerID a, OwnerID b) noexcept
    {
        return a.value_ != b.value_;
    }
    // S1578_2 (D1b-2): numeric ordering over the dense owner ordinal — the map
    // key ordering the per-owner metadata store (`std::map<OwnerID, PropertyMetadata>`)
    // requires. Stable, total, compares the numeric id only (never a string).
    friend constexpr bool operator<(OwnerID a, OwnerID b) noexcept
    {
        return a.value_ < b.value_;
    }

private:
    std::uint16_t value_ = 0;
};

// S1578_0 (dep:S1577) -- the numeric owner-hierarchy walk, TYPED entrypoint.
// Returns the nearest REGISTERED-OWNER ancestor of `owner` (most-derived first),
// or `OwnerID{PARENT_OF_ROOT}` at the DependencyObject root. This is the numeric
// WPF `DependencyProperty.GetMetadata` `ownerType.BaseType` walk; the table
// (`PARENT_OF_ROOT`, `parent_of(std::uint16_t)`, the acyclic/termination
// static_asserts) lives in vaml/core/generated/OwnerIds.h, emitted from the
// manifest `base` column + the C++ class graph. Regenerated by S1579.
[[nodiscard]] constexpr OwnerID parent_of(OwnerID owner) noexcept
{
    return OwnerID{parent_of(owner.value())};
}

// ---------------------------------------------------------------------------
// S1578_1 (D1b-1) -- THE OWNER-AXIS BOUNDARY (string -> OwnerID).
//
// `owner_id_of` is the ONLY string->OwnerID entry, and it FAILS CLOSED: an
// unknown owner throws PropertyNotFound (never mints, never invents a second
// authority). It resolves through the emitted build-time owner map
// (vaml/core/generated/PropertyIdOwnerMap.inc); product AND test owners resolve
// via the single generated table. Reserved for the parse / registration boundary.
//
// `find_owner_id` is the NON-throwing companion used only where "not registered"
// must read as "no such DP" (codec::resolve_attribute / the test harness),
// preserving the existing nullptr-not-throw contract.
//
// `owner_name_of` is the ONLY OwnerID->name projection, for DIAGNOSTICS ONLY
// (PropertyKey::owner_type_name / error messages). It never participates in the
// cold identity path (cold_of compares integer owners directly).
// ---------------------------------------------------------------------------
[[nodiscard]] OwnerID owner_id_of(std::string_view owner);
[[nodiscard]] std::optional<OwnerID> find_owner_id(std::string_view owner) noexcept;
[[nodiscard]] std::string_view owner_name_of(OwnerID owner) noexcept;

// The per-owner SLOT id (the property's ordinal within its declaring type).
// Distinct type — never `uint16_t`, never interchangeable with OwnerID.
struct ObjectID
{
    constexpr ObjectID() noexcept = default;
    explicit constexpr ObjectID(std::uint16_t id) noexcept : value_(id) {}

    [[nodiscard]] constexpr std::uint16_t value() const noexcept { return value_; }

    friend constexpr bool operator==(ObjectID a, ObjectID b) noexcept
    {
        return a.value_ == b.value_;
    }
    friend constexpr bool operator!=(ObjectID a, ObjectID b) noexcept
    {
        return a.value_ != b.value_;
    }

private:
    std::uint16_t value_ = 0;
};

class PropertyId
{
public:
    // The "no property" token. Because the owner field is 16 bits and the
    // sentinel owner (0xFFFF) is never a live owner, `kInvalid` cannot collide
    // with any assigned pair (proven by the static_assert below).
    static constexpr std::uint32_t kInvalid = 0xFFFFFFFFu;

    constexpr PropertyId() noexcept : raw_(kInvalid) {}

    // THE ONLY composer. Composed from the two DISTINCT id types, so a
    // (name, owner) pair is impossible to form from two bare integers by
    // accident.
    [[nodiscard]] static constexpr PropertyId make(ObjectID object,
                                                  OwnerID owner) noexcept
    {
        return PropertyId((static_cast<std::uint32_t>(owner.value()) << 16)
                          | static_cast<std::uint32_t>(object.value()));
    }

    [[nodiscard]] constexpr std::uint32_t raw() const noexcept { return raw_; }
    [[nodiscard]] constexpr OwnerID owner() const noexcept
    {
        return OwnerID{static_cast<std::uint16_t>(raw_ >> 16)};
    }
    [[nodiscard]] constexpr ObjectID obj() const noexcept
    {
        return ObjectID{static_cast<std::uint16_t>(raw_ & 0xFFFFu)};
    }
    [[nodiscard]] constexpr bool valid() const noexcept { return raw_ != kInvalid; }

    friend constexpr bool operator==(PropertyId a, PropertyId b) noexcept
    {
        return a.raw_ == b.raw_;
    }
    friend constexpr bool operator!=(PropertyId a, PropertyId b) noexcept
    {
        return a.raw_ != b.raw_;
    }

private:
    explicit constexpr PropertyId(std::uint32_t raw) noexcept : raw_(raw) {}

    std::uint32_t raw_;
};

// The sentinel owner is unrepresentable as a live pair, so kInvalid is unique.
static_assert((PropertyId::kInvalid >> 16) == SENTINEL_OWNER,
              "PropertyId::kInvalid must be exactly the sentinel owner + slot 0xFFFF");
static_assert(PropertyId{}.raw() == PropertyId::kInvalid,
              "a default-constructed PropertyId is the invalid token");
static_assert(!PropertyId::make(ObjectID{0}, OwnerID{0}).valid() == false,
              "the (slot 0, owner 0) pair is live and therefore NOT kInvalid");

// ---------------------------------------------------------------------------
// S1577 (D1a) — THE RUNTIME ALIAS SEAM, and what S1579 DID TO IT.
//
// An ALIAS is a secondary-owner `(name, owner)` pair that resolves to a
// DECLARER's PropertyId (WPF AddOwner: the aliased pair shares the declarer's
// identity — one id, many pairs).
//
// S1577 shipped a `detail::bind_alias_id` / `detail::alias_bind_conflicts` pair
// that pre-populated a reverse `(ownerId \0 name) -> raw` map so
// a later `cold_of(name, secondary)` would short-circuit the alias lookup.
//
// S1579 (dep:S1578_6) DEMOLISHED that seam — it is a SECOND AUTHORITY over a
// decision the committed table already makes, i.e. a drift class:
//
//   * THE SOLE ALIAS AUTHORITY is the committed
//     `src/core/generated/property_id_addowner.tsv`, emitted into
//     `PropertyIdAliasTable.inc` and consulted through
//     `codec::alias_property_id` (src/core/src/PropertyCodec.cpp). The alias id
//     and the runtime AddOwner binding table come from the SAME assignment, so
//     they cannot disagree.
//   * A pair registered at RUNTIME through `AddOwner` resolves because the
//     `PropertyRegistry` already holds it: WPF's own
//     `PropertyFromName[(name, ownerType)] = this` map, whose `PropertyKey::id()`
//     IS the declarer's id. `cold_of` reads that map — no second store, no bind,
//     no slot minted, no `DynInfo` pushed (so diagnostics keep the DECLARER's
//     identity, WPF `OwnerType`/`Name`).
//
// There is therefore no `detail::bind_alias_id` and no public alias write path:
// the pair->id knowledge has exactly one home.
// ---------------------------------------------------------------------------

} // namespace vaml

// std::hash — IDENTITY on the assigned raw id (S1574): equal ids hash equal by
// construction (the id IS the identity), and there is no hash-collision class to
// reason about because the id is assigned, not hashed.
namespace std {
template <>
struct hash<vaml::PropertyId>
{
    [[nodiscard]] std::size_t operator()(const vaml::PropertyId& id) const noexcept
    {
        return static_cast<std::size_t>(id.raw());
    }
};
} // namespace std

// The canonical anchor constants (`vaml::ids::<Owner>::<Name>`) live beside this
// header and are pulled in LAST, so any consumer of `PropertyId` can name a
// property id — including from a BASE class header that must reference a
// DERIVED owner's constant (the accessor/owner split). The `#pragma once` in
// both files makes the include order irrelevant: whichever is entered first, the
// anchor is defined once, after `PropertyId` is complete.
#include "vaml/core/generated/PropertyConstants.h"
