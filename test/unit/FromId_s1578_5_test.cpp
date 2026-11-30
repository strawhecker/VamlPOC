// S1578_5 (D1b-5, dep:S1578_4) — NUMERIC RESOLUTION on the object model:
// `DependencyProperty::FromId(PropertyId)`, and NO string `FromName`.
//
// WPF ground truth (read at the sprint head): the DP object model resolves a
// property by its IDENTITY. VAML's identity is the numeric
// `(owner<<16)|slot` `PropertyId` (S1574), so the object-model lookup is a
// numeric one — `FromId(PropertyId)` — and the name→id step is confined to the
// COLD codec seam (`::vaml::codec::cold_of`, S1578_7). A four-library scan
// (Microsoft.Xaml.Behaviors / MaterialDesignThemes / DotNetProjects.Input.Toolkit
// / gong-wpf-dragdrop, ~1240 .cs files) found ZERO `DependencyProperty.FromName`
// calls, so VAML deliberately exposes no `FromName`: the string pair APIs
// (`TryGet(name, owner)` / `Get(name, owner)` / `ResolveForElement(name, …)`)
// are the registration/parse COLD SEAM, never the object model.
//
// This TU proves, against the REAL numeric store:
//   * FromId(declarer id)        -> the declarer DependencyProperty
//   * FromId(secondary/alias id) -> the SAME declarer DP (AddOwner shares the id)
//   * FromId(kInvalid)           -> nullptr
//   * FromId(a live-but-unregistered id) -> nullptr
//   * FromId(id)->property_id() == id (identity round-trip)
//   * FromId(id) == TryGet(id) (the S1574 alias forwards to the ONE body)
//   * the FromId-resolved DP drives the S1578_4 numeric GetMetadata walk
//   * the type contract: FromId takes PropertyId, returns const DependencyProperty*
//     (compile-time — a name/string cannot be passed without `cold_of`).
//
// doctest main comes from smoke_test.cpp. This TU only declares tests.
#include "doctest/doctest.h"
#include "VamlTestDp.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyCodec.h"
#include "vaml/core/PropertyKey.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/Value.h"

#include <cstdint>
#include <type_traits>
#include <utility>

using vaml::DependencyProperty;
using vaml::ObjectID;
using vaml::OwnerID;
using vaml::PropertyFlags;
using vaml::PropertyId;
using vaml::PropertyMetadata;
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

TEST_CASE("S1578_5: FromId resolves the declarer by its numeric id")
{
    DependencyProperty& decl =
        vaml_test::Register("S1578_5PropA", ValueType::Int32, "S1578_2Declarer", int_meta(11));
    const PropertyId id = decl.property_id();

    const DependencyProperty* const found = DependencyProperty::FromId(id);
    REQUIRE(found != nullptr);
    SHOULD(ShouldlyString(found == &decl).ShouldBe(true));
    // Identity round-trip: the resolved DP reports the id it was looked up by.
    SHOULD(ShouldlyString(found->property_id()).ShouldBe(id));
}

TEST_CASE("S1578_5: FromId resolves an ALIAS id to the SAME declarer (one id, many owners)")
{
    DependencyProperty& decl =
        vaml_test::Register("S1578_5PropAlias", ValueType::Int32, "S1578_2Declarer", int_meta(1));
    decl.AddOwner(owner_id_of("S1578_2Secondary"), int_meta(2));

    // The secondary pair shares the declarer's numeric id (S1577 A1) — so the
    // NUMERIC lookup reaches the declarer DP with no owner knowledge at all.
    const PropertyId aliasId =
        ::vaml::codec::cold_of("S1578_5PropAlias", owner_id_of("S1578_2Secondary"));
    SHOULD(ShouldlyString(aliasId).ShouldBe(decl.property_id()));

    const DependencyProperty* const found = DependencyProperty::FromId(aliasId);
    REQUIRE(found != nullptr);
    SHOULD(ShouldlyString(found == &decl).ShouldBe(true));
    // The declarer's owner stays the DECLARER (never the secondary).
    SHOULD(ShouldlyString(found->owner_type_id() == owner_id_of("S1578_2Declarer")).ShouldBe(true));
}

TEST_CASE("S1578_5: FromId is nullptr for the invalid token and an unregistered live id")
{
    SHOULD(ShouldlyString(DependencyProperty::FromId(PropertyId{}) == nullptr).ShouldBe(true));

    // A live-shaped id (owner + slot) that was never registered: the numeric
    // store answers nullptr — never a wrong DP, never a throw.
    const PropertyId unregistered =
        PropertyId::make(ObjectID{static_cast<std::uint16_t>(0xFFFEu)}, owner_id_of("S1578_2Declarer"));
    SHOULD(ShouldlyString(unregistered.valid()).ShouldBe(true));
    SHOULD(ShouldlyString(DependencyProperty::FromId(unregistered) == nullptr).ShouldBe(true));
}

TEST_CASE("S1578_5: FromId and TryGet(PropertyId) are the ONE body (alias parity)")
{
    DependencyProperty& decl =
        vaml_test::Register("S1578_5PropParity", ValueType::Int32, "S1578_2Declarer", int_meta(3));
    const PropertyId id = decl.property_id();

    SHOULD(ShouldlyString(DependencyProperty::FromId(id))
               .ShouldBe(DependencyProperty::TryGet(id)));
    SHOULD(ShouldlyString(DependencyProperty::FromId(PropertyId{}))
               .ShouldBe(DependencyProperty::TryGet(PropertyId{})));
}

TEST_CASE("S1578_5: the FromId-resolved DP drives the numeric GetMetadata walk")
{
    // REAL product-owner hierarchy so `parent_of` has a genuine chain.
    DependencyProperty& decl =
        vaml_test::Register("S1578_5PropWalk", ValueType::Int32, "FrameworkElement", int_meta(10));
    decl.OverrideMetadata(owner_id_of("Control"), int_meta(20));

    const DependencyProperty* const found = DependencyProperty::FromId(decl.property_id());
    REQUIRE(found != nullptr);
    // Numeric resolution then the numeric BaseType walk — no string anywhere.
    SHOULD(ShouldlyString(as_int(found->GetMetadata(owner_id_of("Control")).defaultValue())).ShouldBe(20));
    SHOULD(ShouldlyString(as_int(found->GetMetadata(owner_id_of("Button")).defaultValue())).ShouldBe(20));
    SHOULD(ShouldlyString(as_int(found->GetMetadata(owner_id_of("UIElement")).defaultValue())).ShouldBe(10));
}

TEST_CASE("S1578_5: the object-model resolution type contract (numeric, const, noexcept)")
{
    // FromId takes the numeric identity type and returns a borrowed const DP*.
    static_assert(std::is_same_v<decltype(DependencyProperty::FromId(PropertyId{})),
                                 const DependencyProperty*>,
                  "FromId must return const DependencyProperty*");
    static_assert(noexcept(DependencyProperty::FromId(PropertyId{})),
                  "FromId must be noexcept (never throws, nullptr on miss)");
    static_assert(std::is_invocable_v<decltype(&DependencyProperty::FromId), PropertyId>,
                  "FromId takes the numeric PropertyId (never a name/string)");
    // A string cannot be passed to the object-model resolution: the name->id
    // step is the COLD codec seam (::vaml::codec::cold_of), not a DP API.
    static_assert(!std::is_invocable_v<decltype(&DependencyProperty::FromId), const char*>,
                  "FromId must NOT accept a string — no FromName on the object model");
    SHOULD(ShouldlyString(true).ShouldBe(true)); // keep the case non-empty
}
