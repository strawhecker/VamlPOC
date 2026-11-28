// S1577 (D1a, dep:S1577_0) — REGISTRY + ID PLUMBING (deltas A1, A2, A3, C2).
//
// Proves the RUNTIME ALIAS seam end-to-end: a secondary-owner (name, owner) pair
// SHARES a declarer's numeric PropertyId (WPF AddOwner — one id, many pairs).
//
//   * A1 — `cold_of(name, secondary)` returns the DECLARER's raw and NEVER mints
//          a second id. S1579 (dep:S1578_6) DEMOLISHED the S1577 `bind_alias_id`
//          pre-bind: the pair->id knowledge now has ONE authority — the committed
//          AddOwner table (`codec::alias_property_id`) plus the registry's own
//          (name, ownerType) map, which `cold_of` reads. The A1 assertion below
//          is UNCHANGED in observable terms; only the mechanism is gone.
//   * A2 — diagnostics keep resolving the DECLARER's owner/name (minted AND
//          manifest declarers): no alias write pushes a DynInfo.
//   * A3 — `TryGet(name, secondary)` bridges the alias key's `id()` into the ONE
//          `byId_`/GlobalTable entry → the declarer DP. (Confirmation-only: the
//          existing read path does the work; this pins it.)
//   * C2 — duplicate / adversarial registrations are HARD ERRORS that leave the
//          (name, owner) store unchanged (atomic).
//
// doctest's main comes from smoke_test.cpp (IMPLEMENT_WITH_MAIN). This TU only
// declares tests.
#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyKey.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/PropertyRegistry.h"

#include <string>
#include <utility>

using vaml::DependencyProperty;
using vaml::ObjectID;
using vaml::OwnerID;
using vaml::PropertyAlreadyRegistered;
using vaml::PropertyFlags;
using vaml::PropertyId;
using vaml::PropertyKey;
using vaml::PropertyMetadata;
using vaml::PropertyRegistry;
using vaml::Value;
using vaml::ValueType;
using vaml::test::ShouldThrow;

namespace {

PropertyMetadata int_meta(int v)
{
    return PropertyMetadata::WithDefault(Value::Int32(v), PropertyFlags::None);
}

} // namespace

TEST_CASE("S1577 (D1a): explicit-id PropertyKey ctor carries the supplied id (no cold_of)")
{
    const PropertyId given = PropertyId::make(ObjectID{42}, OwnerID{200});
    const PropertyKey k("AliasName", ValueType::Int32, "S1577ExplicitOwner",
                        PropertyFlags::None, given);

    SHOULD(ShouldlyString(k.id()).ShouldBe(given));
    SHOULD(ShouldlyString(k.name()).ShouldBe(std::string("AliasName")));
    SHOULD(ShouldlyString(k.ownerTypeId()).ShouldBe(std::string("S1577ExplicitOwner")));
    SHOULD(ShouldlyString(k.type()).ShouldBe(ValueType::Int32));

    // A resolving ctor for the SAME pair minted a DIFFERENT id — proof the
    // explicit-id ctor bypassed `cold_of`.
    const PropertyId resolving =
        PropertyKey("AliasName", ValueType::Int32, "S1577ExplicitOwner", PropertyFlags::None).id();
    SHOULD(ShouldlyString(resolving).ShouldNotBe(given));
}

TEST_CASE("S1577 (D1a): register_alias → one id end-to-end (A1 + A2 + A3)")
{
    // The DECLARER: a real DP (minted id + a GlobalTable entry).
    DependencyProperty& decl = DependencyProperty::Register(
        "S1577AliasProp", ValueType::Int32, "S1577DeclarerOwner", int_meta(7));
    const PropertyId declarerId = decl.property_id();

    PropertyRegistry& reg = PropertyRegistry::global();
    const std::size_t tableBefore = reg.size();

    // The ALIAS: secondary owner, carrying the declarer's id (explicit-id ctor).
    const PropertyKey& storedAlias = reg.register_alias(
        PropertyKey("S1577AliasProp", ValueType::Int32, "S1577SecondaryOwner",
                    PropertyFlags::None, declarerId));
    (void)storedAlias;

    // A3 BRIDGE: TryGet(name, secondary) resolves the DECLARER DP (not null).
    const DependencyProperty* viaAlias =
        DependencyProperty::TryGet("S1577AliasProp", "S1577SecondaryOwner");
    REQUIRE(viaAlias != nullptr);
    SHOULD(ShouldlyString(viaAlias == &decl).ShouldBe(true));

    // A1: cold_of(name, secondary) == declarer raw; never a second id.
    SHOULD(ShouldlyString(PropertyId::cold_of("S1577AliasProp", ::vaml::owner_id_of("S1577SecondaryOwner")))
               .ShouldBe(declarerId));
    SHOULD(ShouldlyString(reg.try_id("S1577AliasProp", ::vaml::owner_id_of("S1577SecondaryOwner")))
               .ShouldBe(declarerId));

    // NO SECOND ID: table_ grew by exactly ONE (the alias pair); the id is reused.
    SHOULD(ShouldlyString(reg.size()).ShouldBe(tableBefore + 1));
    // byId_ NOT hijacked: the id still resolves to the DECLARER's own key.
    const PropertyKey* byId = reg.try_find(declarerId);
    REQUIRE(byId != nullptr);
    SHOULD(ShouldlyString(byId->ownerTypeId()).ShouldBe(std::string("S1577DeclarerOwner")));

    // A2: diagnostics keep the DECLARER identity (bind pushed no DynInfo).
    SHOULD(ShouldlyString(PropertyId::diagnostic_name(declarerId))
               .ShouldBe(std::string("S1577AliasProp")));
    SHOULD(ShouldlyString(PropertyId::diagnostic_owner(declarerId))
               .ShouldBe(std::string("S1577DeclarerOwner")));
}

TEST_CASE("S1577 (D1a): manifest declarer alias keeps manifest diagnostics (A2)")
{
    const PropertyId manifestId = ::vaml::ids::FrameworkElement::Width;
    PropertyRegistry& reg = PropertyRegistry::global();

    (void)reg.register_alias(
        PropertyKey("Width", ValueType::Double, "S1577ManifestAliasOwner",
                    PropertyFlags::None, manifestId));

    SHOULD(ShouldlyString(PropertyId::cold_of("Width", ::vaml::owner_id_of("S1577ManifestAliasOwner")))
               .ShouldBe(manifestId));
    // Diagnostics resolve through the MANIFEST row (declarer identity preserved).
    SHOULD(ShouldlyString(PropertyId::diagnostic_owner(manifestId))
               .ShouldBe(std::string("FrameworkElement")));
    SHOULD(ShouldlyString(PropertyId::diagnostic_name(manifestId))
               .ShouldBe(std::string("Width")));
}

TEST_CASE("S1577 (D1a): register_alias duplicate pair → hard error, store unchanged")
{
    DependencyProperty& decl = DependencyProperty::Register(
        "S1577DupProp", ValueType::Int32, "S1577DupDeclarer", int_meta(1));
    const PropertyId id = decl.property_id();
    PropertyRegistry& reg = PropertyRegistry::global();

    (void)reg.register_alias(
        PropertyKey("S1577DupProp", ValueType::Int32, "S1577DupSecondary",
                    PropertyFlags::None, id));
    const std::size_t sizeAfter = reg.size();

    SHOULD(ShouldThrow<PropertyAlreadyRegistered>([&] {
        (void)reg.register_alias(
            PropertyKey("S1577DupProp", ValueType::Int32, "S1577DupSecondary",
                        PropertyFlags::None, id));
    }));
    SHOULD(ShouldlyString(reg.size()).ShouldBe(sizeAfter)); // store unchanged
    SHOULD(ShouldlyString(PropertyId::cold_of("S1577DupProp", ::vaml::owner_id_of("S1577DupSecondary")))
               .ShouldBe(id)); // still the declarer id
}

TEST_CASE("S1577 (D1a) + S1579: an alias pair resolves to the declarer (registry is the authority)")
{
    DependencyProperty& decl = DependencyProperty::Register(
        "S1577AdvProp", ValueType::Int32, "S1577AdvDeclarer", int_meta(2));
    const PropertyId declarerId = decl.property_id();
    PropertyRegistry& reg = PropertyRegistry::global();

    // ADVERSARIAL ORDERING: a speculative `cold_of` on the secondary pair FIRST
    // mints an id under the secondary owner (nothing owns it — `cold_of` alone
    // never registers a dependency property).
    const PropertyId minted = PropertyId::cold_of("S1577AdvProp", ::vaml::owner_id_of("S1577AdvSecondary"));
    SHOULD(ShouldlyString(minted).ShouldNotBe(declarerId));
    SHOULD(ShouldlyString(reg.try_find("S1577AdvProp", ::vaml::owner_id_of("S1577AdvSecondary")) == nullptr)
               .ShouldBe(true));

    // S1579: aliasing now SUCCEEDS (the S1577 mint-registry id-conflict guard went
    // with `detail::bind_alias_id` — it was a SECOND authority). The orphaned mint
    // never owns a DP, so there is exactly ONE identity for the pair afterwards:
    // the declarer's.
    (void)reg.register_alias(
        PropertyKey("S1577AdvProp", ValueType::Int32, "S1577AdvSecondary",
                    PropertyFlags::None, declarerId));
    SHOULD(ShouldlyString(PropertyId::cold_of("S1577AdvProp", ::vaml::owner_id_of("S1577AdvSecondary")))
               .ShouldBe(declarerId));
    SHOULD(ShouldlyString(reg.try_id("S1577AdvProp", ::vaml::owner_id_of("S1577AdvSecondary")))
               .ShouldBe(declarerId));
}

TEST_CASE("S1579: a runtime AddOwner alias resolves through the registry alone (no bind seam)")
{
    // The demolished S1577 seam wrote a SECOND copy of "this pair's id" into the
    // mint registry. S1579 proves the replacement end-to-end: `AddOwner` registers
    // the pair through `PropertyRegistry`, and `cold_of` reads it there — so the
    // alias resolves with no alias-bind API in existence.
    DependencyProperty& decl = DependencyProperty::Register(
        "S1579NoBindProp", ValueType::Int32, "S1577DeclarerOwner", int_meta(9));
    const PropertyId declarerId = decl.property_id();

    // WPF AddOwner(ownerType) — DependencyProperty.cs:730-734 -> :766-769: ONE
    // DependencyProperty, a second (name, ownerType) pair, the SAME id.
    decl.AddOwner(::vaml::owner_id_of("S1577BindOwner"));

    // A1 (observable terms unchanged): the alias pair resolves to the DECLARER raw.
    SHOULD(ShouldlyString(PropertyId::cold_of("S1579NoBindProp", ::vaml::owner_id_of("S1577BindOwner")))
               .ShouldBe(declarerId));

    // A3: TryGet on the alias pair returns the SAME DP object.
    const DependencyProperty* viaAlias = DependencyProperty::TryGet("S1579NoBindProp", "S1577BindOwner");
    REQUIRE(viaAlias != nullptr);
    SHOULD(ShouldlyString(viaAlias == &decl).ShouldBe(true));

    // A2: diagnostics keep the DECLARER identity (the alias wrote no DynInfo).
    SHOULD(ShouldlyString(PropertyId::diagnostic_owner(declarerId))
               .ShouldBe(std::string("S1577DeclarerOwner")));
    SHOULD(ShouldlyString(PropertyId::diagnostic_name(declarerId))
               .ShouldBe(std::string("S1579NoBindProp")));
}
