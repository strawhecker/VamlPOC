#pragma once
// ===========================================================================
// S1585 (dep:S1582, S1584) -- D1: THE ELEMENT TYPE REGISTRY, the `System.Type`
// analog of the text stack.
//
// WPF ground truth (read directly, Rule 2 -- E:\GitRepos\wpf):
//
//   PresentationFramework\System\Windows\Documents\TextSchema.cs
//     :360+     GetStandardElementType  -- the base-chain classification walk
//     :267-271  IsKnownType             -- `elementType.Module == typeof(TextElement).Module
//                                          || elementType.Module == typeof(UIElement).Module`
//     :800-803  IsValidChild(Type parentType, Type childType) -- FIRST branch handles
//                                          `parentType == null` ("This happens in PasswordBox and
//                                          in TextBox")
//     :808-811  `return childType == typeof(string);` -- text content is ONE sentinel type
//                                          compared by TYPE IDENTITY, never via IsKnownType
//   PresentationFramework\System\Windows\Documents\TextRangeSerialization.cs
//     :536      `Type elementType = textReader.ParentType;`
//     :564      `customTextElement = preserveTextElements && !TextSchema.IsKnownType(elementType)`
//     :568-578  Module.Name.LastIndexOf('.') / `clr-namespace:{Namespace};assembly={assembly}`
//               / WriteStartElement(prefix, Name, nameSpace); the KNOWN-type arm writes
//               WriteStartElement(Name) -- no namespace string is ever used
//     :967-970  IsKnownType is ALSO consulted on a PROPERTY OWNER type
//   PresentationFramework\System\Windows\Documents\TextRangeEdit.cs
//     :29       `(TextElement)Activator.CreateInstance(element.GetType())` -- the factory
//
// THE TYPE AXIS. WPF `Type` is a REFERENCE type whose default IS null. VAML models it
// numerically: `ElementTypeId` over the generated 16-bit id space. There are exactly
// THREE live terminals on the axis plus the null, and each generated constant carries
// exactly one meaning (see vaml/core/generated/OwnerIds.h, "THE TAIL"):
//
//   0xFFFC  NULL_TYPE_ID      "no type"               -- WPF `Type` null; also "no
//                                                       element-axis ancestor"
//   0xFFFD  STRING_SENTINEL   typeof(string)          -- the ONE text-content sentinel
//   0xFFFE  EMPTY_OWNER       "no explicit owner"     -- a LIVE codec order key (S1578_1),
//                                                       never a type; ALSO parent_of's poison
//   0xFFFF  SENTINEL_OWNER    typeof(DependencyObject) -- == PARENT_OF_ROOT, so
//                                                       `parent_of(x) == PARENT_OF_ROOT`
//                                                       MEANS "x : DependencyObject"
//
// `DependencyObject` therefore needs NO new id: the generated root terminator already
// means exactly that type. `object` is deliberately OFF the element axis (no id, no
// record) -- GetStandardElementType walks THROUGH it but never classifies it, and no
// text-stack consumer takes an `object` type.
//
// NOT THIS STEP (NO-GAP, named resolvers -- see docs/roadmap.md / progress.md):
//   * accurate ids/bases for the collapsed non-owner intermediates (ContentControl,
//     HeaderedContentControl, Brush, Freezable, DispatcherObject, the content-model
//     classes) -> S1586
//   * the TextSchema predicates that consume this record -> S1587
//   * re-pointing ITextPointer::GetElementType / get_ParentType and deleting Type.h's
//     [MINIMAL REAL] marker -> S1588a (RESOLVED: ITextPointer now returns ElementTypeId;
//     Type.h is deleted by this step, the marker's sanctioned replacer)
//
// RESOLVED BY THIS STEP (S1586): the accurate ids/bases for the collapsed
// content-model classes (see src/core/generated/element_type_owners.tsv) AND the
// per-type `wpf_assembly` data that turns `is_known_type` into the literal
// module-identity translation of TextSchema.cs:267-271 (see
// src/core/generated/element_type_wpf_assemblies.tsv). No open marker remains here.
// ===========================================================================

#include "vaml/core/PropertyId.h"                  // OwnerID (the underlying id type)
#include "vaml/core/generated/OwnerIds.h"          // NULL_TYPE_ID / STRING_SENTINEL / ...

#include <cstdint>
#include <memory>
#include <string_view>

namespace vaml {

class DependencyObject; // the factory target (ElementFactoryRegistry::try_create)

// ---------------------------------------------------------------------------
// THE TYPE-AXIS ID.
//
// A DISTINCT struct, deliberately not `using OwnerID = ...`:
//   * WPF `Type` is a reference type, so its default IS null: `TextSchema.IsValidChild(
//     Type parentType, Type childType)` branches on `parentType == null`
//     (TextSchema.cs:800-803). `OwnerID{}` is value 0 == OwnerIDS::Adorner (a LIVE
//     owner), so a default-constructed OwnerID would silently alias "no parent" to
//     Adorner -- the exact phantom this type exists to prevent.
//   * The null is NULL_TYPE_ID (0xFFFC). It is NOT PARENT_OF_ROOT: `parent_of(x) ==
//     PARENT_OF_ROOT` means "x : DependencyObject", a REAL type, and WPF distinguishes
//     that from null. Conflating them inverts IsAssignableFrom for every top-level type.
//   * EMPTY_OWNER (0xFFFE) is deliberately not the null either: it is a LIVE codec
//     ordered key for "no explicit owner" (PropertyCodec.cpp, S1578_1).
// ---------------------------------------------------------------------------
struct ElementTypeId
{
    constexpr ElementTypeId() noexcept : value_(NULL_TYPE_ID) {}          // default == WPF null
    explicit constexpr ElementTypeId(std::uint16_t raw) noexcept : value_(raw) {}
    explicit constexpr ElementTypeId(OwnerID owner) noexcept : value_(owner.value()) {}

    [[nodiscard]] constexpr std::uint16_t value() const noexcept { return value_; }
    [[nodiscard]] constexpr OwnerID owner() const noexcept { return OwnerID{value_}; }
    [[nodiscard]] constexpr bool has_value() const noexcept { return value_ != NULL_TYPE_ID; }

    friend constexpr bool operator==(ElementTypeId a, ElementTypeId b) noexcept
    {
        return a.value_ == b.value_;
    }
    friend constexpr bool operator!=(ElementTypeId a, ElementTypeId b) noexcept
    {
        return a.value_ != b.value_;
    }
    friend constexpr bool operator<(ElementTypeId a, ElementTypeId b) noexcept
    {
        return a.value_ < b.value_;
    }

private:
    std::uint16_t value_;
};

inline constexpr ElementTypeId NO_ELEMENT_TYPE{};                        // == NULL_TYPE_ID
inline constexpr ElementTypeId DEPENDENCY_OBJECT_TYPE{PARENT_OF_ROOT};   // == SENTINEL_OWNER
inline constexpr ElementTypeId STRING_CONTENT_TYPE_ID{STRING_SENTINEL};  // the one String sentinel

// Generated-constant proofs (real constants, not an is_same_v tautology).
static_assert(NO_ELEMENT_TYPE.value() == NULL_TYPE_ID,
              "the type-axis null is the generated null id");
static_assert(DEPENDENCY_OBJECT_TYPE.value() == PARENT_OF_ROOT,
              "DependencyObject IS the hierarchy root terminator: parent_of(x)==PARENT_OF_ROOT "
              "means x : DependencyObject");
static_assert(NO_ELEMENT_TYPE != DEPENDENCY_OBJECT_TYPE,
              "null and the root type are distinct (WPF)");
static_assert(NO_ELEMENT_TYPE.value() != EMPTY_OWNER,
              "null is not the live no-owner key");
static_assert(STRING_CONTENT_TYPE_ID.value() > OPEN_BAND_END,
              "the String sentinel sits in the tail, above the open band");
static_assert(DEPENDENCY_OBJECT_TYPE.value() > STRING_CONTENT_TYPE_ID.value(),
              "the root sits above the String sentinel in the tail");

// The 2-value assembly_origin tag. NOT a third value: WPF's IsKnownType test is a
// MODULE-IDENTITY test over two assemblies (TextSchema.cs:267-271); VAML translates all
// three WPF assemblies into ONE block, so the tag records "this block" vs "outside it",
// and the per-type WPF assembly name lives in `wpf_assembly` as DATA -- S1586 fills it
// from the generated, per-row-cited assembly table, and `is_known_type` is the literal
// module-identity test over that data.
enum class TypeOrigin : std::uint8_t
{
    Vaml = 0,
    External = 1,
};

// WHERE a record's `name` came from. A first-class field so "exactly two synthetic
// names" is COUNTABLE and gate-provable instead of a prose claim: every non-synthetic
// name is copied from the codec's static storage (never a second table).
enum class NameSource : std::uint8_t
{
    Codec = 0,          // name copied from codec::owner_pair_at(...) static storage
    AxisSynthetic = 1,  // the ONLY exceptions: typeof(DependencyObject), typeof(string)
};

// The record's derived capability flags. DERIVED, never hand-listed (so they cannot
// drift): Element from the ElementFactoryRegistry census, ContentModel from the
// parent_of chain reaching TextElement, StringContent the one reserved row.
enum class TypeFlags : std::uint8_t
{
    None          = 0,
    Element       = 1u << 0,   // a factory exists (derived from ElementFactoryRegistry)
    ContentModel  = 1u << 1,   // a node of the text content model (parent_of reaches TextElement)
    StringContent = 1u << 2,   // the ONE String content sentinel
    NonMergeable  = 1u << 3,   // S1587: the nearest inherited
                               //   TextElementEditingBehaviorAttribute on the
                               //   parent_of chain has IsMergeable=false
                               //   (Hyperlink / InlineUIContainer). Feeds
                               //   TextSchema::IsNonMergeableInline (:283).
};

[[nodiscard]] constexpr TypeFlags operator|(TypeFlags a, TypeFlags b) noexcept
{
    return static_cast<TypeFlags>(static_cast<std::uint8_t>(a) | static_cast<std::uint8_t>(b));
}

[[nodiscard]] constexpr bool has_type_flag(TypeFlags v, TypeFlags f) noexcept
{
    return (static_cast<std::uint8_t>(v) & static_cast<std::uint8_t>(f)) != 0;
}

// The cold-instantiation seam: WPF `Activator.CreateInstance(element.GetType())`
// (TextRangeEdit.cs:29). A STATELESS function pointer, deliberately NOT a
// std::function: a capturing callable would snapshot the factory table into the
// record (a second, stale authority); the pointer reads the live registry each call.
using TypeFactoryFn = std::unique_ptr<DependencyObject> (*)(std::string_view type_name);

struct ElementTypeRecord
{
    ElementTypeId  id{};                      // the type-axis id
    ElementTypeId  base_id{};                 // ElementTypeId{parent_of(id)}; null at the two roots
    TypeFactoryFn  factory_fn = nullptr;      // STATELESS delegating pointer. The registry installs it
                                              //   on EVERY record (a stored nullptr would snapshot
                                              //   "no factory today"); it returns nullptr when the
                                              //   live factory table has no entry for `name`.
    TypeOrigin     assembly_origin = TypeOrigin::Vaml;
    NameSource     name_source = NameSource::Codec;
    TypeFlags      flags = TypeFlags::None;
    std::string_view name;                    // codec-derived, except the two AxisSynthetic rows
    std::string_view ns;                      // block/segment namespace label
    std::string_view assembly;                // block/segment assembly label
    std::string_view clr_namespace;           // PRECOMPUTED "clr-namespace:<ns>;assembly=<assembly>"
    std::string_view wpf_assembly;            // S1586: the TRUE declaring WPF assembly

                                              //   ("PresentationFramework", "PresentationCore",
                                              //   "WindowsBase", "System.Private.CoreLib") from the
                                              //   generated, per-row-cited
                                              //   element_type_wpf_assemblies.tsv. EMPTY == the WPF
                                              //   tree carries no type of that name (a VAML-internal
                                              //   owner), which reads false by the same uniform rule.
                                              //   This is the DATA behind the literal IsKnownType.
};

// ---------------------------------------------------------------------------
// S1589 (dep:S1586) -- D5: the render-dispatch TYPE IDS for the built-in
// element classes that own NO dependency property and therefore have NO
// OwnerIDS id (CheckBox owns none: its DPs are ToggleButton's; the document
// viewers own none yet -- their real DP surfaces are the named S1505a/S1505f
// steps).
//
// WHY THE OPEN BAND, NOT OwnerIDS: the product block [0,VAML_LIMIT) is fully
// dense and the S1586 owner-only rows end flush against TEST_BLOCK; a single
// product-block addition re-derives TEST_BLOCK to the next power of two and
// re-bands every test owner (tools/property_id_gen.py: `append: BAND MOVE
// REQUIRED`). That band renumber is a distinct atomic unit, NOT part of render
// dispatch. So these ids live in the S1585 OPEN NUMERIC band the D5 title names
// -- "open ids, no closed enum" -- assigned DESCENDING from OPEN_BAND_END so
// they can never collide with the runtime dynamic-mint watermark (which starts
// at DYNAMIC_BASE and increments upward). Adding a class here renumbers nothing.
// ---------------------------------------------------------------------------
namespace builtin_type_ids
{
inline constexpr std::uint16_t CheckBox                 = OPEN_BAND_END - 1u; // 0xFFFB
inline constexpr std::uint16_t DocumentViewer           = OPEN_BAND_END - 2u; // 0xFFFA
inline constexpr std::uint16_t FlowDocumentReader       = OPEN_BAND_END - 3u; // 0xFFF9
inline constexpr std::uint16_t FlowDocumentScrollViewer = OPEN_BAND_END - 4u; // 0xFFF8
} // namespace builtin_type_ids

static_assert(builtin_type_ids::CheckBox >= DYNAMIC_BASE,
              "a builtin dispatch id must sit in the open band, above the dynamic-mint base");
static_assert(builtin_type_ids::CheckBox < OPEN_BAND_END,
              "a builtin dispatch id must sit BELOW the reserved tail");

} // namespace vaml
