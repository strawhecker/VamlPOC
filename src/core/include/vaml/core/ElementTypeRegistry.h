#pragma once
// ===========================================================================
// S1585 (dep:S1582, S1584) -- D1: `ElementTypeRegistry`, the element-type table.
//
// THE CONSUMERS (all cold, all later steps -- none of them is faked here):
//   * TextSchema.cs:360+  GetStandardElementType    -> S1587
//   * TextSchema.cs:800   IsValidChild(parent,child)-> S1587
//   * TextSchema.cs:88    IsInTextContent           -> S1587
//   * TextRangeSerialization.cs:564/:967-970        -> S1587
//   * TextRangeEdit.cs:29 Activator.CreateInstance  -> S1587 (via create_instance)
//   * ITextPointer::GetElementType / get_ParentType -> S1588a (RESOLVED: returns ElementTypeId)
//   * the hot render dispatch (O(1))                -> S1589
//
// SHAPE OF THE TABLE (source order, one pass, band-exact)
//   * One record per MANIFEST OWNER in the product block [0, VAML_LIMIT) whose
//     owner row is CANONICAL (`codec::owner_name(id) == name`), plus one per
//     OPEN-BAND owner [DYNAMIC_BASE, OPEN_BAND_END) (the 11h external segment).
//   * Plus exactly TWO `AxisSynthetic` rows: typeof(DependencyObject) and
//     typeof(string). Test owners (>= TEST_BLOCK) are test scaffolding, not WPF
//     types: they stay resolvable through `codec::type_id` and are NOT records
//     here (fail-closed: nullptr / nullopt).
//   * The table is DERIVED: every name is a view into the codec's generated
//     static storage, every base is `parent_of(id)`. There is no second
//     {name, id} table to drift from (gate-proven).
//
// ZERO NEW LOCKS (ADR-018): registration is startup-single-threaded; every
// lookup is `const noexcept` over immutable storage; no store and no render path
// is touched.
// ===========================================================================

#include "vaml/core/ElementType.h"
#include "vaml/core/export.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace vaml {

// `record_at` / `create_instance` were asked about an id the table does not
// carry. `what()` names the numeric id AND the type name it decodes to (never an
// empty segment: an undecodable id prints its hex).
class TypeNotRegistered : public std::out_of_range
{
public:
    explicit TypeNotRegistered(const std::string& what) : std::out_of_range(what) {}
};

// A bootstrap-time invariant broke: a live owner whose `parent_of` is the poison
// value, a cycle, a non-decreasing chain, or a chain longer than the WPF-bounded
// 64 hops. `what()` names the broken chain. Fail-closed: the store is unchanged.
class TypeRegistryDefect : public std::logic_error
{
public:
    explicit TypeRegistryDefect(const std::string& what) : std::logic_error(what) {}
};

class VAML_CORE_EXPORT ElementTypeRegistry
{
public:
    // The process-wide startup singleton (Meyers). Populated by
    // register_builtin_elements() (Element.cpp) and, as a backstop, on first
    // use, so a test that never calls register_builtin_elements() still sees
    // records.
    [[nodiscard]] static ElementTypeRegistry& global() noexcept;

    // Registers one live type. The ID COMES FROM THE CODEC (`codec::type_id`);
    // `origin` must agree with the band the id falls in. Fail-closed (throws,
    // store unchanged) for: an id in the reserved tail [OPEN_BAND_END, ...]; an
    // id in [TEST_BLOCK, DYNAMIC_BASE) (test scaffolding); an id in the unlisted
    // gap [VAML_LIMIT, TEST_BLOCK); an origin contradicting the band; a
    // duplicate id; NO_ELEMENT_TYPE as a registrable id.
    void register_type(std::string_view name, TypeOrigin origin,
                       std::string_view ns, std::string_view assembly);

    // Registers the exactly-two axis-synthetic rows (typeof(DependencyObject) as
    // the root, typeof(string) as the text-content sentinel). Idempotent; a
    // second registration is REFUSED (it would be a second authority). This is
    // the only place `NameSource::AxisSynthetic` is ever set.
    void register_axis_synthetic_types();

    // nullptr for the null type, for EMPTY_OWNER, and for any id the table does
    // not carry (fail-closed, never throws).
    [[nodiscard]] const ElementTypeRecord* find(ElementTypeId) const noexcept;
    // Cold linear scan over the derived names (no second name table).
    [[nodiscard]] const ElementTypeRecord* find(std::string_view type_name) const noexcept;

    [[nodiscard]] std::optional<ElementTypeId> type_id_of(std::string_view) const noexcept;
    [[nodiscard]] std::string_view type_name_of(ElementTypeId) const noexcept;

    // Throws TypeNotRegistered. The authoritative accessor.
    [[nodiscard]] const ElementTypeRecord& record_at(ElementTypeId) const;

    // The DependencyObject row (the hierarchy root terminator).
    [[nodiscard]] const ElementTypeRecord& root() const noexcept;

    // THE LITERAL TRANSLATION of WPF's module-identity test (TextSchema.cs:267-271):
    // `true` iff the type's DECLARING assembly is PresentationFramework or
    // PresentationCore -- read from the generated, per-row-cited `wpf_assembly` DATA
    // (S1586). DependencyObject reads FALSE (WindowsBase) exactly as WPF answers, and
    // typeof(string) reads FALSE by the same uniform rule (System.Private.CoreLib):
    // the S1585 block-rule divergence is CLOSED, not documented.
    [[nodiscard]] bool is_known_type(ElementTypeId) const noexcept;

    // nullopt == not a live type (the null, EMPTY_OWNER, a test owner, an
    // unregistered id).
    [[nodiscard]] std::optional<TypeOrigin> origin_of(ElementTypeId) const noexcept;

    // The WPF IsAssignableFrom walk over `base_id` (see the .cpp for the null
    // short-circuit and the pinned results).
    [[nodiscard]] bool is_assignable_from(ElementTypeId base, ElementTypeId derived) const noexcept;

    // WPF `Activator.CreateInstance(element.GetType())` (TextRangeEdit.cs:29).
    // nullptr when the type has no factory -- the caller fails loud (S1587).
    [[nodiscard]] std::unique_ptr<DependencyObject> create_instance(ElementTypeId) const noexcept;

    [[nodiscard]] std::size_t type_count() const noexcept;
    [[nodiscard]] const ElementTypeRecord& type_at(std::size_t) const noexcept;

private:
    // The startup wiring (Element.cpp) re-derives the factory-dependent flags
    // once the element factories exist.
    friend void ensure_element_types_registered();

    ElementTypeRegistry();
    ~ElementTypeRegistry();
    ElementTypeRegistry(const ElementTypeRegistry&) = delete;
    ElementTypeRegistry& operator=(const ElementTypeRegistry&) = delete;

    struct Impl;

    // The one census pass (band-exact) + the two axis-synthetic rows. Called
    // once from the constructor; a second call is a no-op.
    void populate();

    // Re-derives `TypeFlags::Element` from the LIVE factory census (idempotent,
    // monotone). Called at the end of populate() and again from
    // ensure_element_types_registered(), so a lookup that happens BEFORE
    // register_builtin_elements() is corrected once the factories land.
    void derive_element_flags() noexcept;

    std::unique_ptr<Impl> impl_;
};

namespace detail {

// THE BOOTSTRAP VALIDATOR (S1585 §5.3) -- exactly the check `register_type` runs
// after every insert, exposed so the fail-closed behaviour is testable with an
// INJECTED broken edge set (§8.10). `edges` maps a type id to its base id.
//
// Throws `TypeRegistryDefect` for: a poison `parent_of` (EMPTY_OWNER) reached
// from a live owner; a chain that REVISITS a node (a cycle, a self-parent) or
// exceeds the WPF-bounded 64 hops; a base that is not a record. Terminuses are
// NULL_TYPE_ID (the axis root, i.e. `object`) and PARENT_OF_ROOT
// (typeof(DependencyObject)) -- the two legal ends of a chain.
//
// NOT a monotonicity test: owner ids are OPAQUE APPEND KEYS assigned in manifest
// order (S1582: "a new product owner APPENDS at max+1 without renumbering
// peers"), so `Adorner` (0) has base `FrameworkElement` (23). Termination and
// acyclicity are the real invariants, and the generated
// `parent_of_root_of` static_asserts already prove them at compile time; this
// runtime walk is the same proof over the registry's OWN edge set.
void validate_type_hierarchy(const std::map<std::uint16_t, std::uint16_t>& edges);

} // namespace detail

// Idempotent; the LAST statement of register_builtin_elements(), so
// `TypeFlags::Element` sees the real factory census.
void ensure_element_types_registered();

} // namespace vaml
