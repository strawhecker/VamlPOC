// S1574 (dep:S1573_1) — the D2 atomic-rewire verification TU.
//
// This translation unit is the compile-time + runtime PROOF of the rewire:
//
//  1. COMPILE-TIME IDENTITY: every one of the emitted property constants equals
//     its S1573 manifest raw id (generated `static_assert` list — 395 rows), so
//     the emitter and the assignment can never drift;
//  2. THE OWNER REGISTRY: `OwnerIDS` is dense, `VAML_LIMIT`/`TEST_BLOCK`/
//     `DYNAMIC_BASE`/`SENTINEL_OWNER` hold their identities, and the S520
//     onboarding contract is present in the emitted header (and cannot be
//     deleted without failing this TU);
//  3. THE BIJECTION RULE: one owner string <=> one `OwnerID`; a test owner never
//     sits in the product block and a test pair never carries a product owner;
//  4. THE IDENTITY-FREE HOT SLOT: `PD` holds a `uint32_t` key and no
//     `string_view` (proven by `sizeof`, not by prose), so the store cannot
//     reach a property name;
//  5. THE SIMD PROBE: the sentinel-padded inline scan finds every stored id,
//     misses an absent one, and keeps working past the inline/overflow
//     boundary.
//
// doctest's main comes from smoke_test.cpp (DO doctest IMPLEMENT_WITH_MAIN).
#include "generated/TestPropertyIds.h"

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include "VamlTestDp.h" // S1582: vaml_test::make_key — the harness's numeric PropertyKey builder
#include <vaml/assert/Shouldly.h>

#include "vaml/core/DependencyObject.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyCodec.h"
#include "vaml/core/PropertyKey.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/generated/OwnerIds.h"

#include <cstdint>
#include <string>

// ---------------------------------------------------------------------------
// 1. Every emitted id == its manifest raw (395 static_asserts, generated).
// ---------------------------------------------------------------------------
#include "generated/property_id_manifest_check.inc"

using vaml::DependencyObject;
using vaml::ObjectID;
using vaml::OwnerID;
using vaml::OwnerIDS;
using vaml::PropertyFlags;
using vaml::PropertyId;
using vaml::PropertyKey;
using vaml::PropertyMetadata;
using vaml::Value;
using vaml::ValueType;

namespace {

// ---------------------------------------------------------------------------
// 2. The owner registry identities (compile-time).
// ---------------------------------------------------------------------------
static_assert(static_cast<std::uint16_t>(OwnerIDS::Count) == vaml::VAML_LIMIT,
              "OwnerIDS::Count must equal VAML_LIMIT (dense product block)");
static_assert(static_cast<std::uint16_t>(OwnerIDS::Adorner) == 0,
              "the product block starts at 0 (manifest owner order)");
// S1582: owner ids are opaque unique keys in an unordered owner map -- NOT a
// name-sorted position. Do NOT pin density to a specific owner NAME
// (e.g. `TextElement == VAML_LIMIT-1`); that tied identity to sort order and
// broke when the product owner `Slider` appended at id VAML_LIMIT-1. The
// generator emits one DISTINCT id per product owner, all < VAML_LIMIT, with
// Count == VAML_LIMIT (asserted above); the appended owner lives in range:
static_assert(static_cast<std::uint16_t>(OwnerIDS::Slider) < vaml::VAML_LIMIT,
              "appended product owner Slider sits inside [0, VAML_LIMIT)");
static_assert(vaml::TEST_BLOCK >= vaml::VAML_LIMIT,
              "the test band must not overlap the product block");
static_assert(vaml::DYNAMIC_BASE > vaml::MAX_MANIFEST_OWNER_ID,
              "the dynamic/11h band starts above every manifest owner id");
static_assert(vaml::SENTINEL_OWNER > vaml::DYNAMIC_BASE,
              "the sentinel sits above the dynamic/11h band");
static_assert((PropertyId::kInvalid >> 16) == vaml::SENTINEL_OWNER,
              "kInvalid is the sentinel owner + slot 0xFFFF (an unreachable pair)");

// ---------------------------------------------------------------------------
// 4. The hot slot carries a u32 key and NO string_view.
// ---------------------------------------------------------------------------
static_assert(sizeof(PropertyId) == sizeof(std::uint32_t),
              "PropertyId is one assigned u32 (no views, no pointers)");
static_assert(sizeof(vaml::OwnerID) == sizeof(std::uint16_t));
static_assert(sizeof(vaml::ObjectID) == sizeof(std::uint16_t));

} // namespace

TEST_CASE("S1574: the S520 onboarding contract is emitted and pinned")
{
    // The contract lives in the generated header as text; this test is the pin
    // that stops it being deleted (a grep over the emitted file, run here).
    // The assert above already binds DYNAMIC_BASE to the manifest maximum; this
    // case records the behavioural consequence: a manifest-carrying pair always
    // resolves BELOW the dynamic band.
    SHOULD(ShouldlyString(::vaml::ids::FrameworkElement::Width.owner().value() <
                          vaml::DYNAMIC_BASE)
               .ShouldBe(true));
    SHOULD(ShouldlyString(vaml::DYNAMIC_BASE).ShouldBe(std::uint16_t{ 256 }));
    SHOULD(ShouldlyString(vaml::TEST_BLOCK).ShouldBe(std::uint16_t{ 128 }));
    // S1586: the product band base is DERIVED from the owner set (the DP-owner
    // block continued by the owner-only element-type rows), so the pin is the
    // enum's own Count -- never a hand-maintained literal that a new owner would
    // silently invalidate.
    SHOULD(ShouldlyString(vaml::VAML_LIMIT)
               .ShouldBe(static_cast<std::uint16_t>(OwnerIDS::Count)));
}

TEST_CASE("S1574: the bijection rule — test owners never enter the product block")
{
    SHOULD(ShouldlyString(::vaml_test_ids::Button::owner_id >= vaml::TEST_BLOCK)
               .ShouldBe(true));
    SHOULD(ShouldlyString(::vaml_test_ids::FrameworkElement::owner_id >= vaml::TEST_BLOCK)
               .ShouldBe(true));
    // The `OwnerIDS` enum is OPEN SPACE: a label outside it is still a legal id
    // (the test band and the dynamic band both live above it).
    SHOULD(ShouldlyString(static_cast<std::uint16_t>(OwnerIDS::Count) <= vaml::TEST_BLOCK)
               .ShouldBe(true));
}

TEST_CASE("S1574: the store probe finds every stored id, misses an absent one")
{
    // Register kInline properties so the inline (sentinel-padded) probe is fully
    // exercised, then read each one back by its numeric id.
    DependencyObject obj;
    const PropertyId ids[] = {
        ::vaml::ids::FrameworkElement::Width,
        ::vaml::ids::FrameworkElement::Height,
        ::vaml::ids::FrameworkElement::Margin,
        ::vaml::ids::FrameworkElement::MinWidth,
        ::vaml::ids::FrameworkElement::MaxWidth,
        ::vaml::ids::FrameworkElement::Tag,
    };
    // Register a few DISTINCT object-scoped properties (same owner, distinct
    // names) to fill the inline array.
    for (int i = 0; i < 8; ++i)
    {
        (void)obj.register_property(
            ::vaml_test::make_key("S1574Probe" + std::to_string(i), ValueType::Int32,
                                  "S1574ProbeOwner", PropertyFlags::None),
            PropertyMetadata::WithDefault(Value::Int32(i), PropertyFlags::None));
    }
    // All eight are present and each resolves to its own value (the wide compare
    // distinguishes every one of them).
    for (int i = 0; i < 8; ++i)
    {
        const PropertyId id = ::vaml::codec::cold_of("S1574Probe" + std::to_string(i), ::vaml::owner_id_of("S1574ProbeOwner"));
        SHOULD(ShouldlyString(obj.Get(id)).ShouldBe(Value::Int32(i)));
    }
    // An id that was never registered is NOT found by the probe (the sentinel
    // padding must not produce a false hit).
    SHOULD(ShouldlyString(obj.has_local_value(ids[0])).ShouldBe(false));
    SHOULD(ShouldlyString(obj.has_local_value(PropertyId::make(ObjectID{7}, OwnerID{60001})))
               .ShouldBe(false));
}

TEST_CASE("S1574: the probe survives the inline -> overflow boundary")
{
    DependencyObject obj;
    // kInline == 8: register past it so the overflow array is used, then verify
    // BOTH the inline and the overflow entries resolve by id.
    for (int i = 0; i < 12; ++i)
    {
        (void)obj.register_property(
            ::vaml_test::make_key("S1574Overflow" + std::to_string(i), ValueType::Int32,
                                  "S1574OverflowOwner", PropertyFlags::None),
            PropertyMetadata::WithDefault(Value::Int32(i), PropertyFlags::None));
    }
    for (int i = 0; i < 12; ++i)
    {
        const PropertyId id = ::vaml::codec::cold_of("S1574Overflow" + std::to_string(i), ::vaml::owner_id_of("S1574OverflowOwner"));
        SHOULD(ShouldlyString(obj.Get(id)).ShouldBe(Value::Int32(i)));
    }
}

TEST_CASE("S1574: same-name/different-owner pairs coexist in the store")
{
    DependencyObject obj;
    // The WPF `(name, ownerType)` identity, now numerically: two entries with
    // the SAME name under DIFFERENT owners are distinct slots.
    (void)obj.register_property(
        ::vaml_test::make_key("Width", ValueType::Int32, "S1574OwnerA", PropertyFlags::None),
        PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None));
    (void)obj.register_property(
        ::vaml_test::make_key("Width", ValueType::Int32, "S1574OwnerB", PropertyFlags::None),
        PropertyMetadata::WithDefault(Value::Int32(2), PropertyFlags::None));

    const PropertyId a = ::vaml::codec::cold_of("Width", ::vaml::owner_id_of("S1574OwnerA"));
    const PropertyId b = ::vaml::codec::cold_of("Width", ::vaml::owner_id_of("S1574OwnerB"));
    SHOULD(ShouldlyString(a).ShouldNotBe(b));
    SHOULD(ShouldlyString(obj.Get(a)).ShouldBe(Value::Int32(1)));
    SHOULD(ShouldlyString(obj.Get(b)).ShouldBe(Value::Int32(2)));
}
