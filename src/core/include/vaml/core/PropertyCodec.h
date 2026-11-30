#pragma once

#include "vaml/core/PropertyId.h"

#include <cstddef>
#include <optional>
#include <string_view>

namespace vaml {
class DependencyProperty; // S1582: fwd decl for resolve_for_element
namespace codec {

// Cold value structs returned by the census / decode surface. Text fields point
// at generated static storage (immortal); never owned strings.
struct PropertyNames { std::string_view owner; std::string_view name; };
struct OwnerPair     { std::string_view name; OwnerID id; };
struct PropertyPair  { std::string_view name; OwnerID owner; PropertyId id; };
struct AliasPair     { std::string_view name; OwnerID secondary; PropertyId id; };

// S1582: WPF `DependencyProperty.FromName(name, ownerType)` (DependencyProperty.cs:959)
// -- the cold (name, ownerType) -> DP resolver relocated off the numeric-only
// DependencyProperty. Dotted `Owner.Name` -> resolve_dotted; bare -> resolve_attribute
// over the element type's real ancestry (XamlTypeMapper / PropertyPath / TemplateContent).
[[nodiscard]] const DependencyProperty* resolve_for_element(std::string_view name,
                                                           std::string_view elementTypeName) noexcept;


// --- domain 1: owner/type NAME <-> OwnerID ---------------------------------
// Encode an owner name. The EMPTY name is a live, reserved key ("no explicit
// owner", `OwnerID{0xFFFE}`) -- it encodes successfully, exactly as the seam
// does. An unknown name is `std::nullopt`: the codec NEVER invents an owner
// (an invented owner would be a phantom that breaks the numeric `parent_of`).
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

// S1582: cold name->id as a plain PropertyId. Resolution order (ONE authority per
// step, never a second table): (1) the committed manifest pair / committed
// AddOwner alias row; (2) the RUNTIME registry -- WPF's own
// `PropertyFromName`, populated by Register/AddOwner (DependencyProperty.cs:1169);
// (3) the cold-seam identity ALLOCATOR for a pair no table carries yet, which is
// exactly what WPF does in the DP constructor
// (`GetUniqueGlobalIndex`, DependencyProperty.cs:1050-1064). Process-stable and
// idempotent, so a test/app pair reads back the SAME id forever. Awaits only the
// name==ownerType pair, never an owner invent (an unknown owner is still
// `owner_id`'s `std::nullopt`, enforced by the caller).
[[nodiscard]] PropertyId cold_of(std::string_view name, OwnerID owner);

// S1582: the ALIAS-AWARE cold pair lookup -- WPF
// `PropertyFromName[(name, ownerType)]` (DependencyProperty.cs:975/:1169), where
// AddOwner inserts the SECONDARY `(name, ownerType)` key pointing at the
// DECLARER's DependencyProperty. ONE step only: no BaseType walk (that is
// `resolve_attribute`). `PropertyId{}` (invalid) when neither the manifest pair
// nor a committed alias row carries the pair. The cold home of the retired
// `PropertyId::find`.
[[nodiscard]] PropertyId find(std::string_view name, OwnerID owner) noexcept;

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

// Decode an id to the DECLARER's `(owner, name)` pair (committed manifest only).
// `std::nullopt` for `PropertyId{}` and for ids that are not in the manifest.
[[nodiscard]] std::optional<PropertyNames> property_names(PropertyId id) noexcept;

// --- S1582_1'(d) (dep:S1582) -- THE NUMERIC ATTRIBUTE RESOLVER -------------
//
// THE replacement for the string owner-chain walk (`DependencyProperty::
// ResolveForElement` + its hand-written `collect_owner_chain` /
// `push_concrete_owner` table), expressed over the emitted NUMERIC hierarchy
// (`parent_of`, vaml/core/generated/OwnerIds.h) instead of a second, per-type
// transcription of it.
//
// WPF ground truth: `DependencyProperty.FromName(string name, Type ownerType)`
// (E:\GitRepos\wpf ...\DependencyProperty.cs:1022-1046) looks the pair up on
// `ownerType` and then on `ownerType.BaseType`, walking up to DependencyObject.
// `parent_of` IS that walk (S1578_0), generated from the real C++ class graph —
// so the resolver carries no hand-maintained owner list to drift from the class
// hierarchy (Rule 3: one authority over "who derives from whom").
//
// `resolve_attribute(name, elementType)` — a BARE authored attribute key against
// an element type. The element type arrives already NUMERIC: `codec::owner_id`
// resolves every authored type label, including the 134 owner-LESS class roots,
// which now forward to their nearest DP-owner ancestor in the SAME emitted
// forward map (S1582_1'(a)) — no new owner id, no renumber. At each step of the
// chain the committed manifest pair AND the committed AddOwner alias table are
// tried (`alias_property_id`), so a secondary-owner pair resolves to its
// declarer's id exactly as WPF's `PropertyFromName[(name, ownerType)]` does.
// `std::nullopt` when no owner in the chain carries the name — WPF parity: an
// unknown owner type has no BaseType walk, and a name nobody registered is not a
// property. It NEVER mints and never invents an owner.
//
// `resolve_dotted(dotted)` — the AUTHORED `Owner.Name` key. Split at the LAST
// '.' (a property name is an identifier and never contains '.', while owner
// labels the text edge accepts — `S363_Owner.S363DataMatch`, `Other.Owner` — can,
// so the first '.' would mis-split them). The stated owner's own pair is tried
// first, then its base chain: exactly the WPF `FromName` walk, which is why
// `RadioButton.IsChecked` resolves the ToggleButton-DECLARED `IsChecked` instead
// of demanding a per-control duplicate (the honest base-owner registration).
//
// Relation to `property_id_dotted`: that symbol stays the pure TABLE encode of
// the EMITTED canonical form (`describe()`'s `Owner.Name`, single-identifier
// owner, first '.'), used by the writer/round-trip edge. `resolve_dotted` is the
// AUTHORED-text RESOLVER (chain-walking, last '.'). The emitted canonical form is
// a strict subset of what `resolve_dotted` accepts, so this is one resolution
// authority, not two competing parsers; retiring `property_id_dotted` (if no
// consumer wants the table-only restriction) belongs to the step that repoints
// its consumers, never to a silent edit here.
//
// Both are COLD and ZERO-ALLOC (constexpr sorted tables + binary search; no owned
// string, no lock, no mutable state, ADR-018) and both return the NUMERIC id: the
// object-model lookup remains `DependencyProperty::FromId` / `TryGet(PropertyId)`
// (the codec is NOT a DependencyProperty API — see the scope pin above).
[[nodiscard]] std::optional<PropertyId> resolve_attribute(std::string_view name,
                                                          OwnerID elementType) noexcept;

[[nodiscard]] std::optional<PropertyId> resolve_dotted(std::string_view dotted) noexcept;

// --- census (what the codec covers; used by gates + exhaustive tests) ------
[[nodiscard]] std::size_t owner_pair_count() noexcept;    // (owner-name -> OwnerID) rows
[[nodiscard]] std::size_t property_pair_count() noexcept; // (name, owner -> raw) rows

[[nodiscard]] OwnerPair owner_pair_at(std::size_t index) noexcept;       // sorted by name
[[nodiscard]] PropertyPair property_pair_at(std::size_t index) noexcept; // sorted by (name, owner)

[[nodiscard]] std::string diagnostic_owner(PropertyId id);
[[nodiscard]] std::string diagnostic_name(PropertyId id);
} // namespace codec
} // namespace vaml
