// ===========================================================================
// S1585 (dep:S1582, S1584) -- D1: ElementTypeRegistry bodies.
//
// SOURCE OF TRUTH: the WPF C# at E:\GitRepos\wpf, cited inline. The registry is
// DERIVED, never a second table: every name is a view into the codec's generated
// static storage, every base is `parent_of(id)` from the generated owner
// hierarchy, every capability flag is computed from live data.
//
// COLD SEAM: every lookup is `const noexcept` over immutable storage; no
// allocation on the read path (the only allocation is startup registration and
// the precomputed `clr_namespace` strings). ZERO new locks (ADR-018).
// ===========================================================================

#include "vaml/core/ElementTypeRegistry.h"

#include "vaml/core/ElementFactoryRegistry.h"
#include "vaml/core/PropertyCodec.h"           // the ONE name <-> number authority
#include "vaml/core/generated/OwnerIds.h"      // parent_of / the tail ids

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace vaml {

namespace {

[[nodiscard]] std::string id_text(std::uint16_t id)
{
    char buf[16];
    std::snprintf(buf, sizeof(buf), "0x%04X", static_cast<unsigned>(id));
    return std::string(buf);
}

// THE factory seam: WPF `Activator.CreateInstance(element.GetType())`
// (TextRangeEdit.cs:29) -- but resolved through the ONE live factory table, and
// reached through a STATELESS function pointer so no record ever holds a
// snapshot of the table (a captured copy would be a second, stale authority).
[[nodiscard]] std::unique_ptr<DependencyObject> element_type_factory(std::string_view type_name)
{
    return ElementFactoryRegistry::global().try_create(type_name);
}

// Does the type's own `parent_of` chain reach TextElement? That is the DERIVED
// definition of "a node of the text content model" (TextSchema.cs:360+
// GetStandardElementType walks exactly this chain) -- no hand-maintained flag
// column exists to drift.
[[nodiscard]] bool reaches_text_element(std::uint16_t id) noexcept
{
    std::uint16_t cursor = id;
    for (int hops = 0; hops <= 64; ++hops)
    {
        if (cursor == static_cast<std::uint16_t>(OwnerIDS::TextElement))
        {
            return true;
        }
        if (cursor == PARENT_OF_ROOT || cursor == NULL_TYPE_ID || cursor == EMPTY_OWNER)
        {
            return false;
        }
        cursor = parent_of(cursor);
    }
    return false;
}

// S1587 (D2) -- the DERIVED `TypeFlags::NonMergeable`:
// WPF `TextSchema.IsNonMergeableInline` (:283) reads the INHERITED
// `TextElementEditingBehaviorAttribute` (`Attribute.GetCustomAttribute(...,
// inherit:true)`). The attribute lives on ONE of three owners:
//   Inline            IsMergeable = true   (Inline.cs:15)
//   Hyperlink         IsMergeable = false  (Hyperlink.cs:26)
//   InlineUIContainer IsMergeable = false  (InlineUIContainer.cs:19)
// `inherit:true` returns the attribute of the NEAREST such ancestor; a type
// with no attribute on its chain is mergeable (false). Walking `parent_of`
// (the adopted owner hierarchy) and stopping at the FIRST of the three owners
// reproduces that exactly, derived from the same generated data -- not a
// hand-maintained flag column.
[[nodiscard]] bool is_non_mergeable_inline_ancestor_of(std::uint16_t id) noexcept
{
    std::uint16_t cursor = id;
    for (int hops = 0; hops <= 64; ++hops)
    {
        if (cursor == static_cast<std::uint16_t>(OwnerIDS::Hyperlink) ||
            cursor == static_cast<std::uint16_t>(OwnerIDS::InlineUIContainer))
        {
            return true;
        }
        if (cursor == static_cast<std::uint16_t>(OwnerIDS::Inline))
        {
            return false; // nearest attribute-bearing ancestor is Inline (mergeable)
        }
        if (cursor == PARENT_OF_ROOT || cursor == NULL_TYPE_ID || cursor == EMPTY_OWNER)
        {
            return false; // no attribute on the chain -> mergeable
        }
        cursor = parent_of(cursor);
    }
    return false;
}

// "clr-namespace:<ns>;assembly=<assembly>" (TextRangeSerialization.cs:571). ONE
// composition rule for EVERY record -- no privileged literal (gate-proven).
[[nodiscard]] std::string compose_clr_namespace(std::string_view ns, std::string_view assembly)
{
    std::string out("clr-namespace:");
    out.append(ns);
    out.append(";assembly=");
    out.append(assembly);
    return out;
}

// ---------------------------------------------------------------------------
// S1586 -- THE WPF ASSEMBLY OF EVERY PRODUCT TYPE (the literal IsKnownType's DATA).
//
// WPF's rule is a MODULE-IDENTITY test, read directly at TextSchema.cs:267-271:
//
//     internal static bool IsKnownType(Type elementType)
//     {
//         return elementType.Module == typeof(System.Windows.Documents.TextElement).Module || // presentationframework
//             elementType.Module == typeof(System.Windows.UIElement).Module; // presentationcore
//     }
//
// A type's `Module` IS its assembly, and VAML translates all three WPF assemblies
// into ONE block, so the block tag can never answer this question. The generated
// `ElementTypeAssemblies.inc` carries the declaring assembly per type id, derived
// from the WPF source tree with the declaring `.cs` cited per row (see
// src/core/generated/element_type_wpf_assemblies.tsv). This is DATA, not a guess.
// ---------------------------------------------------------------------------
struct WpfAssemblyRow
{
    std::uint16_t id;
    const char* assembly;      // "" == `none`: no WPF type of that name exists
};

const WpfAssemblyRow kWpfAssemblies[] = {
#include "vaml/core/generated/ElementTypeAssemblies.inc"
};

[[nodiscard]] std::string_view wpf_assembly_of(std::uint16_t id) noexcept
{
    // Generated, id-ascending: a binary search over the static table, no map, no
    // allocation, no lock (the table is immutable after translation).
    const auto* begin = std::begin(kWpfAssemblies);
    const auto* end = std::end(kWpfAssemblies);
    const auto* it = std::lower_bound(
        begin, end, id,
        [](const WpfAssemblyRow& row, std::uint16_t key) { return row.id < key; });
    if (it == end || it->id != id)
    {
        return std::string_view();
    }
    return std::string_view(it->assembly);
}

} // namespace

namespace detail {

void validate_type_hierarchy(const std::map<std::uint16_t, std::uint16_t>& edges)
{
    for (const auto& edge : edges)
    {
        std::vector<std::uint16_t> seen;
        std::uint16_t cursor = edge.first;
        std::string chain = id_text(cursor);
        for (int hops = 0;; ++hops)
        {
            if (std::find(seen.begin(), seen.end(), cursor) != seen.end())
            {
                throw TypeRegistryDefect("element-type hierarchy revisits " + id_text(cursor) +
                                         " (a cycle): " + chain);
            }
            if (hops > 64)
            {
                throw TypeRegistryDefect(
                    "element-type hierarchy exceeds 64 hops from " + chain +
                    " (WPF DependencyProperty.GetMetadata's BaseType walk is bounded)");
            }
            seen.push_back(cursor);
            const auto found = edges.find(cursor);
            if (found == edges.end())
            {
                throw TypeRegistryDefect("element-type hierarchy from " + chain + " leaves the "
                                         "axis at " + id_text(cursor) + " (no record)");
            }
            const std::uint16_t base = found->second;
            if (base == NULL_TYPE_ID)
            {
                break;                       // the axis root: `object` is deliberately off-axis
            }
            if (base == PARENT_OF_ROOT)
            {
                break;                       // typeof(DependencyObject): the real hierarchy root
            }
            if (base == EMPTY_OWNER)
            {
                throw TypeRegistryDefect(
                    "element-type hierarchy from " + chain + " reached EMPTY_OWNER (the codec's "
                    "\"no explicit owner\" key / parent_of's poison value) -- a live owner's "
                    "parent_of must never be the poison");
            }
            chain.append(" -> ");
            chain.append(id_text(base));
            cursor = base;
        }
    }
}

} // namespace detail

// ---------------------------------------------------------------------------
// The store.
//
// WHY an id-ordered NODE store and not an id-sorted vector: `find` / `record_at`
// / `type_at` hand out POINTERS and REFERENCES into the store, and a registration
// that lands after a record was published must not dangle them. `std::map` is
// node-based (stable addresses) AND key-ordered, so `type_at` is the same
// ascending id walk a sorted vector would give and `find` is the same O(log n)
// binary search. The owned text store is a `std::deque` for the same reason: a
// `std::string` inside a `std::vector` would relocate (and a moved SSO string
// reallocates its buffer), invalidating every published `string_view`.
// ---------------------------------------------------------------------------
struct ElementTypeRegistry::Impl
{
    std::map<std::uint16_t, ElementTypeRecord> records;
    std::deque<std::string> owned;
    bool populated = false;
    bool synthetic_registered = false;

    [[nodiscard]] std::string_view own(std::string_view text)
    {
        owned.emplace_back(text);
        return std::string_view(owned.back());
    }
};

ElementTypeRegistry::ElementTypeRegistry() : impl_(std::make_unique<Impl>())
{
    populate();
}

ElementTypeRegistry::~ElementTypeRegistry() = default;

ElementTypeRegistry& ElementTypeRegistry::global() noexcept
{
    static ElementTypeRegistry instance;
    return instance;
}

// ---------------------------------------------------------------------------
// THE CENSUS (S1585 §5.1) -- one pass, band-exact.
//
// A codec owner row becomes a record when BOTH hold:
//   1. `codec::owner_name(row.id) == row.name` -- it is the CANONICAL owner row,
//      not one of the S1582_1' class-root ALIASES (a name, not an id, whose
//      forward target is its nearest DP-owner ancestor). Those aliases still
//      resolve through `codec::type_id`; giving them records here would
//      duplicate the ancestor's identity (the S1586 data gap, pinned as data).
//   2. `row.id` is in [0, VAML_LIMIT) (the product block, TypeOrigin::Vaml) or
//      in [DYNAMIC_BASE, OPEN_BAND_END) (the open / 11h external segment,
//      TypeOrigin::External).
// Excluded, with that rationale: [VAML_LIMIT, TEST_BLOCK) (asserted empty) and
// [TEST_BLOCK, DYNAMIC_BASE) -- test owners are test scaffolding, not WPF types.
// They remain resolvable through `codec::type_id`; this registry answers
// nullptr / nullopt for them (fail-closed). This is S1585 POLICY, stated as
// such, not a claim about the generated header.
// ---------------------------------------------------------------------------
void ElementTypeRegistry::populate()
{
    Impl& impl = *impl_;
    if (impl.populated)
    {
        return;
    }
    impl.populated = true;

    const std::size_t rows = codec::owner_pair_count();
    std::size_t product_rows = 0;
    std::size_t external_rows = 0;
    for (std::size_t i = 0; i < rows; ++i)
    {
        const codec::OwnerPair row = codec::owner_pair_at(i);
        const std::uint16_t id = row.id.value();

        // (1) canonical owner row only.
        if (codec::owner_name(row.id) != row.name)
        {
            continue;
        }
        // (2) band-exact.
        const bool product = id < VAML_LIMIT;
        const bool external = id >= DYNAMIC_BASE && id < OPEN_BAND_END;
        if (!product && !external)
        {
            continue;
        }

        ElementTypeRecord rec;
        rec.id = ElementTypeId{id};
        // NO CENSUS TRANSFORM, NO SPECIAL CASE (§5.3): `parent_of(UIElement)` IS
        // PARENT_OF_ROOT == typeof(DependencyObject), which is exactly WPF's
        // UIElement : DependencyObject. The two axis roots are fixed up below.
        rec.base_id = ElementTypeId{static_cast<std::uint16_t>(parent_of(id))};
        rec.factory_fn = nullptr;                 // filled by derive_element_flags()
        rec.assembly_origin = product ? TypeOrigin::Vaml : TypeOrigin::External;
        rec.name_source = NameSource::Codec;
        rec.flags = TypeFlags::None;
        rec.name = row.name;                      // codec-generated static storage
        rec.ns = std::string_view();              // VAML translates all three WPF
        rec.assembly = impl.own("vaml");           //   assemblies into ONE block
        rec.clr_namespace = impl.own(compose_clr_namespace(rec.ns, rec.assembly));
        rec.wpf_assembly = wpf_assembly_of(id);   // S1586: the TRUE declaring assembly
                                                  //   from the generated, cited table --
                                                  //   never a guess, never the block tag.
        impl.records.emplace(id, rec);
        if (product)
        {
            ++product_rows;
        }
        else
        {
            ++external_rows;
        }
    }

    // Fail-closed bootstrap proofs (store unchanged on throw).
    if (product_rows != static_cast<std::size_t>(VAML_LIMIT))
    {
        throw TypeRegistryDefect(
            "element-type census produced " + std::to_string(product_rows) +
            " canonical product rows, expected exactly VAML_LIMIT (" +
            std::to_string(static_cast<unsigned>(VAML_LIMIT)) +
            "): a phantom or an unlisted-gap owner leaked into the product block");
    }
    (void)external_rows;   // the open band is empty today; an 11h owner simply joins it

    // THE TWO AXIS-SYNTHETIC ROWS, then the derived flags, then the hierarchy
    // gate over the finished edge set.
    register_axis_synthetic_types();
    derive_element_flags();

    std::map<std::uint16_t, std::uint16_t> edges;
    for (const auto& entry : impl.records)
    {
        edges.emplace(entry.first, entry.second.base_id.value());
    }
    detail::validate_type_hierarchy(edges);
}

// ---------------------------------------------------------------------------
// THE TWO AXIS-SYNTHETIC ROWS (§5.2).
//
//   root row      : id PARENT_OF_ROOT (0xFFFF) == typeof(DependencyObject);
//                   base NULL_TYPE_ID (`object` is off-axis); origin Vaml;
//                   wpf_assembly "WindowsBase" (this is the DATA that explains
//                   WPF's IsKnownType answer false -- TextSchema.cs:267-271
//                   compares Module identity against TextElement/UIElement).
//   sentinel row  : id STRING_SENTINEL (0xFFFD) == typeof(string); base
//                   NULL_TYPE_ID; origin External (System.Private.CoreLib is not
//                   a vaml / PC / PF type -- so `IsKnownType(typeof(string))`
//                   reads false from DATA by the same uniform rule);
//                   flags StringContent; clr-namespace:System;assembly=...
// ---------------------------------------------------------------------------
void ElementTypeRegistry::register_axis_synthetic_types()
{
    Impl& impl = *impl_;
    if (impl.synthetic_registered)
    {
        throw TypeRegistryDefect("register_axis_synthetic_types: the axis-synthetic rows are "
                                 "already registered -- a second registration would be a second "
                                 "authority over typeof(DependencyObject) / typeof(string)");
    }
    impl.synthetic_registered = true;

    // typeof(DependencyObject) -- the hierarchy root terminator.
    {
        ElementTypeRecord rec;
        rec.id = DEPENDENCY_OBJECT_TYPE;
        rec.base_id = NO_ELEMENT_TYPE;                     // DependencyObject : object
        rec.factory_fn = nullptr;
        rec.assembly_origin = TypeOrigin::Vaml;
        rec.name_source = NameSource::AxisSynthetic;
        rec.flags = TypeFlags::None;                       // neither Element nor ContentModel:
                                                           //   that is what makes the one
                                                           //   is_known_type divergence
                                                           //   UNREACHABLE for both
                                                           //   serialization consumers (§5.5)
        rec.name = impl.own("DependencyObject");
        rec.ns = std::string_view();
        rec.assembly = impl.own("vaml");
        rec.clr_namespace = impl.own(compose_clr_namespace(rec.ns, rec.assembly));
        rec.wpf_assembly = impl.own("WindowsBase");
        impl.records.emplace(rec.id.value(), rec);
    }

    // typeof(string) -- the ONE text-content sentinel.
    {
        ElementTypeRecord rec;
        rec.id = STRING_CONTENT_TYPE_ID;
        rec.base_id = NO_ELEMENT_TYPE;                     // System.String : object
        rec.factory_fn = nullptr;
        rec.assembly_origin = TypeOrigin::External;
        rec.name_source = NameSource::AxisSynthetic;
        rec.flags = TypeFlags::StringContent;
        rec.name = impl.own("String");
        rec.ns = impl.own("System");
        rec.assembly = impl.own("System.Private.CoreLib");
        rec.clr_namespace = impl.own(compose_clr_namespace(rec.ns, rec.assembly));
        rec.wpf_assembly = impl.own("System.Private.CoreLib");
        impl.records.emplace(rec.id.value(), rec);
    }
}

// ---------------------------------------------------------------------------
// DERIVED FLAGS (§11.7): `Element` from the live factory census, `ContentModel`
// from the `parent_of` chain reaching TextElement, `StringContent` preserved on
// the one reserved row. No hand-maintained flag column exists.
// ---------------------------------------------------------------------------
void ElementTypeRegistry::derive_element_flags() noexcept
{
    for (auto& entry : impl_->records)
    {
        ElementTypeRecord& rec = entry.second;
        TypeFlags flags = has_type_flag(rec.flags, TypeFlags::StringContent)
                              ? TypeFlags::StringContent
                              : TypeFlags::None;
        // The seam is a STATELESS delegator, so it is stored on EVERY record: a
        // factory that lands after bootstrap is visible through create_instance
        // (a stored nullptr would be a snapshot of "no factory today").
        rec.factory_fn = &element_type_factory;
        if (rec.name_source != NameSource::AxisSynthetic &&
            ElementFactoryRegistry::global().is_registered(rec.name))
        {
            flags = flags | TypeFlags::Element;
        }
        if (rec.id.value() != static_cast<std::uint16_t>(STRING_SENTINEL) &&
            reaches_text_element(rec.id.value()))
        {
            flags = flags | TypeFlags::ContentModel;
        }
        // S1587 D2: the inherited TextElementEditingBehaviorAttribute, derived
        // from the parent_of chain (Hyperlink / InlineUIContainer are
        // NonMergeable; everything under Inline is mergeable).
        if (is_non_mergeable_inline_ancestor_of(rec.id.value()))
        {
            flags = flags | TypeFlags::NonMergeable;
        }
        rec.flags = flags;
    }
}

// ---------------------------------------------------------------------------
// register_type -- fail-closed (§5.8). Throws TypeRegistryDefect and leaves the
// store UNCHANGED for: a name the codec does not carry canonically; an id in the
// reserved tail; an id in the test band; an id in the unlisted gap; a
// caller-supplied origin contradicting the id's band; a duplicate id.
// ---------------------------------------------------------------------------
void ElementTypeRegistry::register_type(std::string_view name, TypeOrigin origin,
                                       std::string_view ns, std::string_view assembly)
{
    const std::optional<OwnerID> codec_id = codec::type_id(name);
    if (!codec_id)
    {
        throw TypeRegistryDefect("register_type: '" + std::string(name) +
                                 "' names no codec type (a phantom type is forbidden: a type "
                                 "must name a real C++ class in the type tree)");
    }
    const std::uint16_t id = codec_id->value();
    if (codec::owner_name(*codec_id) != name)
    {
        // The codec resolved a class-root ALIAS forward to its nearest DP-owner
        // ancestor. Registering it would duplicate the ancestor's identity.
        throw TypeRegistryDefect("register_type: '" + std::string(name) +
                                 "' is a codec class-root alias, not a canonical type id");
    }
    if (id < VAML_LIMIT)
    {
        if (origin != TypeOrigin::Vaml)
        {
            throw TypeRegistryDefect("register_type: '" + std::string(name) + "' (id " +
                                     id_text(id) +
                                     ") sits in the product block but was declared External");
        }
    }
    else if (id >= DYNAMIC_BASE && id < OPEN_BAND_END)
    {
        if (origin != TypeOrigin::External)
        {
            throw TypeRegistryDefect("register_type: '" + std::string(name) + "' (id " +
                                     id_text(id) +
                                     ") sits in the open band but was declared Vaml");
        }
    }
    else
    {
        throw TypeRegistryDefect("register_type: '" + std::string(name) + "' (id " +
                                 id_text(id) +
                                 ") is not in a registrable band: [VAML_LIMIT, TEST_BLOCK) is "
                                 "the unlisted gap, [TEST_BLOCK, DYNAMIC_BASE) is test "
                                 "scaffolding, and [OPEN_BAND_END, ...] is the reserved tail");
    }

    Impl& impl = *impl_;
    if (impl.records.find(id) != impl.records.end())
    {
        throw TypeRegistryDefect("register_type: id " + id_text(id) + " ('" +
                                 std::string(name) + "') is already registered");
    }

    // Validate the chain BEFORE owning any text or publishing, so a defect
    // leaves the store (and its owned storage) untouched.
    const std::uint16_t base_id = static_cast<std::uint16_t>(parent_of(id));
    std::map<std::uint16_t, std::uint16_t> edges;
    for (const auto& entry : impl.records)
    {
        edges.emplace(entry.first, entry.second.base_id.value());
    }
    edges.emplace(id, base_id);
    detail::validate_type_hierarchy(edges);

    ElementTypeRecord rec;
    rec.id = ElementTypeId{id};
    rec.base_id = ElementTypeId{base_id};
    rec.factory_fn = nullptr;
    rec.assembly_origin = origin;
    rec.name_source = NameSource::Codec;
    rec.flags = TypeFlags::None;
    rec.ns = impl.own(ns);
    rec.assembly = impl.own(assembly);
    rec.name = impl.own(name);            // OWNED copy (the caller's view may be transient)
    rec.clr_namespace = impl.own(compose_clr_namespace(rec.ns, rec.assembly));
    rec.wpf_assembly = std::string_view();

    const auto inserted = impl.records.emplace(id, rec);
    ElementTypeRecord& live = inserted.first->second;
    live.factory_fn = &element_type_factory;   // stateless: never a snapshot
    if (ElementFactoryRegistry::global().is_registered(live.name))
    {
        live.flags = live.flags | TypeFlags::Element;
    }
    if (reaches_text_element(id))
    {
        live.flags = live.flags | TypeFlags::ContentModel;
    }
}

// ---------------------------------------------------------------------------
// Lookups.
// ---------------------------------------------------------------------------
const ElementTypeRecord* ElementTypeRegistry::find(ElementTypeId id) const noexcept
{
    if (!id.has_value())
    {
        return nullptr;                      // "no type" is not a record
    }
    const auto found = impl_->records.find(id.value());
    return found == impl_->records.end() ? nullptr : &found->second;
}

const ElementTypeRecord* ElementTypeRegistry::find(std::string_view type_name) const noexcept
{
    if (type_name.empty())
    {
        return nullptr;
    }
    for (const auto& entry : impl_->records)
    {
        if (entry.second.name == type_name)
        {
            return &entry.second;
        }
    }
    return nullptr;
}

std::optional<ElementTypeId> ElementTypeRegistry::type_id_of(std::string_view type_name) const noexcept
{
    if (const ElementTypeRecord* synthetic = find(type_name))
    {
        return synthetic->id;                // the two AxisSynthetic rows only
    }
    const std::optional<OwnerID> id = codec::type_id(type_name);   // ONE authority: the codec
    if (!id)
    {
        return std::nullopt;
    }
    const ElementTypeId candidate{*id};
    if (find(candidate) == nullptr)
    {
        return std::nullopt;                 // not on the element axis (test owner / gap / tail)
    }
    return candidate;
}

std::string_view ElementTypeRegistry::type_name_of(ElementTypeId id) const noexcept
{
    if (!id.has_value())
    {
        return {};                           // WPF `Type` null has no Name
    }
    if (const ElementTypeRecord* rec = find(id))
    {
        return rec->name;
    }
    return codec::type_name(id.owner());     // verbatim; "" for EMPTY_OWNER
}

const ElementTypeRecord& ElementTypeRegistry::record_at(ElementTypeId id) const
{
    if (const ElementTypeRecord* rec = find(id))
    {
        return *rec;
    }
    throw TypeNotRegistered("ElementTypeRegistry::record_at: no record for type id " +
                            id_text(id.value()) + " ('" +
                            std::string(type_name_of(id)) + "')");
}

const ElementTypeRecord& ElementTypeRegistry::root() const noexcept
{
    const ElementTypeRecord* rec = find(DEPENDENCY_OBJECT_TYPE);
    if (rec == nullptr)
    {
        std::abort();                        // unreachable: populated + validated at startup
    }
    return *rec;
}

// THE LITERAL TRANSLATION of WPF's IsKnownType (TextSchema.cs:267-271):
//
//     elementType.Module == typeof(TextElement).Module   // PresentationFramework
//  || elementType.Module == typeof(UIElement).Module     // PresentationCore
//
// "Module" IS the declaring assembly, so the test is `wpf_assembly in {PF, PC}`.
// The data comes from the generated, per-row-cited assembly table, which means
// the S1585 divergence is GONE: DependencyObject now reads FALSE (WindowsBase) --
// exactly WPF's answer -- and typeof(string) reads FALSE from the same uniform
// rule (System.Private.CoreLib) with no special case. A record with no WPF type
// of that name carries "" and also reads false (it is not a WPF type at all).
bool ElementTypeRegistry::is_known_type(ElementTypeId id) const noexcept
{
    const ElementTypeRecord* rec = find(id);
    if (rec == nullptr)
    {
        return false;                        // no record: not a type on this axis
    }
    return rec->wpf_assembly == "PresentationFramework" ||
           rec->wpf_assembly == "PresentationCore";
}

std::optional<TypeOrigin> ElementTypeRegistry::origin_of(ElementTypeId id) const noexcept
{
    const ElementTypeRecord* rec = find(id);
    if (rec == nullptr)
    {
        return std::nullopt;
    }
    return rec->assembly_origin;
}

bool ElementTypeRegistry::is_assignable_from(ElementTypeId base,
                                            ElementTypeId derived) const noexcept
{
    // The null never enters the walk: parent_of(SENTINEL_OWNER) is already the
    // poison path, so any arithmetic here would fabricate ancestry. Null is the
    // identity of "no type": assignable only to itself.
    if (!base.has_value() || !derived.has_value())
    {
        return base == derived;
    }

    const ElementTypeRecord* cursor = find(derived);
    while (cursor != nullptr)
    {
        if (cursor->id == base)
        {
            return true;
        }
        if (!cursor->base_id.has_value())
        {
            return false;                    // reached a root: the chain ends
        }
        cursor = find(cursor->base_id);
    }
    return false;                            // `derived` is not on the axis
}

std::unique_ptr<DependencyObject> ElementTypeRegistry::create_instance(ElementTypeId id) const noexcept
{
    const ElementTypeRecord* rec = find(id);
    if (rec == nullptr || rec->factory_fn == nullptr)
    {
        return nullptr;                      // WPF's Activator throw is the CALLER's fail-loud
    }
    return rec->factory_fn(rec->name);
}

std::size_t ElementTypeRegistry::type_count() const noexcept
{
    return impl_->records.size();
}

const ElementTypeRecord& ElementTypeRegistry::type_at(std::size_t index) const noexcept
{
    if (index >= impl_->records.size())
    {
        std::abort();                        // caller bug: no record at that index
    }
    auto it = impl_->records.begin();
    std::advance(it, static_cast<std::ptrdiff_t>(index));
    return it->second;
}

// ---------------------------------------------------------------------------
// ensure_element_types_registered -- called as the LAST statement of
// register_builtin_elements() (after the element factories exist, since
// `TypeFlags::Element` derives from them), and idempotent so a stray second call
// is a no-op. ALSO the backstop for a consumer that never calls
// register_builtin_elements(): `global()` builds the census on first use, so
// records always exist; this call then re-derives the factory-dependent flags
// once the factories land.
// ---------------------------------------------------------------------------
void ensure_element_types_registered()
{
    ElementTypeRegistry& registry = ElementTypeRegistry::global();
    registry.derive_element_flags();
}

} // namespace vaml
