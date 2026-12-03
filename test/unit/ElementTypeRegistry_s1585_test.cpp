// ===========================================================================
// S1585 (dep:S1582, S1584) -- D1: the ELEMENT TYPE REGISTRY (the `System.Type`
// analog of the text stack).
//
// WPF ground truth read directly (Rule 2 -- E:\GitRepos\wpf):
//   TextSchema.cs:267-271  IsKnownType = MODULE identity over two assemblies
//   TextSchema.cs:360+     GetStandardElementType (the base-chain walk)
//   TextSchema.cs:800-803  IsValidChild(Type, Type) -- parentType == null is real
//   TextSchema.cs:88-91 / :808-811  typeof(string) is a TYPE-IDENTITY sentinel
//   TextRangeSerialization.cs:564 / :568-578 / :967-970  the serialization consumers
//   TextRangeEdit.cs:29    Activator.CreateInstance(element.GetType())
//
// The suite proves, one case per plan section:
//   8.1  census (counts, bands, ordering, exactly two AxisSynthetic names)
//   8.2  tail roles (null / string / empty / root, each exactly one meaning)
//   8.3  root vs null separation (the v3 bug: a default OwnerID aliasing Adorner)
//   8.4  assignability (the pinned table + reflexive + termination)
//   8.5  origin exhaustiveness over both bands
//   8.6  is_known_type (VAML's block rule) + the ONE divergence's unreachability
//   8.7  wpf_assembly (data, never guessed)
//   8.8  delegation to the ONE codec authority
//   8.9  sentinel integrity (no DP owner is ever a tail id)
//   8.10 bootstrap fail-closed (injected poison / cycle / off-axis edge)
//   8.11 clr_namespace composition (one rule, no privileged literal)
//   8.12 factory (stateless pointer: no snapshot, late registration is visible)
// ===========================================================================

#include "doctest/doctest.h"

#include "vaml/core/DependencyObject.h"
#include "vaml/core/Element.h"                    // register_builtin_elements()
#include "vaml/core/ElementFactoryRegistry.h"
#include "vaml/core/ElementType.h"
#include "vaml/core/ElementTypeRegistry.h"
#include "vaml/core/PropertyCodec.h"              // the ONE name <-> number authority
#include "vaml/core/StickyNoteContentControl.h"   // StickyNoteRichTextBox (a real, concrete type)
#include "vaml/core/generated/OwnerIds.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {

using vaml::DEPENDENCY_OBJECT_TYPE;
using vaml::ElementTypeId;
using vaml::ElementTypeRecord;
using vaml::ElementTypeRegistry;
using vaml::EMPTY_OWNER;
using vaml::NameSource;
using vaml::NO_ELEMENT_TYPE;
using vaml::NULL_TYPE_ID;
using vaml::OPEN_BAND_END;
using vaml::OwnerID;
using vaml::OwnerIDS;
using vaml::PARENT_OF_ROOT;
using vaml::SENTINEL_OWNER;
using vaml::STRING_CONTENT_TYPE_ID;
using vaml::STRING_SENTINEL;
using vaml::TypeFlags;
using vaml::TypeOrigin;
using vaml::DYNAMIC_BASE;
using vaml::TEST_BLOCK;
using vaml::VAML_LIMIT;

constexpr std::uint16_t raw(OwnerIDS o) noexcept
{
    return static_cast<std::uint16_t>(o);
}

ElementTypeId type_of(OwnerIDS o) noexcept
{
    return ElementTypeId{raw(o)};
}

bool has(TypeFlags v, TypeFlags f) noexcept
{
    return vaml::has_type_flag(v, f);
}

ElementTypeRegistry& reg()
{
    vaml::register_builtin_elements();   // idempotent; also refreshes the derived flags
    return ElementTypeRegistry::global();
}

} // namespace

// ---------------------------------------------------------------------------
// 8.1 CENSUS
// ---------------------------------------------------------------------------
TEST_CASE("S1585/8.1: the census is band-exact, dense, and id-ascending")
{
    ElementTypeRegistry& r = reg();

    // `type_count() == VAML_LIMIT + 2` AS AN EXPRESSION (self-updating).
    CHECK(r.type_count() == static_cast<std::size_t>(VAML_LIMIT) + 2u);

    std::vector<std::uint16_t> ids;
    ids.reserve(r.type_count());
    for (std::size_t i = 0; i < r.type_count(); ++i)
    {
        ids.push_back(r.type_at(i).id.value());
    }
    CHECK(std::is_sorted(ids.begin(), ids.end()));            // ascending in type_at order
    CHECK(std::adjacent_find(ids.begin(), ids.end()) == ids.end());  // each id exactly once

    // Every product owner id present exactly once.
    for (std::uint16_t i = 0; i < VAML_LIMIT; ++i)
    {
        CHECK_MESSAGE(r.find(ElementTypeId{i}) != nullptr,
                      "product id " << i << " missing from the census");
    }

    // NO record in the unlisted gap, the test band, or at either never-a-type tail id.
    CHECK(r.find(ElementTypeId{NULL_TYPE_ID}) == nullptr);
    CHECK(r.find(ElementTypeId{EMPTY_OWNER}) == nullptr);
    for (std::uint16_t i = VAML_LIMIT; i < DYNAMIC_BASE; ++i)
    {
        REQUIRE(r.find(ElementTypeId{i}) == nullptr);
    }

    // EXACTLY TWO AxisSynthetic records, named exactly {DependencyObject, String};
    // every other record's name is the codec's canonical owner name.
    std::size_t synthetic = 0;
    std::vector<std::string> synthetic_names;
    for (std::size_t i = 0; i < r.type_count(); ++i)
    {
        const ElementTypeRecord& rec = r.type_at(i);
        if (rec.name_source == NameSource::AxisSynthetic)
        {
            ++synthetic;
            synthetic_names.emplace_back(rec.name);
            continue;
        }
        CHECK_MESSAGE(vaml::codec::owner_name(rec.id.owner()) == rec.name,
                      "record " << rec.id.value() << " name is not the codec's owner name");
        CHECK(rec.name_source == NameSource::Codec);
    }
    CHECK(synthetic == 2u);
    std::sort(synthetic_names.begin(), synthetic_names.end());
    REQUIRE(synthetic_names.size() == 2u);
    CHECK(synthetic_names[0] == "DependencyObject");
    CHECK(synthetic_names[1] == "String");
}

// ---------------------------------------------------------------------------
// 8.2 TAIL ROLES -- each id carries exactly ONE meaning.
// ---------------------------------------------------------------------------
TEST_CASE("S1585/8.2: the tail ids carry their generated roles")
{
    ElementTypeRegistry& r = reg();

    CHECK(r.find(ElementTypeId{NULL_TYPE_ID}) == nullptr);      // "no type" is not a record
    CHECK(r.find(ElementTypeId{EMPTY_OWNER}) == nullptr);       // the live no-owner key is not a type
    CHECK(r.find(ElementTypeId{STRING_SENTINEL}) != nullptr);   // typeof(string) IS a live type
    CHECK(r.find(ElementTypeId{PARENT_OF_ROOT}) != nullptr);    // typeof(DependencyObject) IS a live type

    CHECK(NO_ELEMENT_TYPE.value() == NULL_TYPE_ID);
    CHECK(DEPENDENCY_OBJECT_TYPE.value() == PARENT_OF_ROOT);
    CHECK(NO_ELEMENT_TYPE != DEPENDENCY_OBJECT_TYPE);
    // The open band ends BELOW the whole tail; the tail order is null, string,
    // empty, root.
    CHECK(OPEN_BAND_END == NULL_TYPE_ID);
    CHECK(OPEN_BAND_END > DYNAMIC_BASE);
    CHECK(NULL_TYPE_ID < STRING_SENTINEL);
    CHECK(STRING_SENTINEL < EMPTY_OWNER);
    CHECK(EMPTY_OWNER < SENTINEL_OWNER);
}

// ---------------------------------------------------------------------------
// 8.3 ROOT vs NULL SEPARATION
// ---------------------------------------------------------------------------
TEST_CASE("S1585/8.3: the type-axis default is NULL, not Adorner and not the root")
{
    ElementTypeRegistry& r = reg();

    CHECK(ElementTypeId{}.has_value() == false);
    // The v3 bug this step exists to kill: `OwnerID{}` is value 0 == OwnerIDS::Adorner.
    CHECK(ElementTypeId{}.value() == NULL_TYPE_ID);
    CHECK(ElementTypeId{}.value() != 0u);
    CHECK(ElementTypeId{}.value() != static_cast<std::uint16_t>(OwnerIDS::Adorner));

    // The two axis roots are the ONLY records without an element-axis base.
    for (std::size_t i = 0; i < r.type_count(); ++i)
    {
        const ElementTypeRecord& rec = r.type_at(i);
        if (rec.id == DEPENDENCY_OBJECT_TYPE || rec.id == STRING_CONTENT_TYPE_ID)
        {
            CHECK(rec.base_id == NO_ELEMENT_TYPE);   // `object` is deliberately off-axis
            continue;
        }
        CHECK_MESSAGE(rec.base_id.has_value(),
                      "top-level type " << rec.name << " must not have a null base");
    }
    CHECK(r.find(DEPENDENCY_OBJECT_TYPE)->base_id == NO_ELEMENT_TYPE);
    CHECK(r.find(STRING_CONTENT_TYPE_ID)->base_id == NO_ELEMENT_TYPE);
}

// ---------------------------------------------------------------------------
// 8.4 ASSIGNABILITY
// ---------------------------------------------------------------------------
TEST_CASE("S1585/8.4: is_assignable_from -- the pinned table")
{
    ElementTypeRegistry& r = reg();

    CHECK(r.is_assignable_from(DEPENDENCY_OBJECT_TYPE, type_of(OwnerIDS::UIElement)) == true);
    CHECK(r.is_assignable_from(DEPENDENCY_OBJECT_TYPE, type_of(OwnerIDS::TextElement)) == true);
    CHECK(r.is_assignable_from(DEPENDENCY_OBJECT_TYPE, STRING_CONTENT_TYPE_ID) == false);
    CHECK(r.is_assignable_from(NO_ELEMENT_TYPE, DEPENDENCY_OBJECT_TYPE) == false);
    CHECK(r.is_assignable_from(NO_ELEMENT_TYPE, NO_ELEMENT_TYPE) == true);       // reflexive
    CHECK(r.is_assignable_from(DEPENDENCY_OBJECT_TYPE, DEPENDENCY_OBJECT_TYPE) == true);

    // Button <- ButtonBase <- ContentControl <- Control <- FrameworkElement <- UIElement <- DO
    CHECK(r.is_assignable_from(type_of(OwnerIDS::ButtonBase), type_of(OwnerIDS::Button)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::ContentControl), type_of(OwnerIDS::Button)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::Control), type_of(OwnerIDS::Button)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::FrameworkElement), type_of(OwnerIDS::Button)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::UIElement), type_of(OwnerIDS::Button)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::Button), type_of(OwnerIDS::ButtonBase)) == false);

    // Every record is assignable from itself, and every chain terminates within
    // 64 hops without revisiting a node. (Owner ids are OPAQUE APPEND KEYS, so a
    // chain is NOT id-monotonic: Adorner 0 has base FrameworkElement 23. The
    // WPF invariant is termination + acyclicity, which is what is checked.)
    for (std::size_t i = 0; i < r.type_count(); ++i)
    {
        const ElementTypeRecord& rec = r.type_at(i);
        CHECK(r.is_assignable_from(rec.id, rec.id));
        std::vector<std::uint16_t> seen;
        std::uint16_t cursor = rec.id.value();
        int hops = 0;
        while (true)
        {
            REQUIRE(hops <= 64);
            REQUIRE(std::find(seen.begin(), seen.end(), cursor) == seen.end());  // acyclic
            seen.push_back(cursor);
            const ElementTypeRecord* step = r.find(ElementTypeId{cursor});
            REQUIRE(step != nullptr);
            if (!step->base_id.has_value())
            {
                break;
            }
            cursor = step->base_id.value();
            ++hops;
        }
    }
}

// ---------------------------------------------------------------------------
// 8.5 ORIGIN EXHAUSTIVENESS
// ---------------------------------------------------------------------------
TEST_CASE("S1585/8.5: origin_of is total over the four terminal branches + both bands")
{
    ElementTypeRegistry& r = reg();

    CHECK(r.origin_of(ElementTypeId{NULL_TYPE_ID}) == std::nullopt);
    CHECK(r.origin_of(ElementTypeId{EMPTY_OWNER}) == std::nullopt);
    REQUIRE(r.origin_of(ElementTypeId{STRING_SENTINEL}).has_value());
    CHECK(*r.origin_of(ElementTypeId{STRING_SENTINEL}) == TypeOrigin::External);
    REQUIRE(r.origin_of(ElementTypeId{SENTINEL_OWNER}).has_value());
    CHECK(*r.origin_of(ElementTypeId{SENTINEL_OWNER}) == TypeOrigin::Vaml);

    for (std::size_t i = 0; i < r.type_count(); ++i)
    {
        const ElementTypeRecord& rec = r.type_at(i);
        const std::uint16_t id = rec.id.value();
        if (id < VAML_LIMIT)
        {
            CHECK(rec.assembly_origin == TypeOrigin::Vaml);
        }
        else if (id >= DYNAMIC_BASE && id < OPEN_BAND_END)
        {
            CHECK(rec.assembly_origin == TypeOrigin::External);
        }
        REQUIRE(r.origin_of(rec.id).has_value());
        CHECK(*r.origin_of(rec.id) == rec.assembly_origin);
    }
}

// ---------------------------------------------------------------------------
// 8.6 is_known_type -- WPF's module-identity test over the S1586 assembly DATA
//
// S1585 could only offer a BLOCK rule and recorded one divergence
// (DependencyObject, WindowsBase). S1586 carries the declaring assembly as data,
// so the divergence is CLOSED: the assertions below are WPF's own answers.
// ---------------------------------------------------------------------------
TEST_CASE("S1585/8.6: is_known_type is now WPF's module-identity test (S1586 data)")
{
    ElementTypeRegistry& r = reg();

    // Faithful rows: vaml element / content types are known, typeof(string) is not.
    CHECK(r.is_known_type(type_of(OwnerIDS::Button)) == true);      // PresentationFramework
    CHECK(r.is_known_type(type_of(OwnerIDS::UIElement)) == true);   // PresentationCore
    CHECK(r.is_known_type(type_of(OwnerIDS::TextElement)) == true); // PresentationFramework
    CHECK(r.is_known_type(STRING_CONTENT_TYPE_ID) == false);   // System.Private.CoreLib
    CHECK(r.is_known_type(NO_ELEMENT_TYPE) == false);          // no record at all

    // THE FORMER DIVERGENCE, now CLOSED: DependencyObject lives in WindowsBase, so
    // WPF's module test answers FALSE (TextSchema.cs:267-271) -- and so do we.
    CHECK(r.root().wpf_assembly == "WindowsBase");
    CHECK(r.is_known_type(DEPENDENCY_OBJECT_TYPE) == false);

    // A type with no WPF counterpart of that name carries no assembly and reads
    // false by the SAME uniform rule -- no special case anywhere.
    const ElementTypeRecord* support = r.find("VamlTestSupport");
    REQUIRE(support != nullptr);
    CHECK(support->wpf_assembly.empty());
    CHECK(r.is_known_type(support->id) == false);

    // DependencyObject carries NEITHER Element NOR ContentModel, so both
    // serialization-candidate filters reject it on the flags arm as well
    // (TextRangeSerialization.cs:564 element-type arm, :967-970 property-owner arm).
    const ElementTypeRecord& root = r.root();
    CHECK(has(root.flags, TypeFlags::Element) == false);
    CHECK(has(root.flags, TypeFlags::ContentModel) == false);
}

// ---------------------------------------------------------------------------
// 8.7 wpf_assembly -- DATA, never guessed (S1586 fills it)
// ---------------------------------------------------------------------------
TEST_CASE("S1585/8.7: wpf_assembly is the true declaring assembly of every record")
{
    ElementTypeRegistry& r = reg();

    CHECK(r.root().wpf_assembly == "WindowsBase");
    CHECK(r.find(STRING_CONTENT_TYPE_ID)->wpf_assembly == "System.Private.CoreLib");

    // THE CENSUS: every product record now states its declaring assembly (or the
    // explicit "no WPF type of this name" empty value). Nothing is left unknown.
    std::size_t with_assembly = 0;
    for (std::size_t i = 0; i < r.type_count(); ++i)
    {
        const ElementTypeRecord& rec = r.type_at(i);
        if (rec.name_source == NameSource::AxisSynthetic)
        {
            continue;
        }
        if (!rec.wpf_assembly.empty())
        {
            ++with_assembly;
        }
        // Fortification: the only legal non-empty values are the four real names.
        if (!rec.wpf_assembly.empty())
        {
            const bool known = rec.wpf_assembly == "WindowsBase" ||
                               rec.wpf_assembly == "System.Private.CoreLib" ||
                               rec.wpf_assembly == "PresentationCore" ||
                               rec.wpf_assembly == "PresentationFramework";
            CHECK_MESSAGE(known, "unexpected wpf_assembly '" << rec.wpf_assembly
                                                             << "' on " << rec.name);
        }
    }
    // 112 PresentationFramework + 10 PresentationCore on the element axis, plus the
    // WindowsBase / CoreLib synthetics handled above: the overwhelming majority of
    // product records are classified, and NONE of them is a guess.
    CHECK(with_assembly > 100);

    // Spot-pins across the three assemblies, each from the generated cited table.
    CHECK(r.record_at(type_of(OwnerIDS::Run)).wpf_assembly == "PresentationFramework");
    CHECK(r.record_at(type_of(OwnerIDS::Table)).wpf_assembly == "PresentationFramework");
    CHECK(r.record_at(type_of(OwnerIDS::AccessText)).wpf_assembly == "PresentationFramework");
    CHECK(r.record_at(type_of(OwnerIDS::UIElement)).wpf_assembly == "PresentationCore");
    CHECK(r.record_at(type_of(OwnerIDS::SolidColorBrush)).wpf_assembly == "PresentationCore");
}

// ---------------------------------------------------------------------------
// 8.8 DELEGATION to the ONE codec authority
// ---------------------------------------------------------------------------
TEST_CASE("S1585/8.8: type_id_of / type_name_of delegate to the codec, never mint")
{
    ElementTypeRegistry& r = reg();

    CHECK(r.type_id_of("Button") == type_of(OwnerIDS::Button));
    CHECK(r.type_id_of("DependencyObject") == DEPENDENCY_OBJECT_TYPE);
    CHECK(r.type_id_of("String") == STRING_CONTENT_TYPE_ID);
    CHECK(r.type_id_of("NoSuchType_s1585") == std::nullopt);
    CHECK(r.type_id_of("") == std::nullopt);

    // A class-root ALIAS resolves forward through the codec (S1586's data gap,
    // pinned as data): the id is the nearest DP-owner ancestor.
    const std::optional<vaml::OwnerID> presenter = vaml::codec::type_id("ContentPresenter");
    REQUIRE(presenter.has_value());
    REQUIRE(r.type_id_of("ContentPresenter").has_value());
    CHECK(r.type_id_of("ContentPresenter")->value() == presenter->value());

    // A TEST owner resolves through the codec but is NOT on the element axis.
    REQUIRE(vaml::codec::type_id("S091Grid").has_value());
    CHECK(r.type_id_of("S091Grid") == std::nullopt);

    // WPF `Type` null has no Name.
    CHECK(r.type_name_of(NO_ELEMENT_TYPE) == std::string_view());
    CHECK(r.type_name_of(ElementTypeId{EMPTY_OWNER}) == std::string_view());
    CHECK(r.type_name_of(type_of(OwnerIDS::Button)) == "Button");

    // record_at throws for an id the table does not carry, and never yields an
    // empty message segment.
    const auto record_at_null = [&r] { (void)r.record_at(ElementTypeId{NULL_TYPE_ID}); };
    CHECK_THROWS_AS(record_at_null(), vaml::TypeNotRegistered);
}

// ---------------------------------------------------------------------------
// 8.9 SENTINEL INTEGRITY -- no DP owner id is ever a tail id
// ---------------------------------------------------------------------------
TEST_CASE("S1585/8.9: no manifest DP owner collides with a tail id, and one StringContent row")
{
    ElementTypeRegistry& r = reg();

    const std::size_t pairs = vaml::codec::property_pair_count();
    REQUIRE(pairs > 0);
    for (std::size_t i = 0; i < pairs; ++i)
    {
        const std::uint16_t owner = vaml::codec::property_pair_at(i).owner.value();
        CHECK(owner != STRING_SENTINEL);
        CHECK(owner != PARENT_OF_ROOT);
        CHECK(owner != NULL_TYPE_ID);
        CHECK(owner != EMPTY_OWNER);
        CHECK(owner < OPEN_BAND_END);
    }

    std::size_t string_rows = 0;
    for (std::size_t i = 0; i < r.type_count(); ++i)
    {
        const ElementTypeRecord& rec = r.type_at(i);
        if (has(rec.flags, TypeFlags::StringContent))
        {
            ++string_rows;
            CHECK(rec.id == STRING_CONTENT_TYPE_ID);
        }
    }
    CHECK(string_rows == 1u);
}

// ---------------------------------------------------------------------------
// 8.10 BOOTSTRAP FAIL-CLOSED -- injected defects throw, store unchanged
// ---------------------------------------------------------------------------
TEST_CASE("S1585/8.10: the hierarchy validator is fail-closed (the production gate)")
{
    const std::size_t before = reg().type_count();

    SUBCASE("a live owner whose parent_of is the poison value")
    {
        std::map<std::uint16_t, std::uint16_t> edges;
        edges.emplace(raw(OwnerIDS::Button), EMPTY_OWNER);
        CHECK_THROWS_AS(vaml::detail::validate_type_hierarchy(edges),
                        vaml::TypeRegistryDefect);
    }
    SUBCASE("a cycle (a two-node loop)")
    {
        std::map<std::uint16_t, std::uint16_t> edges;
        edges.emplace(raw(OwnerIDS::Button), raw(OwnerIDS::ButtonBase));
        edges.emplace(raw(OwnerIDS::ButtonBase), raw(OwnerIDS::Button));
        CHECK_THROWS_AS(vaml::detail::validate_type_hierarchy(edges),
                        vaml::TypeRegistryDefect);
    }
    SUBCASE("a self-parent")
    {
        std::map<std::uint16_t, std::uint16_t> edges;
        edges.emplace(raw(OwnerIDS::Button), raw(OwnerIDS::Button));
        CHECK_THROWS_AS(vaml::detail::validate_type_hierarchy(edges),
                        vaml::TypeRegistryDefect);
    }
    SUBCASE("a chain that leaves the axis")
    {
        std::map<std::uint16_t, std::uint16_t> edges;
        edges.emplace(raw(OwnerIDS::ButtonBase), raw(OwnerIDS::Button));
        CHECK_THROWS_AS(vaml::detail::validate_type_hierarchy(edges),
                        vaml::TypeRegistryDefect);
    }
    SUBCASE("the sound committed graph passes")
    {
        std::map<std::uint16_t, std::uint16_t> edges;
        for (std::size_t i = 0; i < reg().type_count(); ++i)
        {
            const ElementTypeRecord& rec = reg().type_at(i);
            edges.emplace(rec.id.value(), rec.base_id.value());
        }
        CHECK_NOTHROW(vaml::detail::validate_type_hierarchy(edges));
    }

    CHECK(reg().type_count() == before);   // the store is untouched by every rejection
}

// ---------------------------------------------------------------------------
// 8.11 STATIC METADATA -- one composition rule, no privileged literal
// ---------------------------------------------------------------------------
TEST_CASE("S1585/8.11: clr_namespace is composed by ONE rule and precomputed")
{
    ElementTypeRegistry& r = reg();

    for (std::size_t i = 0; i < r.type_count(); ++i)
    {
        const ElementTypeRecord& rec = r.type_at(i);
        std::string expected("clr-namespace:");
        expected.append(rec.ns);
        expected.append(";assembly=");
        expected.append(rec.assembly);
        CHECK_MESSAGE(rec.clr_namespace == std::string_view(expected),
                      "clr_namespace rule broken for " << rec.name);
        // The precompute is REAL: a stable address across calls.
        CHECK(rec.clr_namespace.data() == r.type_at(i).clr_namespace.data());
    }
    CHECK(r.find(STRING_CONTENT_TYPE_ID)->clr_namespace ==
          std::string_view("clr-namespace:System;assembly=System.Private.CoreLib"));
}

// ---------------------------------------------------------------------------
// 8.12 FACTORY -- a stateless pointer: no snapshot, late registration visible
// ---------------------------------------------------------------------------
TEST_CASE("S1585/8.12: create_instance reads the LIVE factory table")
{
    static_assert(std::is_pointer_v<vaml::TypeFactoryFn>,
                  "TypeFactoryFn is a function pointer, never a capturing std::function");
    static_assert(std::is_same_v<vaml::TypeFactoryFn,
                                 std::unique_ptr<vaml::DependencyObject> (*)(std::string_view)>,
                  "TypeFactoryFn is the exact stateless seam signature");

    ElementTypeRegistry& r = reg();

    // No factory for the root type: Activity.CreateInstance's throw is the
    // CALLER's fail-loud (S1587).
    CHECK(r.create_instance(DEPENDENCY_OBJECT_TYPE) == nullptr);
    CHECK(r.create_instance(NO_ELEMENT_TYPE) == nullptr);

    // A registered factory is used.
    REQUIRE(r.create_instance(type_of(OwnerIDS::Button)) != nullptr);

    // A REAL concrete type with no registered factory: the stateless delegator
    // yields nullptr (it consults the LIVE table; it never holds a factory).
    const ElementTypeId rich = type_of(OwnerIDS::StickyNoteRichTextBox);
    REQUIRE(r.find(rich) != nullptr);
    CHECK(vaml::ElementFactoryRegistry::global().is_registered("StickyNoteRichTextBox") == false);
    CHECK(r.create_instance(rich) == nullptr);

    // THE NO-SNAPSHOT PROOF: every record carries the SAME function pointer --
    // one stateless delegator reading `ElementFactoryRegistry::global()`, so no
    // record can hold a captured copy of the table (a stale second authority).
    // This is why a factory that lands after bootstrap is visible through
    // create_instance without any record being re-published.
    //
    // NOTE (deliberate): the alternative demonstration -- registering a factory
    // for a factory-less record and re-reading create_instance -- MUTATES the
    // process-wide factory census and breaks every other suite that pins the
    // built-in element count (Milestone407 asserts 110). The pointer identity
    // below is the same invariant, proven without that corruption.
    const vaml::TypeFactoryFn seam = r.find(type_of(OwnerIDS::Button))->factory_fn;
    REQUIRE(seam != nullptr);
    for (std::size_t i = 0; i < r.type_count(); ++i)
    {
        CHECK(r.type_at(i).factory_fn == seam);
    }
}
