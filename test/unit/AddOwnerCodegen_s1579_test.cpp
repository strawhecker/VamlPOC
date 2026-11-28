// S1579 (dep:S1578_6, Sprint 11dg) — D3 CODEGEN CLOSURE: secondary -> declarer
// raw, ordered aliases (declarer-first), the runtime AddOwner binding table, and
// ONE source / ONE authority.
//
// WPF GROUND TRUTH (E:\GitRepos\wpf, DependencyProperty.cs):
//   * `AddOwner(Type ownerType, PropertyMetadata)` :742-772 — pair-precheck
//     (:754-757, throws PropertyAlreadyRegistered) -> `OverrideMetadata` (:761-764,
//     validation + Merge + Seal) -> `PropertyFromName[key] = this` (:766-769).
//   * `AddOwner(Type ownerType)` :730-734 — forwards a NULL metadata, so the :761
//     override is SKIPPED. The metadata PRESENCE bit is therefore PER CALL SITE.
//   * `GetUniqueGlobalIndex` in the ctor :1050-1064 — ONE index per DP, so an
//     alias pair contributes NO second id and NO second slot.
//   * `FromNameKey(name, ownerType)` :1022-1046 — identity is the composite pair,
//     so the alias pair resolves on its own terms.
//
// WHAT THIS TU PROVES (row enumeration, never a sample):
//   1. the emitted alias table and the emitted runtime binding table have EQUAL
//      censuses — they come out of the SAME `assign_addowner` pass;
//   2. for EVERY committed alias row: `codec::alias_property_id` == its id ==
//      `PropertyId::cold_of` == `PropertyId::find`, and decoding that id reports
//      the DECLARER's (owner, name) — one id, many pairs;
//   3. probing an unknown pair mints NOTHING and writes no registry row (the
//      S1577 `detail::bind_alias_id` pre-bind is DEMOLISHED: the committed tables
//      are the SOLE alias authority);
//   4. the TEST fixture proves the assignment + anchors NON-VACUOUSLY while the
//      production rows are collisions/untranslated (compile-time `static_assert`s
//      in the generated inc; runtime agreement with the manifest here) and does
//      NOT leak into the production tables (CHECK-FIX-STRUCT's scope, D12/N6);
//   5. the runtime apply engine reproduces BOTH WPF overloads per row
//      (`supplied` -> the secondary's metadata is overridden; `none` -> it still
//      walks up to the declarer's), is IDEMPOTENT, COUNTS an unregistered
//      declarer (startup order is never load-bearing), THROWS on a genuine
//      collision (WPF :754-757) and treats a metadata-presence MISMATCH as a hard
//      error — never a silent downgrade.
//
// ZERO new locks (ADR-018). NO MINIMAL REAL.
#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "generated/TestPropertyIds.h" // vaml_test_ids::* (the fixture anchors)

#include <vaml/core/DependencyProperty.h>
#include <vaml/core/PropertyAddOwnerBindings.h>
#include <vaml/core/PropertyCodec.h>
#include <vaml/core/PropertyId.h>
#include <vaml/core/PropertyKey.h>
#include <vaml/core/PropertyMetadata.h>
#include <vaml/core/PropertyRegistry.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

// The emitted TEST-scope fixture (rows + the compile-time anchor closure). It is
// emitted from test/unit/generated/property_id_addowner_fixture.tsv by the SAME
// `assign_addowner` pass as the production tables.
#include "generated/PropertyIdAliasFixture.inc"

using vaml::AddOwnerBinding;
using vaml::AddOwnerMetadataFactory;
using vaml::ApplyOutcome;
using vaml::ApplyReport;
using vaml::DependencyProperty;
using vaml::MetadataPresence;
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

PropertyMetadata int_meta(std::int32_t v, PropertyFlags flags = PropertyFlags::None)
{
    return PropertyMetadata::WithDefault(Value::Int32(v), flags);
}

std::int32_t as_int(const Value& v)
{
    return v.get<std::int32_t>();
}

// --- the installed metadata CONTENT factory -------------------------------
// The codegen owns PRESENCE; the CONTENT is C++ (PropertyMetadata is move-only,
// so a table cannot carry it). This factory answers `supplied` rows only.
std::int32_t g_factory_default = 0;
bool g_factory_active = false;

std::optional<PropertyMetadata> test_factory(PropertyId declarer, OwnerID secondary)
{
    (void)declarer;
    (void)secondary;
    if (!g_factory_active)
    {
        return std::nullopt;
    }
    return int_meta(g_factory_default);
}

AddOwnerMetadataFactory install_factory(AddOwnerMetadataFactory next)
{
    return vaml::set_addowner_metadata_factory(next);
}

} // namespace

TEST_CASE("S1579: the alias table and the runtime binding table are ONE assignment")
{
    // The two tables are emitted from the SAME `assign_addowner` call, so an
    // unequal census would mean a second derivation exists. This is the
    // single-source proof's cheapest, strongest form.
    SHOULD(ShouldlyString(vaml::codec::alias_pair_count())
               .ShouldBe(vaml::generated_add_owner_binding_count()));

    // A zero-row table is a legal zero-length array: NO sentinel row may appear
    // (a sentinel would make `census == input rows` inexact). With rows present,
    // every enumerated row must be a real (name, secondary) pair.
    for (std::size_t i = 0; i < vaml::codec::alias_pair_count(); ++i)
    {
        const vaml::codec::AliasPair row = vaml::codec::alias_pair_at(i);
        SHOULD(ShouldlyString(row.name.empty()).ShouldBe(false));
        SHOULD(ShouldlyString(row.secondary.value() == vaml::SENTINEL_OWNER).ShouldBe(false));
    }
}

TEST_CASE("S1579: EVERY committed alias row resolves to its declarer's raw (exhaustive)")
{
    for (std::size_t i = 0; i < vaml::codec::alias_pair_count(); ++i)
    {
        const vaml::codec::AliasPair row = vaml::codec::alias_pair_at(i);

        // (a) the codec: (name, secondary) -> the DECLARER's id.
        const std::optional<PropertyId> viaCodec =
            vaml::codec::alias_property_id(row.name, row.secondary);
        REQUIRE(viaCodec.has_value());
        SHOULD(ShouldlyString(viaCodec->raw()).ShouldBe(row.id.raw()));

        // (b) the cold seam agrees with the codec, and does NOT mint a second id.
        SHOULD(ShouldlyString(PropertyId::cold_of(row.name, row.secondary).raw())
                   .ShouldBe(row.id.raw()));

        // (c) the non-minting probe agrees too (find() never mints).
        SHOULD(ShouldlyString(PropertyId::find(row.name, row.secondary).raw())
                   .ShouldBe(row.id.raw()));

        // (d) the id's textual identity belongs to the DECLARER (one id, many
        //     pairs): the alias pair's name resolves through the declarer row.
        const std::optional<vaml::codec::PropertyNames> names =
            vaml::codec::property_names(row.id);
        REQUIRE(names.has_value());
        SHOULD(ShouldlyString(names->name).ShouldBe(std::string(row.name)));

        // (e) an alias adds NO slot: the id is EXACTLY the declarer's id, so its
        //     owning owner is the declarer's — never the secondary's.
        SHOULD(ShouldlyString(row.id.owner() == row.secondary).ShouldBe(false));
    }
}

TEST_CASE("S1579: probing an unknown pair mints nothing and binds nothing")
{
    PropertyRegistry& reg = PropertyRegistry::global();
    const std::size_t before = reg.size();

    const OwnerID owner = vaml::owner_id_of("S1577DeclarerOwner");
    SHOULD(ShouldlyString(vaml::codec::alias_property_id("S1579UnseenProp", owner).has_value())
               .ShouldBe(false));
    SHOULD(ShouldlyString(PropertyId::find("S1579UnseenProp", owner).valid()).ShouldBe(false));

    // No mint, no alias write: the probe is side-effect free (the demolished
    // S1577 seam would have written the mint registry here).
    SHOULD(ShouldlyString(reg.size()).ShouldBe(before));
    SHOULD(ShouldlyString(reg.try_find("S1579UnseenProp", owner) == nullptr).ShouldBe(true));
}

TEST_CASE("S1579: the fixture assignment agrees with the manifest and does not leak")
{
    // The fixture is TEST-scope (CHECK-FIX-STRUCT, D12/N6): real test-band owners,
    // synthetic citations. Its alias anchors are proven equal to the declarer's at
    // COMPILE time by the emitted `static_assert`s; here we prove the runtime half
    // — the assigned `declarerRaw` really is the manifest raw of the declarer pair.
    SHOULD(ShouldlyString(kAliasFixtureCount).ShouldBe(2));

    for (std::size_t i = 0; i < kAliasFixtureCount; ++i)
    {
        const AliasFixtureRow& row = kAliasFixture[i];
        const OwnerID declarer{row.declarerOwner};
        const OwnerID secondary{row.secondaryOwner};

        // (a) the declarer pair is a MANIFEST pair and carries exactly `raw`
        //     (declarer-first: the alias inherits THIS value).
        const std::optional<PropertyId> declarerId =
            vaml::codec::property_id(row.name, declarer);
        REQUIRE(declarerId.has_value());
        SHOULD(ShouldlyString(declarerId->raw()).ShouldBe(row.declarerRaw));

        // (b) both WPF overloads are exercised by the fixture (N3).
        SHOULD(ShouldlyString(secondary.value() == declarer.value()).ShouldBe(false));

        // (c) the fixture does NOT leak into the production alias tables: the
        //     production authority is the committed addowner TSV only.
        SHOULD(ShouldlyString(vaml::codec::alias_property_id(row.name, secondary).has_value())
                   .ShouldBe(false));
    }

    // Both presences are represented (none AND supplied), so the engine below is
    // not a single-overload sample.
    bool saw_none = false;
    bool saw_supplied = false;
    for (std::size_t i = 0; i < kAliasFixtureCount; ++i)
    {
        saw_none = saw_none || !kAliasFixture[i].metadataSupplied;
        saw_supplied = saw_supplied || kAliasFixture[i].metadataSupplied;
    }
    SHOULD(ShouldlyString(saw_none).ShouldBe(true));
    SHOULD(ShouldlyString(saw_supplied).ShouldBe(true));
}

TEST_CASE("S1579: the apply engine reproduces BOTH AddOwner overloads, then idempotent")
{
    DependencyProperty& decl = DependencyProperty::Register(
        "S1579EngineProp", ValueType::Int32, "S1577DeclarerOwner", int_meta(3));
    const PropertyId declarerId = decl.property_id();
    const OwnerID noneOwner = vaml::owner_id_of("S1577BindOwner");
    const OwnerID metaOwner = vaml::owner_id_of("S1577SecondaryOwner");

    g_factory_default = 91;
    g_factory_active = true;
    const AddOwnerMetadataFactory previous = install_factory(&test_factory);

    const std::array<AddOwnerBinding, 2> table{{
        {declarerId.owner(), declarerId.obj(), noneOwner, MetadataPresence::none},
        {declarerId.owner(), declarerId.obj(), metaOwner, MetadataPresence::supplied},
    }};

    const ApplyReport report = vaml::apply_addowner_bindings(table);
    SHOULD(ShouldlyString(report.applied).ShouldBe(2));
    SHOULD(ShouldlyString(report.declarer_not_registered).ShouldBe(0));
    SHOULD(ShouldlyString(report.total()).ShouldBe(2));

    // A1/A3: each alias pair resolves to the SAME DP object, and to the declarer's
    // raw on the numeric axis.
    for (const auto& [secondary, secondaryName] :
         std::array<std::pair<OwnerID, std::string_view>, 2>{{
             {noneOwner, "S1577BindOwner"},
             {metaOwner, "S1577SecondaryOwner"},
         }})
    {
        // The PAIR axis is the alias axis (WPF FromName(name, ownerType) ->
        // PropertyFromName[(name, ownerType)]), so this is where the declarer DP
        // MUST be reachable from the secondary owner.
        const DependencyProperty* viaAlias =
            DependencyProperty::TryGet("S1579EngineProp", secondaryName);
        REQUIRE(viaAlias != nullptr);
        SHOULD(ShouldlyString(viaAlias == &decl).ShouldBe(true));
        SHOULD(ShouldlyString(PropertyId::cold_of("S1579EngineProp", secondary).raw())
                   .ShouldBe(declarerId.raw()));

        // ... and NO phantom second identity exists AT the alias id: one
        // DependencyProperty owns ONE GlobalIndex (DependencyProperty.cs:1050-1064),
        // so nothing may be registered under the alias raw. Re-introducing a DP
        // there would restore the exact double authority S1579 demolished.
        SHOULD(ShouldlyString(DependencyProperty::TryGet(
                                  PropertyId::make(declarerId.obj(), secondary)) == nullptr)
                   .ShouldBe(true));
    }

    // THE PER-ROW PRESENCE PROOF (WPF :730-734 vs :761-764):
    //   `none`     -> the factory is NEVER consulted, so GetMetadata(secondary)
    //                 walks up to the DECLARER's metadata (default 3, not 91);
    //   `supplied` -> OverrideMetadata ran (Merge + Seal), default 91.
    SHOULD(ShouldlyString(as_int(decl.GetMetadata(noneOwner).defaultValue())).ShouldBe(3));
    SHOULD(ShouldlyString(as_int(decl.GetMetadata(metaOwner).defaultValue())).ShouldBe(91));

    // IDEMPOTENCE: a re-apply of an IDENTICAL pair is counted, never re-applied
    // (WPF's pair-precheck applies to a DIFFERENT DP; the same DP is a no-op).
    const ApplyReport again = vaml::apply_addowner_bindings(table);
    SHOULD(ShouldlyString(again.applied).ShouldBe(0));
    SHOULD(ShouldlyString(again.already_aliased_identical).ShouldBe(2));

    install_factory(previous);
    g_factory_active = false;
}

TEST_CASE("S1579: an unregistered declarer is COUNTED, never thrown (startup order)")
{
    // Startup ordering must never be load-bearing: the declarer may not exist yet.
    const AddOwnerBinding row{OwnerID{400}, ObjectID{0}, OwnerID{401},
                              MetadataPresence::none};
    const ApplyReport report = vaml::apply_addowner_bindings(std::span<const AddOwnerBinding>(&row, 1));
    SHOULD(ShouldlyString(report.declarer_not_registered).ShouldBe(1));
    SHOULD(ShouldlyString(report.applied).ShouldBe(0));
    SHOULD(ShouldlyString(report.total()).ShouldBe(1));
}

TEST_CASE("S1579: a pair already owned by a DIFFERENT DP THROWS (WPF :754-757)")
{
    // Two DISTINCT DPs, deliberately sharing a property NAME (a same-name /
    // different-owner pair is a DISTINCT property — the composite identity).
    DependencyProperty& first = DependencyProperty::Register(
        "S1579CollideProp", ValueType::Int32, "S1577DupDeclarer", int_meta(1));
    DependencyProperty& second = DependencyProperty::Register(
        "S1579CollideProp", ValueType::Int32, "S1577AdvDeclarer", int_meta(2));
    const OwnerID secondary = vaml::owner_id_of("S1577DupSecondary");

    // FIRST owns the alias pair.
    (void)PropertyRegistry::global().register_alias(
        PropertyKey("S1579CollideProp", ValueType::Int32, "S1577DupSecondary",
                    PropertyFlags::None, first.property_id()));
    SHOULD(ShouldlyString(PropertyId::cold_of("S1579CollideProp", secondary).raw())
               .ShouldBe(first.property_id().raw()));

    // SECOND must not be able to steal it: WPF's pair-precheck throws.
    const PropertyId secondId = second.property_id();
    const AddOwnerBinding row{secondId.owner(), secondId.obj(), secondary,
                              MetadataPresence::none};
    SHOULD(ShouldThrow<PropertyAlreadyRegistered>([&] {
        (void)vaml::apply_addowner_bindings(std::span<const AddOwnerBinding>(&row, 1));
    }));

    // ... and the registration is UNCHANGED by the rejected attempt.
    SHOULD(ShouldlyString(PropertyId::cold_of("S1579CollideProp", secondary).raw())
               .ShouldBe(first.property_id().raw()));
}

TEST_CASE("S1579: a metadata-presence MISMATCH is a hard error, never a downgrade")
{
    const OwnerID declarerOwner = vaml::owner_id_of("S1577ManifestAliasOwner");
    const OwnerID secondary = vaml::owner_id_of("S1578_2Secondary2");

    // (a) `supplied` with NO factory installed: the row was authored from
    //     AddOwner(ownerType, metadata) (:742-772); silently falling back to
    //     AddOwner(ownerType) (:730-734) would change the observable contract.
    {
        DependencyProperty& decl = DependencyProperty::Register(
            "S1579MetaNoFactory", ValueType::Int32, "S1577ManifestAliasOwner", int_meta(5));
        const PropertyId id = decl.property_id();
        const AddOwnerMetadataFactory previous = install_factory(nullptr);
        const AddOwnerBinding row{declarerOwner, id.obj(), secondary,
                                  MetadataPresence::supplied};
        SHOULD(ShouldThrow<std::logic_error>([&] {
            (void)vaml::apply_addowner_bindings(std::span<const AddOwnerBinding>(&row, 1));
        }));
        install_factory(previous);
    }

    // (b) `supplied` with a factory that supplies NOTHING: likewise a hard error.
    {
        DependencyProperty& decl = DependencyProperty::Register(
            "S1579MetaNullFactory", ValueType::Int32, "S1577ManifestAliasOwner", int_meta(6));
        const PropertyId id = decl.property_id();
        g_factory_active = false; // returns std::nullopt
        const AddOwnerMetadataFactory previous = install_factory(&test_factory);
        const AddOwnerBinding row{declarerOwner, id.obj(), secondary,
                                  MetadataPresence::supplied};
        SHOULD(ShouldThrow<std::logic_error>([&] {
            (void)vaml::apply_addowner_bindings(std::span<const AddOwnerBinding>(&row, 1));
        }));
        install_factory(previous);
    }

    // (c) `none` WITH a factory installed: the factory is simply not consulted for
    //     this row — WPF's null-metadata overload never looks at metadata, so a
    //     GLOBAL factory must not make a mixed table unapplicable (that is exactly
    //     the flaw a global on/off switch would have had).
    {
        DependencyProperty& decl = DependencyProperty::Register(
            "S1579MetaNoneWithFactory", ValueType::Int32, "S1578_2Declarer", int_meta(7));
        const PropertyId id = decl.property_id();
        g_factory_default = 55;
        g_factory_active = true;
        const AddOwnerMetadataFactory previous = install_factory(&test_factory);
        const AddOwnerBinding row{id.owner(), id.obj(), secondary, MetadataPresence::none};
        const ApplyReport report =
            vaml::apply_addowner_bindings(std::span<const AddOwnerBinding>(&row, 1));
        SHOULD(ShouldlyString(report.applied).ShouldBe(1));
        // No override was installed: the secondary still walks up to the declarer.
        SHOULD(ShouldlyString(as_int(decl.GetMetadata(secondary).defaultValue())).ShouldBe(7));
        install_factory(previous);
        g_factory_active = false;
    }
}
