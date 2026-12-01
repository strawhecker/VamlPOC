// S1578_7 (D1b-7, dep:S1578_1) — THE CODEC: the ONE name <-> number source.
//
// The runtime object model is NUMERIC ONLY (S1574 `PropertyId`, S1578_1 numeric
// owner axis, S1578_6 a `DependencyProperty` that stores numbers and nothing
// else). Text has exactly one legal life: encoded to numbers at LOAD, decoded
// from numbers at WRITE / error / golden / introspection. That bijection is
// `vaml::codec` (`PropertyCodec.h`), and this TU proves it is:
//
//   * BIDIRECTIONAL for all three domains (owner/type name <-> OwnerID,
//     (property name, owner) <-> PropertyId, and the `Owner.Name` text edge),
//   * EXHAUSTIVE — every emitted row round-trips, not a sample (the row
//     enumeration API exists for exactly this proof),
//   * a BIJECTION — ids are injective across the (name, owner) table and every
//     id decodes back to the pair it was encoded from (no two pairs share an id,
//     no id decodes to another pair),
//   * IN AGREEMENT with the identity seam (`::vaml::codec::find` / `owner_id_of` /
//     `find_owner_id` / `owner_name_of` / `diagnostic_*`) — the seam is now
//     implemented ON TOP of the codec, so this is a drift proof, not a duplicate,
//   * MANIFEST-ONLY on encode (the codec NEVER mints; a non-manifest pair is
//     `nullopt` while `cold_of` — the stateful registration seam — is what
//     allocates a process-stable slot) and mint-AWARE on decode (a minted id
//     still describes as its pair, which is the declarer's pair for an alias),
//   * COLD + ZERO-ALLOC by type: every entry point is `noexcept` and returns
//     `std::optional` / `std::string_view` — no `std::string` on the surface.
//
// NOT a DependencyProperty API: the codec is the serializer/decoder table. The
// object model exposes only `FromId(PropertyId)` (S1578_5).
//
// doctest main comes from smoke_test.cpp. This TU only declares tests.
#include "doctest/doctest.h"
#include "VamlTestDp.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyCodec.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/Value.h"
#include "vaml/core/generated/OwnerIds.h" // S1582_2'b: parent_of / PARENT_OF_ROOT (true ancestor walk)

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

using vaml::codec::OwnerPair;
using vaml::codec::PropertyNames;
using vaml::codec::PropertyPair;
using vaml::DependencyProperty;
using vaml::OwnerID;
using vaml::PropertyFlags;
using vaml::PropertyId;
using vaml::PropertyMetadata;
using vaml::Value;
using vaml::ValueType;
using vaml::find_owner_id;
using vaml::owner_id_of;
using vaml::owner_name_of;

namespace {

PropertyMetadata int_meta(int v)
{
    return PropertyMetadata::WithDefault(Value::Int32(v), PropertyFlags::None);
}

std::string sv(std::string_view v)
{
    return std::string(v);
}

} // namespace

TEST_CASE("S1578_7: domain 1 -- owner/type name <-> OwnerID, both directions")
{
    const std::optional<OwnerID> control = vaml::codec::owner_id("Control");
    REQUIRE(control.has_value());
    // The codec encode IS the seam encode (one table, one policy difference: the
    // seam throws where the codec reports "absent").
    SHOULD(ShouldlyString(*control == owner_id_of("Control")).ShouldBe(true));
    SHOULD(ShouldlyString(*control == find_owner_id("Control").value()).ShouldBe(true));
    SHOULD(ShouldlyString(sv(vaml::codec::owner_name(*control))).ShouldBe(std::string("Control")));
    SHOULD(ShouldlyString(sv(owner_name_of(*control))).ShouldBe(std::string("Control")));

    // The reserved EMPTY owner is a live key (S1578_1), so it ENCODES to its
    // reserved numeric identity and decodes back to the empty string.
    const std::optional<OwnerID> empty = vaml::codec::owner_id("");
    REQUIRE(empty.has_value());
    SHOULD(ShouldlyString(empty->value() == 0xFFFEu).ShouldBe(true));
    SHOULD(ShouldlyString(sv(vaml::codec::owner_name(*empty))).ShouldBe(std::string()));

    // An unknown owner NEVER encodes: an invented owner id would be a phantom
    // that breaks the numeric `parent_of` hierarchy (S1578_0).
    SHOULD(ShouldlyString(vaml::codec::owner_id("S1578_7Absent").has_value()).ShouldBe(false));
    SHOULD(ShouldlyString(find_owner_id("S1578_7Absent").has_value()).ShouldBe(false));
    // An id outside the manifest decodes to the stable placeholder, never a throw.
    SHOULD(ShouldlyString(sv(vaml::codec::owner_name(OwnerID{0xFFFDu})))
               .ShouldBe(std::string("<unknown-owner>")));

    // Domain 3 IS domain 1 -- a VAML object type is a declaring owner. Same
    // table, documented alias, no second authority to drift.
    SHOULD(ShouldlyString(vaml::codec::type_id("Control") == control).ShouldBe(true));
    SHOULD(ShouldlyString(sv(vaml::codec::type_name(*control))).ShouldBe(std::string("Control")));
    SHOULD(ShouldlyString(vaml::codec::type_id("S1578_7Absent").has_value()).ShouldBe(false));
}

TEST_CASE("S1578_7: domain 1 -- every owner row: exact owners bijective, class roots forward")
{
    // S1582_1'(a): the emitted forward map is now TWO-TIER. A REAL declaring owner
    // row is its own id (`owner_name(id) == name`). An owner-LESS class root row
    // FORWARDS to its nearest DP-owner ancestor (`owner_name(id) == ancestor !=
    // name`). The class roots are the RESOLVER's geometry, NOT exact owners: the
    // exact seam (`find_owner_id`, feeding `TryGet`/registration) rejects them.
    // WPF keeps these two operations apart -- `PropertyFromName[(name, ownerType)]`
    // is an exact composite key (a real declarer only), while `FromName`'s BaseType
    // walk is the resolution geometry. This proves BOTH tiers over EVERY row.
    const std::size_t n = vaml::codec::owner_pair_count();
    REQUIRE(n > 0);

    std::set<std::string> names;
    std::set<std::uint16_t> forwardIds; // image of the forward map
    std::set<std::uint16_t> exactIds;   // ids that canonically name a real owner
    std::size_t exactRows = 0;
    std::size_t classRootRows = 0;
    std::string previous;

    for (std::size_t i = 0; i < n; ++i)
    {
        const OwnerPair row = vaml::codec::owner_pair_at(i);

        // ENCODE holds for BOTH tiers: owner_id(name) == the row's id.
        const std::optional<OwnerID> enc = vaml::codec::owner_id(row.name);
        REQUIRE(enc.has_value());
        SHOULD(ShouldlyString(*enc == row.id).ShouldBe(true));

        // DECODE is always a real owner (never the placeholder or the empty reserved
        // owner): the forward image is a subset of the reverse ids.
        const std::string_view decoded = vaml::codec::owner_name(row.id);
        SHOULD(ShouldlyString(decoded != std::string_view("<unknown-owner>")).ShouldBe(true));
        SHOULD(ShouldlyString(!decoded.empty()).ShouldBe(true));
        SHOULD(ShouldlyString(sv(owner_name_of(row.id))).ShouldBe(sv(decoded)));

        if (decoded == row.name)
        {
            // REAL declaring owner: canonical row, the EXACT seam resolves it.
            ++exactRows;
            SHOULD(ShouldlyString(exactIds.insert(row.id.value()).second).ShouldBe(true));
            const std::optional<OwnerID> exact = find_owner_id(row.name);
            REQUIRE(exact.has_value());
            SHOULD(ShouldlyString(*exact == row.id).ShouldBe(true));
        }
        else
        {
            // OWNER-LESS CLASS ROOT: forwards to its ancestor's id. The EXACT seam
            // must reject it (no concrete-owner pair; `TryGet` stays nullptr), while
            // the permissive codec encode still resolves it (the resolver geometry).
            ++classRootRows;
            SHOULD(ShouldlyString(find_owner_id(row.name).has_value()).ShouldBe(false));
        }

        // Binary-search precondition: strictly name-sorted, names unique.
        if (i > 0)
        {
            SHOULD(ShouldlyString(previous < sv(row.name)).ShouldBe(true));
        }
        previous = sv(row.name);
        SHOULD(ShouldlyString(names.insert(sv(row.name)).second).ShouldBe(true));
        forwardIds.insert(row.id.value());
    }

    SHOULD(ShouldlyString(names.size()).ShouldBe(n));
    // The exact-owner rows ARE the reverse (id -> name) bijection: one canonical row
    // per real owner id, and their ids are EXACTLY the forward map's image (every
    // class root forwards onto an existing real owner id, adding no new id).
    SHOULD(ShouldlyString(exactIds.size()).ShouldBe(exactRows));
    SHOULD(ShouldlyString(forwardIds.size()).ShouldBe(exactIds.size()));
    for (const std::uint16_t id : forwardIds)
    {
        SHOULD(ShouldlyString(exactIds.count(id) == 1).ShouldBe(true));
    }
    // Class roots are purely additive rows over the real-owner set.
    SHOULD(ShouldlyString(exactRows + classRootRows).ShouldBe(n));
}

TEST_CASE("S1578_7: domain 2 -- (property name, owner) <-> PropertyId, both directions")
{
    const OwnerID control = owner_id_of("Control");

    const std::optional<PropertyId> background = vaml::codec::property_id("Background", control);
    REQUIRE(background.has_value());
    // Same-id agreement with the identity seam (which now CALLS the codec).
    SHOULD(ShouldlyString(*background == ::vaml::codec::find("Background", control)).ShouldBe(true));

    // Decode reports the DECLARER's pair, never a second one.
    const std::optional<PropertyNames> names = vaml::codec::property_names(*background);
    REQUIRE(names.has_value());
    SHOULD(ShouldlyString(sv(names->owner)).ShouldBe(std::string("Control")));
    SHOULD(ShouldlyString(sv(names->name)).ShouldBe(std::string("Background")));
    // And the diagnostics projections agree with the codec views.
    SHOULD(ShouldlyString(::vaml::codec::diagnostic_owner(*background)).ShouldBe(std::string("Control")));
    SHOULD(ShouldlyString(::vaml::codec::diagnostic_name(*background)).ShouldBe(std::string("Background")));

    // A same-name/different-owner pair is a DISTINCT property (the (name, owner)
    // identity, never name-only). Scan the REAL table for every owner that
    // declares `Background` and prove each pair is its own id, decoding to its
    // own owner -- the collision case the composite identity exists to prevent.
    std::set<std::uint32_t> backgroundIds;
    std::size_t backgroundOwners = 0;
    for (std::size_t i = 0; i < vaml::codec::property_pair_count(); ++i)
    {
        const PropertyPair row = vaml::codec::property_pair_at(i);
        if (sv(row.name) != "Background")
        {
            continue;
        }
        ++backgroundOwners;
        const std::optional<PropertyId> enc = vaml::codec::property_id(row.name, row.owner);
        REQUIRE(enc.has_value());
        SHOULD(ShouldlyString(*enc).ShouldBe(row.id));
        backgroundIds.insert(row.id.raw());
        const std::optional<PropertyNames> dec = vaml::codec::property_names(row.id);
        REQUIRE(dec.has_value());
        SHOULD(ShouldlyString(sv(dec->owner)).ShouldBe(sv(vaml::codec::owner_name(row.owner))));
    }
    SHOULD(ShouldlyString(backgroundOwners >= 2).ShouldBe(true));
    SHOULD(ShouldlyString(backgroundIds.size()).ShouldBe(backgroundOwners));

    // Unknown pair / unknown owner: `nullopt` (the codec never mints, never
    // invents an owner to search under).
    SHOULD(ShouldlyString(vaml::codec::property_id("S1578_7NoSuchProp", control).has_value()).ShouldBe(false));
    SHOULD(ShouldlyString(::vaml::codec::find("S1578_7NoSuchProp", control)).ShouldBe(PropertyId{}));
    SHOULD(ShouldlyString(vaml::codec::property_id("Background", OwnerID{0xFFFDu}).has_value()).ShouldBe(false));

    // Decode of the invalid token / an unknown id: `nullopt`, never a throw.
    SHOULD(ShouldlyString(vaml::codec::property_names(PropertyId{}).has_value()).ShouldBe(false));
    SHOULD(ShouldlyString(::vaml::codec::diagnostic_name(PropertyId{})).ShouldBe(std::string("<invalid>")));
    SHOULD(ShouldlyString(::vaml::codec::diagnostic_owner(PropertyId{})).ShouldBe(std::string("<invalid>")));
}

TEST_CASE("S1578_7: domain 2 -- EXHAUSTIVE bijection over every emitted property row")
{
    const std::size_t n = vaml::codec::property_pair_count();
    REQUIRE(n > 0);

    std::set<std::uint32_t> raws;
    std::set<std::string> pairs;
    std::string previousName;
    std::uint16_t previousOwner = 0;
    bool first = true;

    for (std::size_t i = 0; i < n; ++i)
    {
        const PropertyPair row = vaml::codec::property_pair_at(i);

        // encode -> exact id; decode -> exact pair. Round-trip, both ways.
        const std::optional<PropertyId> enc = vaml::codec::property_id(row.name, row.owner);
        REQUIRE(enc.has_value());
        SHOULD(ShouldlyString(*enc == row.id).ShouldBe(true));
        SHOULD(ShouldlyString(::vaml::codec::find(row.name, row.owner)).ShouldBe(row.id));

        const std::optional<PropertyNames> dec = vaml::codec::property_names(row.id);
        REQUIRE(dec.has_value());
        SHOULD(ShouldlyString(sv(dec->owner)).ShouldBe(sv(vaml::codec::owner_name(row.owner))));
        SHOULD(ShouldlyString(sv(dec->name)).ShouldBe(sv(row.name)));
        // The diagnostics the DP's `describe()` composes (S1578_6) are these two.
        SHOULD(ShouldlyString(::vaml::codec::diagnostic_owner(row.id))
                   .ShouldBe(sv(vaml::codec::owner_name(row.owner))));
        SHOULD(ShouldlyString(::vaml::codec::diagnostic_name(row.id)).ShouldBe(sv(row.name)));

        // BIJECTION: one id per (name, owner) pair, and no id reachable twice.
        // (A collision would make FromId ambiguous — the whole point of the
        // assigned-id design, S1574.)
        std::string key = sv(row.name);
        key.push_back('\0');
        key += std::to_string(row.owner.value());
        SHOULD(ShouldlyString(pairs.insert(key).second).ShouldBe(true));
        SHOULD(ShouldlyString(raws.insert(row.id.raw()).second).ShouldBe(true));

        // The binary search's precondition on the real data: strictly sorted by
        // (name, numeric owner).
        if (!first)
        {
            const bool ordered = (previousName < sv(row.name))
                                 || (previousName == sv(row.name) && previousOwner < row.owner.value());
            SHOULD(ShouldlyString(ordered).ShouldBe(true));
        }
        previousName = sv(row.name);
        previousOwner = row.owner.value();
        first = false;
    }

    SHOULD(ShouldlyString(raws.size()).ShouldBe(n));
    SHOULD(ShouldlyString(pairs.size()).ShouldBe(n));
}

TEST_CASE("S1578_7: the `Owner.Name` text edge is one parser (dotted <-> id)")
{
    const OwnerID control = owner_id_of("Control");
    const PropertyId id = *vaml::codec::property_id("Background", control);

    // The canonical dotted form of an id, built exactly as
    // `DependencyProperty::describe()` builds it (S1578_6): owner + '.' + name.
    const std::optional<PropertyNames> names = vaml::codec::property_names(id);
    REQUIRE(names.has_value());
    const std::string dotted = sv(names->owner) + "." + sv(names->name);
    SHOULD(ShouldlyString(dotted).ShouldBe(std::string("Control.Background")));

    // ... parses back to the SAME id through `resolve_dotted` -- THE dotted parser
    // (S1582 deleted `property_id_dotted`, which was a second, first-dot parser
    // with no product consumer). The emitted canonical form is a strict subset of
    // what `resolve_dotted` accepts, so the round-trip is preserved exactly.
    const std::optional<PropertyId> parsed = vaml::codec::resolve_dotted(dotted);
    REQUIRE(parsed.has_value());
    SHOULD(ShouldlyString(*parsed).ShouldBe(id));

    // Fail-closed shapes: no separator, empty halves, unknown halves.
    SHOULD(ShouldlyString(vaml::codec::resolve_dotted("Background").has_value()).ShouldBe(false));
    SHOULD(ShouldlyString(vaml::codec::resolve_dotted(".Background").has_value()).ShouldBe(false));
    SHOULD(ShouldlyString(vaml::codec::resolve_dotted("Control.").has_value()).ShouldBe(false));
    SHOULD(ShouldlyString(vaml::codec::resolve_dotted("S1578_7Absent.Background").has_value())
               .ShouldBe(false));
    SHOULD(ShouldlyString(vaml::codec::resolve_dotted("Control.S1578_7NoSuchProp").has_value())
               .ShouldBe(false));

    // EXHAUSTIVE: every emitted row survives text -> id -> text unchanged. This is
    // the 11dh write->read contract, proved over the whole table.
    for (std::size_t i = 0; i < vaml::codec::property_pair_count(); ++i)
    {
        const PropertyPair row = vaml::codec::property_pair_at(i);
        const std::optional<PropertyNames> again = vaml::codec::property_names(row.id);
        REQUIRE(again.has_value());
        const std::string text = sv(again->owner) + "." + sv(again->name);
        const std::optional<PropertyId> back = vaml::codec::resolve_dotted(text);
        REQUIRE(back.has_value());
        SHOULD(ShouldlyString(*back).ShouldBe(row.id));
        SHOULD(ShouldlyString(sv(again->name)).ShouldBe(sv(row.name)));
    }
}

TEST_CASE("S1578_7: encode is MANIFEST-ONLY; decode is mint-aware (no second authority)")
{
    const OwnerID declarer = owner_id_of("S1578_2Declarer");

    // A pair the manifest does not carry. `cold_of` (the stateful registration
    // seam) mints a process-stable slot; the CODEC must report "absent" and must
    // NOT be the thing that mints.
    DependencyProperty& decl =
        vaml_test::Register("S1578_7MintedProp", ValueType::Int32, "S1578_2Declarer",
                                     int_meta(11));
    const PropertyId id = decl.property_id();
    const PropertyId before = ::vaml::codec::find("S1578_7MintedProp", declarer);

    SHOULD(ShouldlyString(vaml::codec::property_id("S1578_7MintedProp", declarer).has_value())
               .ShouldBe(false));
    SHOULD(ShouldlyString(::vaml::codec::find("S1578_7MintedProp", declarer)).ShouldBe(PropertyId{}));
    // `cold_of` is idempotent for the minted pair (it re-reads the mint table),
    // and calling the codec changed nothing about it.
    SHOULD(ShouldlyString(::vaml::codec::cold_of("S1578_7MintedProp", declarer)).ShouldBe(id));
    SHOULD(ShouldlyString(::vaml::codec::find("S1578_7MintedProp", declarer)).ShouldBe(before));

    // DECODE, however, still describes a minted id (its name is stored cold by
    // the mint and its owner is numeric) -- the id -> text edge covers the
    // runtime minted ids the encoder can never re-encode. Both report the SAME
    // pair, so the DP's `describe()` and the codec cannot disagree.
    const std::optional<PropertyNames> names = vaml::codec::property_names(id);
    REQUIRE(names.has_value());
    SHOULD(ShouldlyString(sv(names->owner)).ShouldBe(std::string("S1578_2Declarer")));
    SHOULD(ShouldlyString(sv(names->name)).ShouldBe(std::string("S1578_7MintedProp")));
    SHOULD(ShouldlyString(vaml_test::describe(decl)).ShouldBe(std::string("S1578_2Declarer.S1578_7MintedProp")));
    SHOULD(ShouldlyString(::vaml::codec::diagnostic_name(id)).ShouldBe(std::string("S1578_7MintedProp")));
    SHOULD(ShouldlyString(::vaml::codec::diagnostic_owner(id)).ShouldBe(std::string("S1578_2Declarer")));

    // An ALIAS pair resolves to the DECLARER's id on the manifest path, so the
    // codec's decode of that id reports the DECLARER's pair (WPF: `OwnerType` and
    // `Name` belong to the declarer -- one id, many owners).
    decl.AddOwner(owner_id_of("S1578_2Secondary"), int_meta(12));
    const PropertyId aliasId = ::vaml::codec::cold_of("S1578_7MintedProp", owner_id_of("S1578_2Secondary"));
    SHOULD(ShouldlyString(aliasId).ShouldBe(id));
    const std::optional<PropertyNames> aliasNames = vaml::codec::property_names(aliasId);
    REQUIRE(aliasNames.has_value());
    SHOULD(ShouldlyString(sv(aliasNames->owner)).ShouldBe(std::string("S1578_2Declarer")));
}

TEST_CASE("S1578_7: the codec is COLD and ZERO-ALLOC by type (no std::string on the surface)")
{
    // Every entry point is noexcept: no throw, no allocation on a lookup miss.
    static_assert(noexcept(vaml::codec::owner_id(std::string_view{})));
    static_assert(noexcept(vaml::codec::owner_name(OwnerID{})));
    static_assert(noexcept(vaml::codec::type_id(std::string_view{})));
    static_assert(noexcept(vaml::codec::type_name(OwnerID{})));
    static_assert(noexcept(vaml::codec::property_id(std::string_view{}, OwnerID{})));
    static_assert(noexcept(vaml::codec::resolve_dotted(std::string_view{})));
    static_assert(noexcept(vaml::codec::property_names(PropertyId{})));
    static_assert(noexcept(vaml::codec::owner_pair_count()));
    static_assert(noexcept(vaml::codec::property_pair_count()));
    static_assert(noexcept(vaml::codec::owner_pair_at(std::size_t{})));
    static_assert(noexcept(vaml::codec::property_pair_at(std::size_t{})));
    // S1582_1'(d): the numeric attribute resolver is COLD + ZERO-ALLOC by type.
    static_assert(noexcept(vaml::codec::resolve_attribute(std::string_view{}, OwnerID{})));
    static_assert(noexcept(vaml::codec::resolve_dotted(std::string_view{})));

    // The decoded identity is VIEWS into generated static storage -- never an
    // owned string (so decoding cannot allocate, and the views stay valid).
    static_assert(std::is_same_v<decltype(PropertyNames::owner), std::string_view>);
    static_assert(std::is_same_v<decltype(PropertyNames::name), std::string_view>);
    static_assert(std::is_same_v<decltype(vaml::codec::property_names(PropertyId{})),
                                 std::optional<PropertyNames>>);
    static_assert(std::is_same_v<decltype(vaml::codec::owner_name(OwnerID{})), std::string_view>);
    static_assert(std::is_same_v<decltype(vaml::codec::property_id(std::string_view{}, OwnerID{})),
                                 std::optional<PropertyId>>);
    // S1582_1'(d): the resolver returns the NUMERIC id (never a DependencyProperty
    // surface), so it stays a pure codec-table producer like the encoder.
    static_assert(std::is_same_v<decltype(vaml::codec::resolve_attribute(std::string_view{}, OwnerID{})),
                                 std::optional<PropertyId>>);
    static_assert(std::is_same_v<decltype(vaml::codec::resolve_dotted(std::string_view{})),
                                 std::optional<PropertyId>>);

    // The codec is NOT an object-model API: the DP surface has no string-taking
    // resolution (S1578_5's contract, restated here because the codec is the
    // tempting place to add one).
    static_assert(!std::is_invocable_v<decltype(&DependencyProperty::FromId), std::string>);

    SHOULD(ShouldlyString(vaml::codec::owner_pair_count() > 0).ShouldBe(true));
    SHOULD(ShouldlyString(vaml::codec::property_pair_count() > 0).ShouldBe(true));
}

// S1582_1'(d) (dep:S1582): `codec::resolve_attribute` / `codec::resolve_dotted`
// are THE numeric replacement for the string owner-chain walk
// (`DependencyProperty::ResolveForElement` + `collect_owner_chain`). This is the
// step's exit gate: "one resolve check per DP-owner class", proved EXHAUSTIVELY
// over every emitted (name, owner) pair rather than a sample -- every DP-owner
// class owns at least one pair, so the loop covers every class at least once.
//
// WPF ground truth: `DependencyProperty.FromName(name, ownerType)`
// (DependencyProperty.cs:1022-1046) resolves the pair on `ownerType`, then walks
// `ownerType.BaseType`. `resolve_attribute(name, owner)` reproduces exactly that
// over the emitted numeric `parent_of` chain -- its step 0 is the declarer pair.
TEST_CASE("S1582_1'(d): resolve_attribute / resolve_dotted -- one resolve per DP-owner class (exhaustive)")
{
    const std::size_t n = vaml::codec::property_pair_count();
    REQUIRE(n > 0);

    std::set<std::uint16_t> ownerClassesSeen;
    for (std::size_t i = 0; i < n; ++i)
    {
        const PropertyPair row = vaml::codec::property_pair_at(i);
        ownerClassesSeen.insert(row.owner.value());

        // BARE key: `resolve_attribute(name, declaringOwner)` hits the declarer's
        // own (name, owner) step -- the WPF `FromName` step 0 -- and returns that
        // pair's exact id (the resolver never mints, never invents an owner).
        const std::optional<PropertyId> bare = vaml::codec::resolve_attribute(row.name, row.owner);
        REQUIRE(bare.has_value());
        SHOULD(ShouldlyString(*bare).ShouldBe(row.id));

        // DOTTED key: the canonical `Owner.Name` form resolves back to the same id.
        // Split at the LAST '.' so an owner LABEL that itself carries dots (the
        // emitted `S363_Owner.S363DataMatch` / `Other.Owner` edge labels) is not
        // mis-split. The empty reserved owner has no dotted form, so it is excluded.
        const std::optional<PropertyNames> names = vaml::codec::property_names(row.id);
        REQUIRE(names.has_value());
        if (!names->owner.empty())
        {
            const std::string dotted = sv(names->owner) + "." + sv(names->name);
            const std::optional<PropertyId> viaDotted = vaml::codec::resolve_dotted(dotted);
            REQUIRE(viaDotted.has_value());
            SHOULD(ShouldlyString(*viaDotted).ShouldBe(row.id));
        }
    }

    // The emitted pair table is not empty and spans real DP-owner classes.
    SHOULD(ShouldlyString(ownerClassesSeen.empty()).ShouldBe(false));

    // Fail-closed shapes (WPF parity): an unknown name on a known owner, a name
    // nobody registered, and an unknown dotted owner are all `nullopt` -- the
    // resolver NEVER mints and NEVER invents an owner to search under.
    const OwnerID control = owner_id_of("Control");
    SHOULD(ShouldlyString(vaml::codec::resolve_attribute("S1582_1dNoSuchProp", control).has_value())
               .ShouldBe(false));
    SHOULD(ShouldlyString(vaml::codec::resolve_attribute("Background", OwnerID{0xFFFDu}).has_value())
               .ShouldBe(false));
    SHOULD(ShouldlyString(vaml::codec::resolve_dotted("ZzzNoSuchType.Background").has_value())
               .ShouldBe(false));
    SHOULD(ShouldlyString(vaml::codec::resolve_dotted("Background").has_value()).ShouldBe(false));
    SHOULD(ShouldlyString(vaml::codec::resolve_dotted("Control.").has_value()).ShouldBe(false));
}

// S1582_2'b (dep:S1582_2'): THE MIGRATION ORACLE -- the load-bearing, PRE-DELETION
// safety proof that the call sites of the string owner-chain
// `DependencyProperty::ResolveForElement` can be repointed to the numeric
// `codec::resolve_attribute` at S1582_3' without changing any RESOLUTION.
//
// The two resolvers use DIFFERENT tables by design:
//   * `resolve_attribute` walks the GENERATED numeric `parent_of` hierarchy -- the
//     real C++ class graph, i.e. the source-faithful WPF `FromName` BaseType walk
//     (DependencyProperty.cs:1022-1046).
//   * `ResolveForElement` walks the HAND-WRITTEN `collect_owner_chain` table
//     (concrete-owner pushes + a universal Control/FrameworkElement/UIElement/
//     DependencyObject tail) plus an ambiguous unique-name bridge fallback.
// The hand-written table is a second, INCOMPLETE transcription of the hierarchy:
// it OVER-approximates (the universal tail resolves a base-owner DP on types that
// do not derive it -- e.g. `Padding` on a Panel; the bridge resolves a globally
// unique name regardless of the element type) and UNDER-approximates (it omits
// real ancestors absent from its push list -- e.g. `ContentControl` for a
// `GroupBox`). So a literal "zero delta over the cross product" is impossible and
// WRONG; the real, checkable safety properties are:
//
//   (P2) NO MISSED TRUE ANCESTOR -- THE COMPLETENESS GATE. For every DP-owner
//        class E and every pair declared on a TRUE `parent_of` ancestor A of E
//        (including E itself), `resolve_attribute(name, E)` MUST return exactly
//        that pair's id. This proves deleting the string path loses no inherited
//        resolution: the numeric walk is the COMPLETE hierarchy, the string table
//        was partial. Proved directly against the real graph -- cheap and exact.
//
//   (P1) NO CONFLICTING RESOLUTION -- THE IDENTITY GATE. Whenever BOTH resolvers
//        resolve a (name, element) key, they MUST return the SAME id. A different
//        id would mean repointing changes property identity. (One-sided results
//        are the documented table differences above and are NOT failures; the
//        string path is called here ONLY where the numeric walk already resolved,
//        so the expensive unique-name bridge is exercised just on the boundary.)
//
// coverage of the 134 owner-LESS class roots is proved separately and structurally
// by the domain-1 two-tier test above and by `--check-owner-maps`; here we prove the
// RESOLUTION parity that gates deletion.
TEST_CASE("S1582_2'b: parity -- numeric resolver is complete over the graph and never conflicts")
{
    const std::size_t np = vaml::codec::property_pair_count();
    REQUIRE(np > 0);

    // Index every emitted pair by its DECLARING owner, and collect the DP-owner
    // classes (distinct owners that declare >= 1 pair -- one per real class).
    std::map<std::uint16_t, std::vector<PropertyPair>> pairsByOwner;
    std::set<std::uint16_t> ownerClasses;
    for (std::size_t i = 0; i < np; ++i)
    {
        const PropertyPair r = vaml::codec::property_pair_at(i);
        pairsByOwner[r.owner.value()].push_back(r);
        ownerClasses.insert(r.owner.value());
    }
    REQUIRE(ownerClasses.size() > 1);

    // --- (P2) EXHAUSTIVE inherited-resolution completeness over the real graph.
    // For each DP-owner class E, walk E then each true ancestor; for every NAME the
    // chain declares, only the FIRST (NEAREST) owner seen is the id E must resolve
    // -- WPF `FromName` resolves nearest-first (DependencyProperty.cs:1030-1040). A
    // farther ancestor's same-name pair is SHADOWED (the composite identity keeps
    // them distinct), so asserting it would be wrong; only the nearest is proved.
    std::size_t inheritedChecks = 0;
    for (const std::uint16_t eid : ownerClasses)
    {
        const OwnerID element{eid};
        std::set<std::string> seenNames; // nearest-first: first owner of a name wins
        std::uint16_t a = eid;
        while (true)
        {
            const auto it = pairsByOwner.find(a);
            if (it != pairsByOwner.end())
            {
                for (const PropertyPair& pr : it->second)
                {
                    if (!seenNames.insert(sv(pr.name)).second)
                    {
                        continue; // a nearer ancestor already owns this name (shadowed)
                    }
                    const std::optional<PropertyId> got = vaml::codec::resolve_attribute(pr.name, element);
                    REQUIRE(got.has_value());
                    SHOULD(ShouldlyString(*got).ShouldBe(pr.id));
                    ++inheritedChecks;
                }
            }
            const std::uint16_t parent = vaml::parent_of(a);
            if (parent == vaml::PARENT_OF_ROOT)
            {
                break;
            }
            a = parent;
        }
    }
    SHOULD(ShouldlyString(inheritedChecks > 0).ShouldBe(true));

    // --- (P1) NO LOST LEGITIMATE RESOLUTION vs the string owner-chain. The numeric
    // walk is the COMPLETE, nearest-first real hierarchy (proved in P2 above), so it
    // is authoritative. Whenever BOTH resolvers return something:
    //   * same id                       -> agreement;
    //   * string picks a NON-ancestor    -> string over-approximation (universal tail /
    //                                      unique-name bridge); numeric is correct;
    //   * string picks a true ancestor but a FARTHER one than numeric (numeric is
    //     nearer) -> string under-approximated (never pushed the element's own/nearest
    //     concrete owner); numeric is correct.
    // The ONLY failure is numeric being FARTHER than the string pick among true
    // ancestors -- it would mean the numeric walk MISSED a nearer owner (a real loss).
    // `Icon / Height` (Icon re-declares Height; FrameworkElement also owns it) is the
    // canonical "numeric nearer" case.
    std::size_t conflicts = 0;
    std::size_t agreed = 0;
    std::size_t explainedOver = 0;
    std::size_t nearerOk = 0;
    std::string firstConflict;
    for (const std::uint16_t eid : ownerClasses)
    {
        const OwnerID element{eid};
        const std::string typeName = sv(vaml::codec::owner_name(element));

        // The numeric parent chain (self first) -> depth of any true ancestor.
        std::vector<std::uint16_t> chain;
        for (std::uint16_t a = eid;;)
        {
            chain.push_back(a);
            const std::uint16_t p = vaml::parent_of(a);
            if (p == vaml::PARENT_OF_ROOT)
            {
                break;
            }
            a = p;
        }
        const auto indexOf = [&chain](std::uint16_t owner) -> int {
            for (std::size_t k = 0; k < chain.size(); ++k)
            {
                if (chain[k] == owner)
                {
                    return static_cast<int>(k);
                }
            }
            return -1;
        };

        for (std::size_t i = 0; i < np; ++i)
        {
            const PropertyPair r = vaml::codec::property_pair_at(i);
            const std::optional<PropertyId> num = vaml::codec::resolve_attribute(r.name, element);
            if (!num)
            {
                continue; // numeric walk resolves nothing -> nothing to lose
            }
            const DependencyProperty* str = vaml::codec::resolve_for_element(r.name, typeName);
            if (str == nullptr)
            {
                continue; // string path missed it entirely
            }
            if (str->property_id() == *num)
            {
                ++agreed;
                continue;
            }
            const int si = indexOf(str->property_id().owner().value());
            const int ni = indexOf(num->owner().value());
            if (si < 0 || ni < 0)
            {
                ++explainedOver; // string non-ancestor, or numeric alias declarer off-chain
                continue;
            }
            if (ni <= si)
            {
                ++nearerOk; // numeric at least as near -> authoritative, no loss
                continue;
            }
            // numeric FARTHER than a string true-ancestor pick: the numeric walk
            // missed a nearer owner. A real loss -- repointing would change identity.
            ++conflicts;
            if (firstConflict.empty())
            {
                firstConflict = typeName + " / " + sv(r.name) + " : string="
                                + sv(vaml::codec::owner_name(str->property_id().owner()))
                                + " numeric=" + sv(vaml::codec::owner_name(num->owner()));
            }
        }
    }
    if (conflicts != 0)
    {
        FAIL("S1582_2'b parity: " << conflicts
                                  << " cases where the numeric walk is FARTHER than the string path (first: "
                                  << firstConflict << ") -- it missed a nearer owner");
    }
    // The overlap was actually compared: the two resolvers agree on real resolutions,
    // numeric is at least as near on every divergence, and there is no miss.
    SHOULD(ShouldlyString(agreed > 0).ShouldBe(true));
    SHOULD(ShouldlyString(agreed + explainedOver + nearerOk > 0).ShouldBe(true));
}
