// S1582 (audit items D5 / D6 / D7) -- the codec-item closure on a green base.
//
// Ground truth first (Rule 2: read the WPF source, never the label):
//   * D5  `DependencyProperty.FromName(string, Type)` walks `BaseType`
//         (E:\GitRepos\wpf ...\DependencyProperty.cs:959-983), so a pair declared
//         on a base type RESOLVES for a derived element type. That walk is
//         `codec::resolve_attribute` / `codec::resolve_dotted`; the EXACT lookup
//         (`codec::find` / `owner_id_of`) is deliberately NOT the same operation
//         (it is `PropertyFromName[(name, ownerType)]`, a real declarer only).
//   * D6  WPF does NOT have compile-time DP ids: the DP constructor MINTS the
//         numeric id (`GetUniqueGlobalIndex`, DependencyProperty.cs:1061 and
//         :1090-1110) and THROWS at exhaustion (:1099-1108, `GlobalIndexMask` =
//         0xFFFF -> TooManyDependencyProperties). The port mints for the same
//         reason and must bound it the same way -- a wrap would ALIAS two pairs
//         onto one id, which is exactly what the bijection exists to prevent.
//   * D7  WPF always has `_name` (DependencyProperty.cs:1122) so its
//         `ToString() => _name` (:996-999) can never render an empty name. The
//         port stores no name (the NoNameStorage contract) and recovers it cold,
//         so a valid-but-undecodable id must yield an EXPLICIT placeholder; the
//         old empty string produced the lying text `Owner.`.
//
// doctest main comes from smoke_test.cpp. This TU only declares tests.
#include "doctest/doctest.h"

#include <vaml/assert/Shouldly.h>
#include "vaml_test_stringmakers.h" // operator<< for PropertyId / OwnerID / Value

#include "vaml/core/PropertyCodec.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/generated/OwnerIds.h"

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

using vaml::codec::PropertyNames;
using vaml::OwnerID;
using vaml::PropertyId;
using vaml::owner_id_of;
using vaml::test::ShouldThrow;

namespace {

std::string sv(std::string_view v)
{
    return std::string(v);
}

} // namespace

// ===========================================================================
// D5 -- FromName carries the BaseType walk; the exact key does NOT
// ===========================================================================

TEST_CASE("S1582 D5: `Visibility` authored on a DERIVED type resolves the UIElement declarer")
{
    // `Visibility` is declared on UIElement (the manifest row: name "Visibility",
    // owner UIElement). `RadioButton` is a DERIVED type that declares no
    // `Visibility` of its own -- exactly WPF's `FromName("Visibility",
    // typeof(RadioButton))`, which walks to UIElement and SUCCEEDS
    // (DependencyProperty.cs:969-980).
    const std::optional<PropertyId> declared =
        vaml::codec::property_id("Visibility", owner_id_of("UIElement"));
    REQUIRE(declared.has_value());

    const std::optional<PropertyId> viaDerived =
        vaml::codec::resolve_attribute("Visibility", owner_id_of("RadioButton"));
    REQUIRE(viaDerived.has_value());
    SHOULD(ShouldlyString(*viaDerived).ShouldBe(*declared));

    // The dotted AUTHORED form takes the same walk (one parser, last-dot split).
    const std::optional<PropertyId> viaDotted = vaml::codec::resolve_dotted("RadioButton.Visibility");
    REQUIRE(viaDotted.has_value());
    SHOULD(ShouldlyString(*viaDotted).ShouldBe(*declared));

    // The EXACT key must NOT walk: that is `PropertyFromName[(name, ownerType)]`,
    // which only a real DECLARING owner populates. Collapsing it to the ancestor
    // would fabricate a duplicate identity for the derived type (S1582_1'(d) pin).
    SHOULD(ShouldlyString(vaml::codec::find("Visibility", owner_id_of("RadioButton")))
               .ShouldBe(PropertyId{}));
    SHOULD(ShouldlyString(vaml::codec::property_id("Visibility", owner_id_of("RadioButton")).has_value())
               .ShouldBe(false));

    // ... and the walk is bounded by the hierarchy, not by hope: a name nobody
    // registered in the whole chain is `nullopt`, never an invented id.
    SHOULD(ShouldlyString(vaml::codec::resolve_attribute("S1582NoSuchProp", owner_id_of("RadioButton"))
                              .has_value())
               .ShouldBe(false));
    // An owner label that is not a type at all cannot start a walk.
    SHOULD(ShouldlyString(vaml::codec::owner_id("S1582NotAType").has_value()).ShouldBe(false));
}

TEST_CASE("S1582 D5: an AddOwner ALIAS resolves to its DECLARER's id through the walk")
{
    // Every committed alias row is a `(name, secondary)` pair whose id IS the
    // declarer's (WPF `AddOwner` shares one `GetUniqueGlobalIndex`). Resolving it
    // through the walk must therefore equal the declarer's own id -- no second
    // identity for the secondary owner.
    REQUIRE(vaml::codec::alias_pair_count() > 0);
    for (std::size_t i = 0; i < vaml::codec::alias_pair_count(); ++i)
    {
        const vaml::codec::AliasPair row = vaml::codec::alias_pair_at(i);
        const std::optional<PropertyId> resolved = vaml::codec::resolve_attribute(row.name, row.secondary);
        REQUIRE(resolved.has_value());
        SHOULD(ShouldlyString(*resolved).ShouldBe(row.id));
    }
}

// ===========================================================================
// D6 -- the mint is WPF's `GetUniqueGlobalIndex`, and it is BOUNDED
// ===========================================================================

TEST_CASE("S1582 D6: the minted-id composer is the 16-bit object slot in the id's low half")
{
    const OwnerID owner = owner_id_of("UIElement");

    // Composed through THE composer (`PropertyId::make`), not by hand: the id's
    // low half is the slot, the high half the owner.
    const PropertyId id = vaml::codec::minted_id(owner, 0x4000u);
    SHOULD(ShouldlyIntegral(id.owner().value()).ShouldBe(owner.value()));
    SHOULD(ShouldlyIntegral(id.obj().value()).ShouldBe(0x4000));
    SHOULD(ShouldlyIntegral(id.raw()).ShouldBe((static_cast<std::uint32_t>(owner.value()) << 16) | 0x4000u));
    SHOULD(ShouldlyString(id.valid()).ShouldBe(true));

    // The highest LEGAL slot is `0xFFFF` -- WPF's `GlobalIndexMask`, the last
    // representable index. It must compose, not throw (the bound is `>` not `>=`
    // on the SLOT, because the mask bounds the VALUE; WPF throws when the NEXT
    // index would exceed it -- see the exhaust test below).
    const PropertyId last = vaml::codec::minted_id(owner, 0xFFFFu);
    SHOULD(ShouldlyIntegral(last.obj().value()).ShouldBe(0xFFFF));
    SHOULD(ShouldlyString(last.valid()).ShouldBe(true));
    SHOULD(ShouldlyString(last == id).ShouldBe(false));
}

TEST_CASE("S1582 D6: a slot past 0xFFFF THROWS instead of wrapping (WPF :1099-1108)")
{
    const OwnerID owner = owner_id_of("UIElement");

    // Without this gate `static_cast<std::uint16_t>(slot)` would silently WRAP:
    // 0x10000 -> 0x0000, aliasing the brand-new pair onto the pair that already
    // owns slot 0 of this owner. That is a silent identity collision, the one
    // failure the composite-id bijection exists to make impossible.
    SHOULD(ShouldThrow<std::overflow_error>([&] { (void)vaml::codec::minted_id(owner, 0x10000u); }));
    SHOULD(ShouldThrow<std::overflow_error>([&] { (void)vaml::codec::minted_id(owner, 0x1FFFFu); }));
    SHOULD(ShouldThrow<std::overflow_error>([&] { (void)vaml::codec::minted_id(owner, 0xFFFFFFFFu); }));

    // The message names the owner + the WPF symbol it mirrors, so a future reader
    // tracing the failure lands on the ground truth rather than on a guess.
    try
    {
        (void)vaml::codec::minted_id(owner, 0x10000u);
        SHOULD(ShouldlyString(std::string("minted_id did NOT throw")).ShouldBe(std::string()));
    }
    catch (const std::overflow_error& e)
    {
        const std::string what = e.what();
        SHOULD(ShouldlyString(what.find("0xFFFF") != std::string::npos).ShouldBe(true));
        SHOULD(ShouldlyString(what.find("TooManyDependencyProperties") != std::string::npos)
                   .ShouldBe(true));
    }
}

// ===========================================================================
// D7 -- diagnostic_name never yields an empty segment
// ===========================================================================

TEST_CASE("S1582 D7: a valid-but-unmapped id describes as an explicit placeholder, never `Owner.`")
{
    // A raw id inside the owner space but outside BOTH the manifest name table and
    // the mint arena: valid (not `kInvalid`), yet undecodable. WPF cannot reach
    // this state (`_name` is stored, :1122) -- the port can, because it stores no
    // name, so the state must render honestly instead of as an empty half.
    const PropertyId unmapped = PropertyId::make(vaml::ObjectID{0x0FFFu}, OwnerID{0x0001u});
    REQUIRE(unmapped.valid());
    SHOULD(ShouldlyString(vaml::codec::property_names(unmapped).has_value()).ShouldBe(false));

    const std::string name = vaml::codec::diagnostic_name(unmapped);
    SHOULD(ShouldlyString(name).ShouldBe(std::string("<unmapped>")));
    SHOULD(ShouldlyString(name.empty()).ShouldBe(false));

    // The composite message the call sites build must NOT end in a fabricated dot.
    const std::string dotted = vaml::codec::diagnostic_owner(unmapped) + "." +
                               vaml::codec::diagnostic_name(unmapped);
    SHOULD(ShouldlyString(dotted.empty()).ShouldBe(false));
    SHOULD(ShouldlyString(dotted.back() == '.').ShouldBe(false));

    // The invalid-id case keeps its own explicit placeholder (unchanged contract).
    SHOULD(ShouldlyString(vaml::codec::diagnostic_name(PropertyId{}))
               .ShouldBe(std::string("<invalid>")));
    SHOULD(ShouldlyString(vaml::codec::diagnostic_owner(PropertyId{}))
               .ShouldBe(std::string("<invalid>")));

    // A DECODABLE id is untouched: the placeholder is a miss-only arm.
    const std::optional<PropertyId> real = vaml::codec::property_id("Visibility", owner_id_of("UIElement"));
    REQUIRE(real.has_value());
    const std::optional<PropertyNames> names = vaml::codec::property_names(*real);
    REQUIRE(names.has_value());
    SHOULD(ShouldlyString(vaml::codec::diagnostic_name(*real)).ShouldBe(sv(names->name)));
}
