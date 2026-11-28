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
//   * IN AGREEMENT with the identity seam (`PropertyId::find` / `owner_id_of` /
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

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyCodec.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/Value.h"

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>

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

TEST_CASE("S1578_7: domain 1 -- EXHAUSTIVE round-trip over every emitted owner row")
{
    const std::size_t n = vaml::codec::owner_pair_count();
    REQUIRE(n > 0);

    std::set<std::string> names;
    std::set<std::uint16_t> ids;
    std::string previous;

    for (std::size_t i = 0; i < n; ++i)
    {
        const OwnerPair row = vaml::codec::owner_pair_at(i);

        // encode(name) == the row's id, and decode(id) == the row's name.
        const std::optional<OwnerID> enc = vaml::codec::owner_id(row.name);
        REQUIRE(enc.has_value());
        SHOULD(ShouldlyString(*enc == row.id).ShouldBe(true));
        SHOULD(ShouldlyString(sv(vaml::codec::owner_name(row.id))).ShouldBe(sv(row.name)));
        // The seam agrees for every row.
        SHOULD(ShouldlyString(sv(owner_name_of(row.id))).ShouldBe(sv(row.name)));
        SHOULD(ShouldlyString(*find_owner_id(row.name) == row.id).ShouldBe(true));

        // The binary search's PRECONDITION, proved on the real data: the table is
        // strictly sorted by name and the ids are injective.
        if (i > 0)
        {
            SHOULD(ShouldlyString(previous < sv(row.name)).ShouldBe(true));
        }
        previous = sv(row.name);
        SHOULD(ShouldlyString(names.insert(sv(row.name)).second).ShouldBe(true));
        SHOULD(ShouldlyString(ids.insert(row.id.value()).second).ShouldBe(true));
    }

    SHOULD(ShouldlyString(names.size()).ShouldBe(n));
    SHOULD(ShouldlyString(ids.size()).ShouldBe(n));
}

TEST_CASE("S1578_7: domain 2 -- (property name, owner) <-> PropertyId, both directions")
{
    const OwnerID control = owner_id_of("Control");

    const std::optional<PropertyId> background = vaml::codec::property_id("Background", control);
    REQUIRE(background.has_value());
    // Same-id agreement with the identity seam (which now CALLS the codec).
    SHOULD(ShouldlyString(*background == PropertyId::find("Background", control)).ShouldBe(true));

    // Decode reports the DECLARER's pair, never a second one.
    const std::optional<PropertyNames> names = vaml::codec::property_names(*background);
    REQUIRE(names.has_value());
    SHOULD(ShouldlyString(sv(names->owner)).ShouldBe(std::string("Control")));
    SHOULD(ShouldlyString(sv(names->name)).ShouldBe(std::string("Background")));
    // And the diagnostics projections agree with the codec views.
    SHOULD(ShouldlyString(PropertyId::diagnostic_owner(*background)).ShouldBe(std::string("Control")));
    SHOULD(ShouldlyString(PropertyId::diagnostic_name(*background)).ShouldBe(std::string("Background")));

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
    SHOULD(ShouldlyString(PropertyId::find("S1578_7NoSuchProp", control)).ShouldBe(PropertyId{}));
    SHOULD(ShouldlyString(vaml::codec::property_id("Background", OwnerID{0xFFFDu}).has_value()).ShouldBe(false));

    // Decode of the invalid token / an unknown id: `nullopt`, never a throw.
    SHOULD(ShouldlyString(vaml::codec::property_names(PropertyId{}).has_value()).ShouldBe(false));
    SHOULD(ShouldlyString(PropertyId::diagnostic_name(PropertyId{})).ShouldBe(std::string("<invalid>")));
    SHOULD(ShouldlyString(PropertyId::diagnostic_owner(PropertyId{})).ShouldBe(std::string("<invalid>")));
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
        SHOULD(ShouldlyString(PropertyId::find(row.name, row.owner)).ShouldBe(row.id));

        const std::optional<PropertyNames> dec = vaml::codec::property_names(row.id);
        REQUIRE(dec.has_value());
        SHOULD(ShouldlyString(sv(dec->owner)).ShouldBe(sv(vaml::codec::owner_name(row.owner))));
        SHOULD(ShouldlyString(sv(dec->name)).ShouldBe(sv(row.name)));
        // The diagnostics the DP's `describe()` composes (S1578_6) are these two.
        SHOULD(ShouldlyString(PropertyId::diagnostic_owner(row.id))
                   .ShouldBe(sv(vaml::codec::owner_name(row.owner))));
        SHOULD(ShouldlyString(PropertyId::diagnostic_name(row.id)).ShouldBe(sv(row.name)));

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

    // ... parses back to the SAME id (the serializer's round-trip).
    const std::optional<PropertyId> parsed = vaml::codec::property_id_dotted(dotted);
    REQUIRE(parsed.has_value());
    SHOULD(ShouldlyString(*parsed).ShouldBe(id));

    // Fail-closed shapes: no separator, empty halves, unknown halves.
    SHOULD(ShouldlyString(vaml::codec::property_id_dotted("Background").has_value()).ShouldBe(false));
    SHOULD(ShouldlyString(vaml::codec::property_id_dotted(".Background").has_value()).ShouldBe(false));
    SHOULD(ShouldlyString(vaml::codec::property_id_dotted("Control.").has_value()).ShouldBe(false));
    SHOULD(ShouldlyString(vaml::codec::property_id_dotted("S1578_7Absent.Background").has_value())
               .ShouldBe(false));
    SHOULD(ShouldlyString(vaml::codec::property_id_dotted("Control.S1578_7NoSuchProp").has_value())
               .ShouldBe(false));

    // EXHAUSTIVE: every emitted row survives text -> id -> text unchanged. This is
    // the 11dh write->read contract, proved over the whole table.
    for (std::size_t i = 0; i < vaml::codec::property_pair_count(); ++i)
    {
        const PropertyPair row = vaml::codec::property_pair_at(i);
        const std::optional<PropertyNames> again = vaml::codec::property_names(row.id);
        REQUIRE(again.has_value());
        const std::string text = sv(again->owner) + "." + sv(again->name);
        const std::optional<PropertyId> back = vaml::codec::property_id_dotted(text);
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
        DependencyProperty::Register("S1578_7MintedProp", ValueType::Int32, "S1578_2Declarer",
                                     int_meta(11));
    const PropertyId id = decl.property_id();
    const PropertyId before = PropertyId::find("S1578_7MintedProp", declarer);

    SHOULD(ShouldlyString(vaml::codec::property_id("S1578_7MintedProp", declarer).has_value())
               .ShouldBe(false));
    SHOULD(ShouldlyString(PropertyId::find("S1578_7MintedProp", declarer)).ShouldBe(PropertyId{}));
    // `cold_of` is idempotent for the minted pair (it re-reads the mint table),
    // and calling the codec changed nothing about it.
    SHOULD(ShouldlyString(PropertyId::cold_of("S1578_7MintedProp", declarer)).ShouldBe(id));
    SHOULD(ShouldlyString(PropertyId::find("S1578_7MintedProp", declarer)).ShouldBe(before));

    // DECODE, however, still describes a minted id (its name is stored cold by
    // the mint and its owner is numeric) -- the id -> text edge covers the
    // runtime minted ids the encoder can never re-encode. Both report the SAME
    // pair, so the DP's `describe()` and the codec cannot disagree.
    const std::optional<PropertyNames> names = vaml::codec::property_names(id);
    REQUIRE(names.has_value());
    SHOULD(ShouldlyString(sv(names->owner)).ShouldBe(std::string("S1578_2Declarer")));
    SHOULD(ShouldlyString(sv(names->name)).ShouldBe(std::string("S1578_7MintedProp")));
    SHOULD(ShouldlyString(decl.describe()).ShouldBe(std::string("S1578_2Declarer.S1578_7MintedProp")));
    SHOULD(ShouldlyString(PropertyId::diagnostic_name(id)).ShouldBe(std::string("S1578_7MintedProp")));
    SHOULD(ShouldlyString(PropertyId::diagnostic_owner(id)).ShouldBe(std::string("S1578_2Declarer")));

    // An ALIAS pair resolves to the DECLARER's id on the manifest path, so the
    // codec's decode of that id reports the DECLARER's pair (WPF: `OwnerType` and
    // `Name` belong to the declarer -- one id, many owners).
    decl.AddOwner(owner_id_of("S1578_2Secondary"), int_meta(12));
    const PropertyId aliasId = PropertyId::cold_of("S1578_7MintedProp", owner_id_of("S1578_2Secondary"));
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
    static_assert(noexcept(vaml::codec::property_id_dotted(std::string_view{})));
    static_assert(noexcept(vaml::codec::property_names(PropertyId{})));
    static_assert(noexcept(vaml::codec::owner_pair_count()));
    static_assert(noexcept(vaml::codec::property_pair_count()));
    static_assert(noexcept(vaml::codec::owner_pair_at(std::size_t{})));
    static_assert(noexcept(vaml::codec::property_pair_at(std::size_t{})));

    // The decoded identity is VIEWS into generated static storage -- never an
    // owned string (so decoding cannot allocate, and the views stay valid).
    static_assert(std::is_same_v<decltype(PropertyNames::owner), std::string_view>);
    static_assert(std::is_same_v<decltype(PropertyNames::name), std::string_view>);
    static_assert(std::is_same_v<decltype(vaml::codec::property_names(PropertyId{})),
                                 std::optional<PropertyNames>>);
    static_assert(std::is_same_v<decltype(vaml::codec::owner_name(OwnerID{})), std::string_view>);
    static_assert(std::is_same_v<decltype(vaml::codec::property_id(std::string_view{}, OwnerID{})),
                                 std::optional<PropertyId>>);

    // The codec is NOT an object-model API: the DP surface has no string-taking
    // resolution (S1578_5's contract, restated here because the codec is the
    // tempting place to add one).
    static_assert(!std::is_invocable_v<decltype(&DependencyProperty::FromId), std::string>);

    SHOULD(ShouldlyString(vaml::codec::owner_pair_count() > 0).ShouldBe(true));
    SHOULD(ShouldlyString(vaml::codec::property_pair_count() > 0).ShouldBe(true));
}
