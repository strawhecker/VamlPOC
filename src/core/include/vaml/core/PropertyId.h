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
//   `cold_of(name, owner)`  — the build-time static `name <-> id` table,
//                             consulted at the REGISTRATION / PARSE seam. A hit
//                             yields the assigned id; a miss MINTS a fresh id in
//                             the open band [DYNAMIC_BASE, SENTINEL_OWNER)
//                             (process-stable, single-threaded, ADR-018: zero
//                             locks). This is a TABLE LOOKUP, not runtime
//                             hashing.
//   `find(name, owner)`     — hit or `kInvalid`. Never mints.
//   `diagnostic_name(id)` / `diagnostic_owner(id)` — the COLD `id -> info`
//                             table, for diagnostics only (unknown id yields a
//                             placeholder; never throws, never allocates on the
//                             hot path).
//
//   `runtime string -> id` is therefore STRUCTURALLY confined to the cold
//   seam: the hot store path (`DependencyObject::Store`) has no `string_view`
//   slot and no way to reach a name.
//
// S520 CONTRACT (binding, see vaml/core/generated/OwnerIds.h)
//   The dynamic-mint band base is re-derived per build from the committed
//   manifest, so an 11h owner that is added AS A MANIFEST PAIR pushes the band
//   above itself. A manifest-bypassing owner id at/above DYNAMIC_BASE fails the
//   static_asserts in OwnerIds.h — the overlap becomes a red build, not a
//   silent aliasing bug.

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
// must read as "no such DP" (DependencyProperty::TryGet / ResolveForElement),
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

    // --- the COLD seam (see the header comment) -------------------------
    // S1578_1 (D1b-1) -- the owner axis is NUMERIC (an OwnerID), never a string.
    // Resolve (name, ownerId) to its assigned id; MINT a process-stable SLOT in
    // the open band on a manifest miss (the OWNER is always known — never
    // minted). Cold: registration / parse only — NEVER the hot store path. Not
    // noexcept (a miss allocates).
    [[nodiscard]] static PropertyId cold_of(std::string_view name, OwnerID owner);

    // Table lookup only. Returns kInvalid when the pair is not in the build-time
    // table (never mints). noexcept.
    [[nodiscard]] static PropertyId find(std::string_view name, OwnerID owner) noexcept;

    // Cold diagnostics: the property's name / declaring-owner name. An unknown
    // or invalid id yields a stable placeholder (never throws).
    [[nodiscard]] static std::string diagnostic_name(PropertyId id);
    [[nodiscard]] static std::string diagnostic_owner(PropertyId id);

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
// S1577 (D1a, dep:S1577_0) — THE RUNTIME ALIAS SEAM.
//
// An ALIAS is a secondary-owner `(name, owner)` pair that resolves to a
// DECLARER's PropertyId (WPF AddOwner: the aliased pair shares the declarer's
// identity — one id, many pairs). The pair->id reverse lookup the cold seam
// reads (`mint_registry().ids_`) is pre-populated here so `cold_of(name,
// secondary)` returns the DECLARER's id instead of minting a second one.
//
// WHY `detail` (not a public PropertyId member): `bind_alias_id` is the SOLE
// writer and its ONLY caller is `PropertyRegistry::register_alias` (B4). The
// two *reads* (`alias_bind_conflicts` = the atomicity pre-check) and the write
// stay off the public surface.
//
// A1 CONTRACT (load-bearing): `cold_of` stays "manifest -> mint"; `mint`
// short-circuits on an existing `ids_` entry BEFORE allocating. So binding the
// pair here makes `cold_of(name, secondary)` return `id` and NEVER mint a
// second one — this precondition is why `bind` must write `ids_`.
//
// A2 CONTRACT: `bind` writes ONLY the reverse pair->id lookup — it pushes NO
// `DynInfo`. Diagnostics (`diagnostic_owner/name`) therefore keep resolving the
// DECLARER's owner/name (WPF `OwnerType == declarer`), never the secondary.
//
// AUTHORITY SPLIT: after S1579 the committed manifest carries `alias ->
// declarer`, so production `cold_of` resolves via the MANIFEST (no bind). These
// functions are the RUNTIME-ONLY fallback (tests / any pre-S1579 runtime path).
// ---------------------------------------------------------------------------
namespace detail {

// Returns true when binding `(name, owner) -> id` would CONFLICT with an
// existing, DIFFERENT id already bound/minted for the same pair (the
// adversarial `cold_of(name, secondary)`-before-`register_alias` state).
// noexcept; the atomicity pre-check the registry runs before mutating.
[[nodiscard]] bool alias_bind_conflicts(std::string_view name,
                                        OwnerID owner,
                                        PropertyId id) noexcept;

// Bind the reverse `(ownerId \0 name) -> id.raw()` lookup so `cold_of` returns
// `id`. Idempotent when the pair already maps to `id`; allocates NOTHING and
// pushes NO DynInfo (A2). Caller (register_alias) MUST have run
// `alias_bind_conflicts` first — a conflicting bind is a contract violation.
void bind_alias_id(std::string_view name, OwnerID owner, PropertyId id);

} // namespace detail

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
