// S1578_6 (D1b-6, dep:S1578_1) — NUMERIC-GOVERNED: the DependencyProperty
// stores NUMBERS ONLY; a property NAME is a debug/edge artifact, never state.
//
// WPF ground truth (E:\GitRepos\wpf, read at the sprint head):
//   - `DependencyProperty.cs` stores the name as `private string _name` and the
//     declaring owner as `private Type _ownerType`, but the identity key is
//     `FromNameKey(string name, Type ownerType)` (:1043-1044) and the member
//     `OwnerType => _ownerType` (:788) — a name is a LABEL, never the lookup
//     key of the object model.
//   - The name is only ever EMITTED through `ToString()`/diagnostics.
// VAML's identity is the numeric `PropertyId` (S1574: `(owner<<16)|slot`), so
// the faithful disposition is: the DP holds `PropertyId id_` and nothing else on
// the identity axis. Concretely — DELETED from this class:
//     `std::string name_`        -> `name_id()`   (the ObjectID per-owner slot)
//     `OwnerID    ownerTypeId_`  -> `owner_type_id()` == `id_.owner()`
// and the ONE text-emitting path is the explicit cold edge
// `describe()` (canonical `Owner.Name`), which reads the generated cold tables
// (`::vaml::codec::diagnostic_owner` + `diagnostic_name`), never stored text.
//
// This TU proves, against the REAL numeric store:
//   * describe() renders the canonical `Owner.Name` for a declarer.
//   * name_id() == property_id().obj()  (the numeric name axis).
//   * owner_type_id() == property_id().owner() == owner_id_of(owner) — single
//     authority from the one stored identity field.
//   * a minted (non-manifest) pair's name is recoverable ONLY through the cold
//     seam: ::vaml::codec::find(name, owner) == property_id(), and describe()
//     reproduces the same pair — the name is never needed by, nor kept in, the
//     object model.
//   * an ALIAS-shared DP resolves through FromId and describes as its DECLARER
//     (WPF `OwnerType`/`Name` belong to the declarer — one id, many owners).
//   * the type contract: describe() returns std::string (cold, allocating) while
//     name_id()/owner_type_id()/property_id() are noexcept numeric accessors;
//     and there is NO `name()` string accessor at all (detection idiom).
//
// doctest main comes from smoke_test.cpp. This TU only declares tests.
#include "doctest/doctest.h"
#include "VamlTestDp.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyCodec.h"
#include "vaml/core/PropertyRegistry.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/Value.h"

#include <cstdint>
#include <string>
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

namespace {

PropertyMetadata int_meta(int v)
{
    return PropertyMetadata::WithDefault(Value::Int32(v), PropertyFlags::None);
}

// Detection idiom: does `T` expose a `name()` accessor? S1578_6 requires that it
// does NOT — the object model carries no string name surface.
template <class T, class = void>
struct has_name_accessor : std::false_type
{
};

template <class T>
struct has_name_accessor<T, std::void_t<decltype(std::declval<const T&>().name())>>
    : std::true_type
{
};

} // namespace

TEST_CASE("S1578_6: describe() is the explicit cold id->text edge (canonical Owner.Name)")
{
    DependencyProperty& decl =
        vaml_test::Register("S1578_6PropA", ValueType::Int32, "Control", int_meta(7));

    // The canonical dotted form, produced from the NUMERIC id at the edge.
    SHOULD(ShouldlyString(vaml_test::describe(decl)).ShouldBe(std::string("Control.S1578_6PropA")));
    // Parity with the two cold projections it composes (no second authority).
    SHOULD(ShouldlyString(vaml_test::describe(decl))
               .ShouldBe(::vaml::codec::diagnostic_owner(decl.property_id()) + "." +
                         ::vaml::codec::diagnostic_name(decl.property_id())));
}

TEST_CASE("S1578_6: the NAME axis is numeric (name_id() == property_id().obj())")
{
    DependencyProperty& decl =
        vaml_test::Register("S1578_6PropB", ValueType::Int32, "Control", int_meta(1));

    const PropertyId id = decl.property_id();
    // `_name` (string) -> numeric slot, exactly.
    SHOULD(ShouldlyString(decl.name_id().value()).ShouldBe(id.obj().value()));
    // And the slot is a live, non-sentinel ordinal within its declaring owner.
    SHOULD(ShouldlyString(id.valid()).ShouldBe(true));
}

TEST_CASE("S1578_6: the OWNER axis has a SINGLE authority (owner_type_id() == id.owner())")
{
    DependencyProperty& decl =
        vaml_test::Register("S1578_6PropC", ValueType::Int32, "FrameworkElement",
                                     int_meta(2));

    // Deleted member `ownerTypeId_` -> `id_.owner()`; no stored duplicate to drift.
    SHOULD(ShouldlyString(decl.owner_type_id() == decl.property_id().owner()).ShouldBe(true));
    SHOULD(ShouldlyString(decl.owner_type_id() == owner_id_of("FrameworkElement")).ShouldBe(true));
    // The diagnostic name projection still works (cold), and agrees.
    SHOULD(ShouldlyString(vaml_test::owner_type_name(decl)).ShouldBe(std::string("FrameworkElement")));
}

TEST_CASE("S1578_6: a non-manifest (minted) name is recoverable ONLY at the cold seam")
{
    // A pair that is not in the build-time tables: the cold seam MINTS a
    // process-stable id. The object model keeps the NUMBER; the name survives
    // only in the generated/mint cold tables.
    DependencyProperty& decl = vaml_test::Register("S1578_6MintedName", ValueType::Int32, "S1578_2Declarer", int_meta(3));

    const PropertyId id = decl.property_id();
    // The name still resolves to the SAME id through the cold seam
    // (`cold_of` is idempotent for a minted pair — it re-reads the mint table) ...
    SHOULD(ShouldlyString(::vaml::codec::cold_of("S1578_6MintedName", owner_id_of("S1578_2Declarer")))
               .ShouldBe(id));
    // ... and the cold edge reproduces the pair the object model never stored.
    SHOULD(ShouldlyString(vaml_test::describe(decl)).ShouldBe(std::string("S1578_2Declarer.S1578_6MintedName")));
    // `find` is the MANIFEST-ONLY table probe (never mints, never scans the mint
    // table): a dynamically minted pair is absent from it, and an unknown name is
    // the invalid token — the cold seam never invents an id.
    SHOULD(ShouldlyString(::vaml::codec::find("S1578_6MintedName", owner_id_of("S1578_2Declarer")))
               .ShouldBe(PropertyId{}));
    SHOULD(ShouldlyString(::vaml::codec::find("S1578_6NotRegistered", owner_id_of("S1578_2Declarer")))
               .ShouldBe(PropertyId{}));
}

TEST_CASE("S1578_6: an alias-shared DP describes as its DECLARER (one id, many owners)")
{
    DependencyProperty& decl = vaml_test::Register("S1578_6PropAlias", ValueType::Int32, "S1578_2Declarer", int_meta(4));
    decl.AddOwner(owner_id_of("S1578_2Secondary"), int_meta(5));

    // The secondary pair shares the declarer's numeric id ...
    const PropertyId aliasId =
        ::vaml::codec::cold_of("S1578_6PropAlias", owner_id_of("S1578_2Secondary"));
    SHOULD(ShouldlyString(aliasId).ShouldBe(decl.property_id()));

    // ... so the numeric object-model lookup reaches the DECLARER node, whose
    // stored identity (and therefore its describe()/owner) stays the declarer's.
    const DependencyProperty* const found = DependencyProperty::FromId(aliasId);
    REQUIRE(found != nullptr);
    SHOULD(ShouldlyString(found == &decl).ShouldBe(true));
    SHOULD(ShouldlyString(found->owner_type_id() == owner_id_of("S1578_2Declarer")).ShouldBe(true));
    SHOULD(ShouldlyString(vaml_test::describe(*found)).ShouldBe(std::string("S1578_2Declarer.S1578_6PropAlias")));
}

TEST_CASE("S1578_6: the storage/type contract — numbers only, no name() accessor")
{
    // NO string accessor on the object model (the name is an edge artifact).
    static_assert(!has_name_accessor<DependencyProperty>::value,
                  "S1578_6: DependencyProperty must NOT expose name() — the name axis is "
                  "numeric (name_id()); text only at the describe() edge");
    // The three identity accessors are numeric and noexcept.
    static_assert(std::is_same_v<decltype(std::declval<const DependencyProperty&>().name_id()),
                                 ObjectID>,
                  "name_id() must return the numeric ObjectID slot");
    static_assert(noexcept(std::declval<const DependencyProperty&>().name_id()),
                  "name_id() must be noexcept (a masked field read)");
    static_assert(std::is_same_v<decltype(std::declval<const DependencyProperty&>().owner_type_id()),
                                 OwnerID>,
                  "owner_type_id() must return the numeric OwnerID");
    static_assert(noexcept(std::declval<const DependencyProperty&>().owner_type_id()),
                  "owner_type_id() must be noexcept (id_.owner())");
    static_assert(noexcept(std::declval<const DependencyProperty&>().property_id()),
                  "property_id() must be noexcept (the stored id)");
    // describe() is the COLD edge: it allocates, so it is deliberately NOT noexcept
    // — and it lives on the CODEC (the one id->text authority), not on the DP:
    // the object model exposes no text edge at all.
    static_assert(std::is_same_v<decltype(::vaml::codec::diagnostic_name(std::declval<PropertyId>())),
                                 std::string>,
                  "the cold name edge must return std::string (the explicit id->text seam)");
    static_assert(!noexcept(::vaml::codec::diagnostic_name(std::declval<PropertyId>())),
                  "the cold name edge must NOT be noexcept — it is the allocating text seam");
    static_assert(std::is_same_v<decltype(::vaml::codec::diagnostic_owner(std::declval<PropertyId>())),
                                 std::string>,
                  "the cold owner edge must return std::string");
    // ... while every decode of a stored id is noexcept (pure table reads).
    static_assert(noexcept(::vaml::codec::property_names(std::declval<PropertyId>())),
                  "property_names() must be noexcept (the committed/minted table decode)");

    SHOULD(ShouldlyString(true).ShouldBe(true)); // keep the case non-empty
}
