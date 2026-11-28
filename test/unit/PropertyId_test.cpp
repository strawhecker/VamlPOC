// S1574 (dep:S1573_1) — PropertyId tests: the NUMERIC id contract.
//
// What this file proves (the numeric rewire):
//   - the id is ONE assigned u32 composed only by
//     `make(ObjectID, OwnerID)` == `(owner << 16) | slot16`;
//   - property identity is still the composite `(name, ownerType)` PAIR (WPF
//     `DependencyProperty.FromNameKey(name, ownerType)`): a same-name /
//     different-owner pair is a DISTINCT id, now disambiguated NUMERICALLY
//     (same slot, different owner) with no string comparison anywhere;
//   - `PropertyId::of(name, owner)` and `.name()` are GONE; the string seam is
//     COLD (`cold_of` / `find` / `diagnostic_name`) and is exercised here;
//   - `Width|Button` is RE-HOMED, not deleted: `Button` does not own `Width`
//     (it is registered on FrameworkElement — src/core/src/FrameworkElement.cpp),
//     so the registry-mechanics coverage moves to the `Button` test
//     owner and the product truth is asserted separately. No `Button::Width`
//     constant is ever emitted, and NO line of the coverage is dropped.
//
// doctest's main comes from smoke_test.cpp (DO doctest IMPLEMENT_WITH_MAIN).
// This TU only declares tests — must NOT re-define implementation.
#include "generated/TestPropertyIds.h"

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"       // S036_2 StringMaker + S036_4 operator<<
#include <vaml/assert/Shouldly.h>         // ShouldlyString / ShouldThrow (SHOULD seam, S036_1)

#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyRegistry.h"

#include <cstdint>
#include <string>

using vaml::ObjectID;
using vaml::OwnerID;
using vaml::PropertyFlags;
using vaml::PropertyId;
using vaml::PropertyKey;
using vaml::PropertyRegistry;
using vaml::ValueType;
using vaml::test::ShouldThrow;

namespace {

// --- Compile-time proof: `make(ObjectID, OwnerID)` is a constant expression.
static_assert(PropertyId::make(ObjectID{7}, OwnerID{3}).raw() == ((3u << 16) | 7u),
              "make() composes (owner << 16) | slot16");
static_assert(PropertyId::make(ObjectID{7}, OwnerID{3}).obj() == ObjectID{7});
static_assert(PropertyId::make(ObjectID{7}, OwnerID{3}).owner() == OwnerID{3});

// The (name, ownerType) disambiguation, in NUMERIC form: the same slot under a
// different owner is a DIFFERENT id (Slider.Orientation vs StackPanel.Orientation).
static_assert(PropertyId::make(ObjectID{0}, OwnerID{1}) !=
              PropertyId::make(ObjectID{0}, OwnerID{2}));
// ... and the same owner under a different slot is a different id.
static_assert(PropertyId::make(ObjectID{0}, OwnerID{1}) !=
              PropertyId::make(ObjectID{1}, OwnerID{1}));
// The default id is the invalid token; a live pair is never kInvalid.
static_assert(PropertyId{}.valid() == false);
static_assert(PropertyId{}.raw() == PropertyId::kInvalid);
static_assert(PropertyId::make(ObjectID{0}, OwnerID{0}).valid());

// --- The emitted ids ARE the assigned manifest raws (numeric contract) -----
static_assert(::vaml_test_ids::Button::Width.valid());
static_assert(::vaml_test_ids::Button::Width == ::vaml_test_ids::Button::Width);
static_assert(::vaml_test_ids::Button::Width != ::vaml_test_ids::Button::Height);
static_assert(::vaml_test_ids::Button::A == ::vaml_test_ids::Button::A);
static_assert(::vaml_test_ids::Button::A != ::vaml_test_ids::Button::B);

// --- The composite-per-owner distinctness proofs, numerically --------------
static_assert(::vaml::ids::StackPanel::Orientation ==
              ::vaml::ids::StackPanel::Orientation);
static_assert(::vaml::ids::StackPanel::Orientation !=
              ::vaml_test_ids::Slider::Orientation,
              "same slot, different owner -> distinct id");
static_assert(::vaml::ids::StackPanel::Orientation.owner() ==
              OwnerID{static_cast<std::uint16_t>(::vaml::OwnerIDS::StackPanel)});
static_assert(::vaml_test_ids::Button::Width.owner() ==
              OwnerID{static_cast<std::uint16_t>(::vaml_test_ids::Button::owner_id)});

// --- Global-namespace owner vs namespaced owner are DISTINCT scopes ---------
// C++ has a genuine global namespace (C# does not): `::Foo` is a real
// ownership scope distinct from `Foo`, so the same name under each is
// a DISTINCT id. (`GlobalFoo` is the emitted C++ struct for the global scope.)
static_assert(::vaml_test_ids::GlobalFoo::Foo != ::vaml_test_ids::Foo::Foo_,
              "a global-namespace owner is a different scope from a namespaced one");

// --- Width|Button is RE-HOMED: Button does NOT own Width -------------------
// The product truth (src/core/src/FrameworkElement.cpp registers Width on
// FrameworkElement) and the re-homed registry-mechanics pair are DISTINCT ids.
static_assert(::vaml::ids::FrameworkElement::Width != ::vaml_test_ids::Button::Width,
              "FrameworkElement.Width is not Button.Width");

PropertyKey make_key(const std::string& name, ValueType type = ValueType::Int32,
                     const std::string& owner = "vaml_test::Button",
                     PropertyFlags flags = PropertyFlags::None)
{
    return PropertyKey(name, type, owner, flags);
}

} // namespace

TEST_CASE("S1574 PropertyId: the id is the numeric (owner, slot) pair")
{
    const PropertyId id = ::vaml_test_ids::Button::Width;
    SHOULD(ShouldlyString(id.valid()).ShouldBe(true));
    SHOULD(ShouldlyString(id.raw()).ShouldBe((id.owner().value() << 16) | id.obj().value()));
    SHOULD(ShouldlyString(id).ShouldBe(::vaml_test_ids::Button::Width));
}

TEST_CASE("S1574 PropertyId: equality is numeric; the default id is invalid")
{
    SHOULD(ShouldlyString(::vaml_test_ids::Button::Width)
               .ShouldBe(::vaml_test_ids::Button::Width));
    SHOULD(ShouldlyString(::vaml_test_ids::Button::Width)
               .ShouldNotBe(::vaml_test_ids::Button::Height));
    SHOULD(ShouldlyString(::vaml_test_ids::Button::Width)
               .ShouldNotBe(::vaml_test_ids::Panel::Width));

    const PropertyId def;
    SHOULD(ShouldlyString(def.valid()).ShouldNotBe(true));
    SHOULD(ShouldlyString(def).ShouldNotBe(::vaml_test_ids::Button::Width));
    SHOULD(ShouldlyString(def).ShouldBe(PropertyId{}));
}

TEST_CASE("S1574 PropertyId: std::hash is the identity on the assigned id")
{
    const std::hash<PropertyId> h;
    SHOULD(ShouldlyString(h(::vaml_test_ids::Button::Width))
               .ShouldBe(h(::vaml_test_ids::Button::Width)));
    SHOULD(ShouldlyString(h(PropertyId{})).ShouldBe(h(PropertyId{})));
    SHOULD(ShouldlyString(h(::vaml_test_ids::Button::Width))
               .ShouldNotBe(h(::vaml_test_ids::Button::Height)));
}

TEST_CASE("S1574 PropertyId: the COLD seam resolves (name, owner) -> the emitted id")
{
    // A pair the manifest carries resolves to EXACTLY its emitted constant —
    // the cold table and the constexpr constant agree.
    SHOULD(ShouldlyString(PropertyId::cold_of("Width", ::vaml::owner_id_of("vaml_test::Button")))
               .ShouldBe(::vaml_test_ids::Button::Width));
    SHOULD(ShouldlyString(PropertyId::cold_of("Width", ::vaml::owner_id_of("FrameworkElement")))
               .ShouldBe(::vaml::ids::FrameworkElement::Width));

    // The (name, ownerType) identity survives the cold seam: same name,
    // different owner -> distinct ids; same owner, different name -> distinct.
    SHOULD(ShouldlyString(PropertyId::cold_of("Width", ::vaml::owner_id_of("vaml_test::Button")))
               .ShouldNotBe(PropertyId::cold_of("Width", ::vaml::owner_id_of("Panel"))));
    SHOULD(ShouldlyString(PropertyId::cold_of("Width", ::vaml::owner_id_of("vaml_test::Button")))
               .ShouldNotBe(PropertyId::cold_of("Height", ::vaml::owner_id_of("vaml_test::Button"))));

    // Stable across calls (the mint, when used, is process-stable).
    SHOULD(ShouldlyString(PropertyId::cold_of("Width", ::vaml::owner_id_of("vaml_test::Button")))
               .ShouldBe(PropertyId::cold_of("Width", ::vaml::owner_id_of("vaml_test::Button"))));
}

TEST_CASE("S1574 PropertyId: find() is a lookup that never mints")
{
    SHOULD(ShouldlyString(PropertyId::find("Width", ::vaml::owner_id_of("FrameworkElement")))
               .ShouldBe(::vaml::ids::FrameworkElement::Width));
    // A pair outside the manifest is NOT found (no minting on this seam).
    SHOULD(ShouldlyString(PropertyId::find("NoSuchPairXYZ", ::vaml::owner_id_of("NoSuchOwnerXYZ")).valid())
               .ShouldNotBe(true));
    // ... and the invalid token is what it returns.
    SHOULD(ShouldlyString(PropertyId::find("NoSuchPairXYZ", ::vaml::owner_id_of("NoSuchOwnerXYZ")).raw())
               .ShouldBe(PropertyId::kInvalid));
}

TEST_CASE("S1574 PropertyId: the dynamic mint mints a SLOT, never an owner (S1578_1)")
{
    // S1578_1 (D1b-1): a pair the manifest does not carry mints a process-stable
    // SLOT. The OWNER is NEVER fabricated — it is the resolved numeric OwnerID
    // (the owner axis is numeric; owner_id_of fails closed, no runtime owner
    // minting). So the minted id's owner EQUALS the resolved owner id.
    const vaml::OwnerID owner = ::vaml::owner_id_of("MintedOwner_s1574");
    const PropertyId minted = PropertyId::cold_of("MintedProperty_s1574", owner);
    SHOULD(ShouldlyString(minted.valid()).ShouldBe(true));
    SHOULD(ShouldlyString(minted.owner().value()).ShouldBe(owner.value()));
    // Process-stable.
    SHOULD(ShouldlyString(PropertyId::cold_of("MintedProperty_s1574", owner))
               .ShouldBe(minted));
}

TEST_CASE("S1574 PropertyId: diagnostics are COLD and never throw")
{
    SHOULD(ShouldlyString(PropertyId::diagnostic_name(::vaml::ids::FrameworkElement::Width))
               .ShouldBe(std::string("Width")));
    SHOULD(ShouldlyString(PropertyId::diagnostic_owner(::vaml::ids::FrameworkElement::Width))
               .ShouldBe(std::string("FrameworkElement")));
    // An unknown id yields a stable placeholder, not a throw.
    SHOULD(ShouldlyString(PropertyId::diagnostic_name(PropertyId{}))
               .ShouldBe(std::string("<invalid>")));
    SHOULD(ShouldlyString(PropertyId::diagnostic_owner(
                   PropertyId::make(ObjectID{1}, OwnerID{60000})))
               .ShouldBe(std::string("<unknown:0xEA600001>")));
}

TEST_CASE("S1574 PropertyId: test-block ids never alias product ids")
{
    // The bijection rule: a test pair may never carry a product owner id.
    SHOULD(ShouldlyString(::vaml_test_ids::Button::owner_id >= ::vaml::TEST_BLOCK)
               .ShouldBe(true));
    SHOULD(ShouldlyString(::vaml::VAML_LIMIT <= ::vaml::TEST_BLOCK).ShouldBe(true));
    SHOULD(ShouldlyString(::vaml_test_ids::Button::Width)
               .ShouldNotBe(::vaml::ids::FrameworkElement::Width));
}

TEST_CASE("S1574/S801 PropertyId: registry id_of/try_id round the composite store")
{
    PropertyRegistry reg;
    (void)reg.register_key(make_key("Width"));

    SHOULD(ShouldlyString(reg.id_of("Width", ::vaml::owner_id_of("vaml_test::Button")))
               .ShouldBe(::vaml_test_ids::Button::Width));
    SHOULD(ShouldlyString(reg.try_id("Width", ::vaml::owner_id_of("vaml_test::Button")))
               .ShouldBe(::vaml_test_ids::Button::Width));

    // S1574: the NUMERIC lookup on the registry reaches the same stored key.
    const PropertyKey* byId = reg.try_find(::vaml_test_ids::Button::Width);
    SHOULD(ShouldlyString(byId != nullptr).ShouldBe(true));
    SHOULD(ShouldlyString(byId->name()).ShouldBe(std::string("Width")));
    SHOULD(ShouldlyString(reg.try_find(::vaml_test_ids::Button::Height) == nullptr)
               .ShouldBe(true));
}

TEST_CASE("S1574/S801 PropertyId: id_of/try_id on an unregistered pair")
{
    PropertyRegistry reg;
    (void)reg.register_key(make_key("Width"));

    SHOULD(ShouldThrow<vaml::PropertyNotFound>(
        [&] { (void)reg.id_of("Missing", ::vaml::owner_id_of("vaml_test::Button")); }));
    SHOULD(ShouldlyString(reg.try_id("Missing", ::vaml::owner_id_of("vaml_test::Button")).valid())
               .ShouldNotBe(true));

    // A registered NAME under a different owner is a distinct (absent) pair.
    SHOULD(ShouldThrow<vaml::PropertyNotFound>(
        [&] { (void)reg.id_of("Width", ::vaml::owner_id_of("vaml_test::Panel")); }));
    SHOULD(ShouldlyString(reg.try_id("Width", ::vaml::owner_id_of("vaml_test::Panel")).valid())
               .ShouldNotBe(true));

    PropertyRegistry empty;
    SHOULD(ShouldThrow<vaml::PropertyNotFound>(
        [&] { (void)empty.id_of("Anything", ::vaml::owner_id_of("NoSuchOwnerXYZ")); }));
    SHOULD(ShouldlyString(empty.try_id("Anything", ::vaml::owner_id_of("NoSuchOwnerXYZ")).valid())
               .ShouldNotBe(true));
}

TEST_CASE("S1574 PropertyId: same-name/different-owner coexistence (registry-mechanics)")
{
    // The `Width|Button` coverage is PRESERVED, re-homed: the registry still
    // registers and distinguishes a same-name pair under two owners.
    PropertyRegistry reg;
    (void)reg.register_key(make_key("Width", ValueType::Int32, "vaml_test::Button"));
    (void)reg.register_key(make_key("Width", ValueType::Int32, "vaml_test::Panel"));

    SHOULD(ShouldlyString(reg.id_of("Width", ::vaml::owner_id_of("vaml_test::Button")))
               .ShouldNotBe(reg.id_of("Width", ::vaml::owner_id_of("vaml_test::Panel"))));
    SHOULD(ShouldlyString(reg.size()).ShouldBe(std::size_t{2}));

    // Re-registering the SAME pair is the only duplicate signal.
    SHOULD(ShouldThrow<vaml::PropertyAlreadyRegistered>(
        [&] { (void)reg.register_key(make_key("Width", ValueType::Int32, "vaml_test::Button")); }));
    SHOULD(ShouldlyString(reg.size()).ShouldBe(std::size_t{2}));
}
