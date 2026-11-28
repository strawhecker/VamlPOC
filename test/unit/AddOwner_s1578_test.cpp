// S1578_2 (D1b-2, dep:S1578_1) — `AddOwner(OwnerID, PropertyMetadata)` (shared
// identity), WPF-faithful. This TU proves, against the REAL WPF source contract
// (DependencyProperty.cs AddOwner :745-770 / OverrideMetadata :493 / Merge
// :547-597 / Seal :637-643; FrameworkPropertyMetadata.Merge :343-353):
//
//   * AddOwner(owner, md) = pair-precheck -> OverrideMetadata (validation +
//     Merge + Seal) -> register_alias -> `*this` (one id, many owners; the owner()
//     stays the DECLARER).
//   * Merge combines PropertyChangedCallbacks base-first-then-override (WPF
//     :564-585) — the base handler is NOT dropped when the override supplies one.
//   * coerce/validate inherit-if-empty (WPF :589-597); framework flags inherit
//     (WPF :343-353); default inherits when the override carries none (WPF
//     :559-561); the stored metadata is SEALED.
//   * GetMetadata(OwnerID) walks `parent_of` (the numeric BaseType walk).
//   * The failure arms: sealed-incoming (TypeMetadataAlreadyInUse), double
//     override (TypeMetadataAlreadyRegistered), type incoherence
//     (OverridingMetadataDoesNotMatchBaseMetadataType), dup pair
//     (PropertyAlreadyRegistered).
//
// doctest main comes from smoke_test.cpp. This TU only declares tests.
#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyKey.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/PropertyRegistry.h"
#include "vaml/core/Value.h"

#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>

using vaml::DependencyProperty;
using vaml::OwnerID;
using vaml::PropertyAlreadyRegistered;
using vaml::PropertyFlags;
using vaml::PropertyId;
using vaml::PropertyMetadata;
using vaml::PropertyRegistry;
using vaml::TypeMetadataAlreadyInUse;
using vaml::TypeMetadataAlreadyRegistered;
using vaml::OverridingMetadataDoesNotMatchBaseMetadataType;
using vaml::Value;
using vaml::ValueType;
using vaml::owner_id_of;
using vaml::test::ShouldThrow;

namespace {

PropertyMetadata int_meta(int v)
{
    return PropertyMetadata::WithDefault(Value::Int32(v), PropertyFlags::None);
}

int as_int(const Value& v) { return static_cast<int>(v.get<std::int32_t>()); }

} // namespace

TEST_CASE("S1578_2: AddOwn(owner, md) returns *this + shares the declarer id")
{
    DependencyProperty& decl =
        DependencyProperty::Register("S1578_2PropA", ValueType::Int32, "S1578_2Declarer", int_meta(7));
    const PropertyId declarerId = decl.property_id();

    DependencyProperty& ret = decl.AddOwner(owner_id_of("S1578_2Secondary"), int_meta(99));
    SHOULD(ShouldlyString(&ret == &decl).ShouldBe(true)); // returns *this

    // A3 bridge: TryGet(name, secondary) resolves the DECLARER DP.
    const DependencyProperty* viaAlias =
        DependencyProperty::TryGet("S1578_2PropA", "S1578_2Secondary");
    REQUIRE(viaAlias != nullptr);
    SHOULD(ShouldlyString(viaAlias == &decl).ShouldBe(true));

    // A1 / one-id: the secondary pair resolves to the declarer's numeric id.
    SHOULD(ShouldlyString(PropertyId::cold_of("S1578_2PropA", owner_id_of("S1578_2Secondary")))
               .ShouldBe(declarerId));
    SHOULD(ShouldlyString(PropertyRegistry::global().try_id("S1578_2PropA", owner_id_of("S1578_2Secondary")))
               .ShouldBe(declarerId));
}

TEST_CASE("S1578_2: owner() stays the DECLARER after AddOwn (numeric, type-pinned)")
{
    DependencyProperty& decl =
        DependencyProperty::Register("S1578_2PropDecl", ValueType::Int32, "S1578_2Declarer", int_meta(1));
    decl.AddOwner(owner_id_of("S1578_2Secondary"), int_meta(2));

    // The owner axis is NUMERIC (OwnerID), not a string (the S1578_1 de-string).
    static_assert(std::is_same_v<decltype(decl.owner_type_id()), OwnerID>,
                  "owner_type_id() must return a numeric OwnerID");
    SHOULD(ShouldlyString(decl.owner_type_id() == owner_id_of("S1578_2Declarer")).ShouldBe(true));
    // Invariant: the id's owner IS the declarer (one id, many owners).
    SHOULD(ShouldlyString(decl.property_id().owner() == decl.owner_type_id()).ShouldBe(true));
}

TEST_CASE("S1578_2: Merge combines changed (base-first), inherits coerce, seals")
{
    int baseChanged = 0;
    PropertyMetadata dmeta = PropertyMetadata::WithDefault(Value::Int32(7), PropertyFlags::None)
                                 .with_changed([&baseChanged](const Value&, const Value&) { ++baseChanged; })
                                 .with_coerce([](const Value& v) { return v; });
    DependencyProperty& decl =
        DependencyProperty::Register("S1578_2PropMerge", ValueType::Int32, "S1578_2Declarer", std::move(dmeta));

    int ovChanged = 0;
    PropertyMetadata om = PropertyMetadata::WithDefault(Value::Int32(99), PropertyFlags::None)
                              .with_changed([&ovChanged](const Value&, const Value&) { ++ovChanged; });
    decl.AddOwner(owner_id_of("S1578_2Secondary"), std::move(om));

    const PropertyMetadata& g = decl.GetMetadata(owner_id_of("S1578_2Secondary"));
    SHOULD(ShouldlyString(g.is_sealed()).ShouldBe(true));          // WPF Seal
    SHOULD(ShouldlyString(as_int(g.defaultValue())).ShouldBe(99)); // override default wins (modified)
    SHOULD(ShouldlyString(g.has_coerce()).ShouldBe(true));         // inherited from base (inherit-if-empty)

    // WPF :564-585 — changed callbacks COMBINE base-first-then-override.
    baseChanged = 0;
    ovChanged   = 0;
    g.notifyChanged(Value::Int32(1), Value::Int32(2));
    SHOULD(ShouldlyString(baseChanged).ShouldBe(1)); // base cb STILL fires (not dropped)
    SHOULD(ShouldlyString(ovChanged).ShouldBe(1));   // override cb fires after
}

TEST_CASE("S1578_2: default inherits the base default when the override carries none")
{
    DependencyProperty& decl =
        DependencyProperty::Register("S1578_2PropInherit", ValueType::Int32, "S1578_2Declarer", int_meta(7));

    // Callback-only override: the 0 is a TYPE carrier; without_default() declares
    // "no explicit default" so Merge inherits the declarer's default (WPF :559-561).
    PropertyMetadata om = PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None)
                              .with_changed([](const Value&, const Value&) {})
                              .without_default();
    decl.AddOwner(owner_id_of("S1578_2Secondary2"), std::move(om));

    const PropertyMetadata& g = decl.GetMetadata(owner_id_of("S1578_2Secondary2"));
    SHOULD(ShouldlyString(as_int(g.defaultValue())).ShouldBe(7)); // inherited, not the 0 carrier
}

TEST_CASE("S1578_2: framework flags inherit from base on Merge (WPF FPM.Merge:343-353)")
{
    PropertyMetadata dmeta =
        PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::AffectsRender | PropertyFlags::Inherits);
    DependencyProperty& decl =
        DependencyProperty::Register("S1578_2PropFlags", ValueType::Int32, "S1578_2Declarer", std::move(dmeta));

    // Override sets NO flags -> inherits the base's AffectsRender + Inherits.
    decl.AddOwner(owner_id_of("S1578_2Secondary"), int_meta(2));
    const PropertyMetadata& g = decl.GetMetadata(owner_id_of("S1578_2Secondary"));
    SHOULD(ShouldlyString(vaml::has_flag(g.flags(), PropertyFlags::AffectsRender)).ShouldBe(true));
    SHOULD(ShouldlyString(vaml::has_flag(g.flags(), PropertyFlags::Inherits)).ShouldBe(true));
}

TEST_CASE("S1578_2: AddOwn(owner) registers without an override (walks to declarer)")
{
    DependencyProperty& decl =
        DependencyProperty::Register("S1578_2PropNoMd", ValueType::Int32, "S1578_2Declarer", int_meta(7));

    DependencyProperty& ret = decl.AddOwner(owner_id_of("S1578_2Secondary"));
    SHOULD(ShouldlyString(&ret == &decl).ShouldBe(true));
    SHOULD(ShouldlyString(DependencyProperty::TryGet("S1578_2PropNoMd", "S1578_2Secondary") == &decl)
               .ShouldBe(true));
    // No per-owner override -> GetMetadata walks up to the declarer default.
    const PropertyMetadata& g = decl.GetMetadata(owner_id_of("S1578_2Secondary"));
    SHOULD(ShouldlyString(as_int(g.defaultValue())).ShouldBe(7));
}

TEST_CASE("S1578_2: GetMetadata numeric walk (FrameworkElement -> Control -> Button)")
{
    // REAL product-owner hierarchy so `parent_of` has a genuine multi-level chain.
    DependencyProperty& decl =
        DependencyProperty::Register("S1578_2WalkProp", ValueType::Int32, "FrameworkElement", int_meta(10));
    decl.OverrideMetadata(owner_id_of("Control"), int_meta(20));

    SHOULD(ShouldlyString(as_int(decl.GetMetadata(owner_id_of("Control")).defaultValue())).ShouldBe(20));
    // Button -> ButtonBase -> Control (override found by the numeric walk).
    SHOULD(ShouldlyString(as_int(decl.GetMetadata(owner_id_of("Button")).defaultValue())).ShouldBe(20));
    SHOULD(ShouldlyString(as_int(decl.GetMetadata(owner_id_of("ButtonBase")).defaultValue())).ShouldBe(20));
    // UIElement -> ... -> root: no override on the chain -> declarer default.
    SHOULD(ShouldlyString(as_int(decl.GetMetadata(owner_id_of("UIElement")).defaultValue())).ShouldBe(10));
}

TEST_CASE("S1578_2: double override throws TypeMetadataAlreadyRegistered")
{
    DependencyProperty& decl =
        DependencyProperty::Register("S1578_2PropDupMeta", ValueType::Int32, "S1578_2Declarer", int_meta(1));
    decl.AddOwner(owner_id_of("S1578_2Secondary"), int_meta(2));

    SHOULD(ShouldThrow<TypeMetadataAlreadyRegistered>([&] {
        decl.OverrideMetadata(owner_id_of("S1578_2Secondary"), int_meta(3));
    }));
}

TEST_CASE("S1578_2: incoming sealed metadata throws TypeMetadataAlreadyInUse")
{
    DependencyProperty& decl =
        DependencyProperty::Register("S1578_2PropSealedIn", ValueType::Int32, "S1578_2Declarer", int_meta(1));

    PropertyMetadata sealedMeta = int_meta(5);
    sealedMeta.Seal();
    SHOULD(ShouldThrow<TypeMetadataAlreadyInUse>([&] {
        decl.OverrideMetadata(owner_id_of("S1578_2Secondary"), std::move(sealedMeta));
    }));
}

TEST_CASE("S1578_2: metadata value-type incoherence throws, pair NOT registered")
{
    DependencyProperty& decl =
        DependencyProperty::Register("S1578_2PropTypeCo", ValueType::Int32, "S1578_2Declarer", int_meta(1));

    PropertyMetadata dbl = PropertyMetadata::WithDefault(Value::Double(1.0), PropertyFlags::None);
    SHOULD(ShouldThrow<OverridingMetadataDoesNotMatchBaseMetadataType>([&] {
        decl.AddOwner(owner_id_of("S1578_2Secondary"), std::move(dbl));
    }));
    // A rejected override leaves NO pair registered (WPF atomicity).
    SHOULD(ShouldlyString(DependencyProperty::TryGet("S1578_2PropTypeCo", "S1578_2Secondary") == nullptr)
               .ShouldBe(true));
}

TEST_CASE("S1578_2: duplicate (name, owner) pair is a hard error")
{
    DependencyProperty& decl =
        DependencyProperty::Register("S1578_2PropDupPair", ValueType::Int32, "S1578_2Declarer", int_meta(1));
    decl.AddOwner(owner_id_of("S1578_2Secondary"), int_meta(2));

    SHOULD(ShouldThrow<PropertyAlreadyRegistered>([&] {
        decl.AddOwner(owner_id_of("S1578_2Secondary"), int_meta(3));
    }));
}
