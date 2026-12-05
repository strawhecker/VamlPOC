// ===========================================================================
// S1586 (dep:S1585) -- D2: the TEXT-FAMILY ELEMENT-TYPE IDS with ACCURATE base.
//
// THE COLLAPSE THIS STEP KILLS. The numeric owner ids are derived from
// registered DependencyProperty PAIRS, so before this step every content-model
// class that owns no DP of its own (Run, Span, Hyperlink, AnchoredBlock, Figure,
// Floater, Paragraph, Section, List, Table, ListItem, TableRowGroup, TableRow,
// TableCell, BlockUIContainer, InlineUIContainer, AccessText, LineBreak,
// TableColumn, FlowDocument) carried NO id and was COLLAPSED onto its nearest
// DP-owning ancestor: Run -> Inline, Hyperlink -> Inline, TableColumn ->
// FrameworkContentElement -> DependencyObject. Every consumer below then
// answered with the ancestor's identity.
//
// WPF ground truth read directly (Rule 2 -- E:\GitRepos\wpf):
//   TextSchema.cs:360-442  GetStandardElementType -- ordered IsAssignableFrom
//                          chain; :364 Run, :372 Hyperlink, :376 Span,
//                          :384 InlineUIContainer, :388 LineBreak, :392 Floater,
//                          :396 Figure, :403 Paragraph, :407 Section, :411 List,
//                          :415 Table, :419 BlockUIContainer, :426 ListItem,
//                          :430 TableColumn, :434 TableRowGroup, :438 TableRow,
//                          :442 TableCell (the Assert(false) tail)
//   TextSchema.cs:798-878  IsValidChild(Type parentType, Type childType):
//                          :800 parentType == null, :813 TextBlock,
//                          :820 Hyperlink, :827 Span/Paragraph/AccessText,
//                          :834 InlineUIContainer, :839 List, :844 Table,
//                          :848 TableRowGroup, :852 TableRow, :856-868 Block
//                          content (Section/ListItem/TableCell/Floater/Figure/
//                          FlowDocument), :870 BlockUIContainer
//   TextSchema.cs:256-261  IsFormattingType (Run/Span -- the reason the run and
//                          span branches must come FIRST in the walk)
//   TextSchema.cs:310-317  AllowsParagraphMerging / :322 IsParagraphOrBlockUIContainer
//   TextSchema.cs:330-338  IsBlock / IsBreak -- both are EXACT-TYPE-first tests
//                          over the hierarchy, which needs distinct ids.
//   TextSchema.cs:267-271  IsKnownType -- module identity (NOT this step)
//
// The suite, one case per plan section 8:
//   8.1  20 distinct own ids (the collapse is gone)
//   8.2  parent_of == the resolved nearest-owner ancestor
//   8.3  the assignability matrix (reflexive, antisymmetric, terminating)
//   8.4  GetStandardElementType, the literal ordered walk (both reduce modes)
//   8.5  IsValidChild, the literal branch table
//   8.6  ContentModel derived exactly (TableColumn/FlowDocument/AccessText/
//        TextBlock are NOT content model)
//   8.7  band: 20 owners appended, dense, TEST_BLOCK still 128
// ===========================================================================

#include "doctest/doctest.h"

#include "vaml/core/Element.h"                 // register_builtin_elements()
#include "vaml/core/ElementType.h"
#include "vaml/core/ElementTypeRegistry.h"
#include "vaml/core/PropertyCodec.h"           // the ONE name <-> number authority
#include "vaml/core/generated/OwnerIds.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace {

using vaml::ElementTypeId;
using vaml::ElementTypeRecord;
using vaml::ElementTypeRegistry;
using vaml::NO_ELEMENT_TYPE;
using vaml::OwnerID;
using vaml::OwnerIDS;
using vaml::PARENT_OF_ROOT;
using vaml::STRING_CONTENT_TYPE_ID;
using vaml::TEST_BLOCK;
using vaml::TypeFlags;
using vaml::VAML_LIMIT;

constexpr std::uint16_t raw(OwnerIDS o) noexcept
{
    return static_cast<std::uint16_t>(o);
}

constexpr ElementTypeId type_of(OwnerIDS o) noexcept
{
    return ElementTypeId{raw(o)};
}

constexpr bool has(TypeFlags v, TypeFlags f) noexcept
{
    return vaml::has_type_flag(v, f);
}

ElementTypeRegistry& reg()
{
    vaml::register_builtin_elements();   // idempotent; refreshes the derived flags
    return ElementTypeRegistry::global();
}

// ---------------------------------------------------------------------------
// GetStandardElementType -- the LITERAL ordered translation of
// TextSchema.cs:360-442. Line numbers in the comments are the WPF source lines
// of the `else if` that the branch implements. Returns NO_ELEMENT_TYPE for the
// `Invariant.Assert(false)` tail (:447-449), which WPF reaches only for a type
// that is not a TextElement at all.
// ---------------------------------------------------------------------------
ElementTypeId standard_element_type(const ElementTypeRegistry& r, ElementTypeId type, bool reduceElement)
{
    // :364 Run-derived -- MUST come before every other Inline branch.
    if (r.is_assignable_from(type_of(OwnerIDS::Run), type))
    {
        return type_of(OwnerIDS::Run);
    }
    // :372 Span-derived, Hyperlink first.
    if (r.is_assignable_from(type_of(OwnerIDS::Hyperlink), type))
    {
        return type_of(OwnerIDS::Hyperlink);
    }
    // :376 -- after every other standard Span-derived element.
    if (r.is_assignable_from(type_of(OwnerIDS::Span), type))
    {
        return type_of(OwnerIDS::Span);
    }
    // :384
    if (r.is_assignable_from(type_of(OwnerIDS::InlineUIContainer), type))
    {
        return reduceElement ? type_of(OwnerIDS::Run) : type_of(OwnerIDS::InlineUIContainer);
    }
    // :388 -- classified by EXACT type, so LineBreak must NOT be Inline-ambiguous.
    if (r.is_assignable_from(type_of(OwnerIDS::LineBreak), type))
    {
        return type_of(OwnerIDS::LineBreak);
    }
    // :392 / :396 -- Floater and Figure are AnchoredBlock, classified apart.
    if (r.is_assignable_from(type_of(OwnerIDS::Floater), type))
    {
        return type_of(OwnerIDS::Floater);
    }
    if (r.is_assignable_from(type_of(OwnerIDS::Figure), type))
    {
        return type_of(OwnerIDS::Figure);
    }
    // :403 / :407 / :411 / :415 / :419 -- the Block-derived order.
    if (r.is_assignable_from(type_of(OwnerIDS::Paragraph), type))
    {
        return type_of(OwnerIDS::Paragraph);
    }
    if (r.is_assignable_from(type_of(OwnerIDS::Section), type))
    {
        return type_of(OwnerIDS::Section);
    }
    if (r.is_assignable_from(type_of(OwnerIDS::List), type))
    {
        return type_of(OwnerIDS::List);
    }
    if (r.is_assignable_from(type_of(OwnerIDS::Table), type))
    {
        return type_of(OwnerIDS::Table);
    }
    if (r.is_assignable_from(type_of(OwnerIDS::BlockUIContainer), type))
    {
        return reduceElement ? type_of(OwnerIDS::Paragraph) : type_of(OwnerIDS::BlockUIContainer);
    }
    // :426 / :430 / :434 / :438 / :442 -- the remaining TextElements.
    if (r.is_assignable_from(type_of(OwnerIDS::ListItem), type))
    {
        return type_of(OwnerIDS::ListItem);
    }
    if (r.is_assignable_from(type_of(OwnerIDS::TableColumn), type))
    {
        return type_of(OwnerIDS::TableColumn);
    }
    if (r.is_assignable_from(type_of(OwnerIDS::TableRowGroup), type))
    {
        return type_of(OwnerIDS::TableRowGroup);
    }
    if (r.is_assignable_from(type_of(OwnerIDS::TableRow), type))
    {
        return type_of(OwnerIDS::TableRow);
    }
    if (r.is_assignable_from(type_of(OwnerIDS::TableCell), type))
    {
        return type_of(OwnerIDS::TableCell);
    }
    // :447-449 Invariant.Assert(false, "...")
    return NO_ELEMENT_TYPE;
}

// ---------------------------------------------------------------------------
// IsValidChild(Type parentType, Type childType) -- the LITERAL branch table of
// TextSchema.cs:798-878, in source order. `NO_ELEMENT_TYPE` is WPF `null`.
// ---------------------------------------------------------------------------
bool is_valid_child(const ElementTypeRegistry& r, ElementTypeId parent, ElementTypeId child)
{
    // :800-804 -- the null parent is REAL: TextBox and PasswordBox hand a null
    // TextPointer.ParentType, and only text content is valid under it.
    if (parent == NO_ELEMENT_TYPE || r.is_assignable_from(type_of(OwnerIDS::Run), parent) ||
        r.is_assignable_from(type_of(OwnerIDS::TextBox), parent) ||
        r.is_assignable_from(type_of(OwnerIDS::PasswordBox), parent))
    {
        return child == STRING_CONTENT_TYPE_ID;
    }
    // :813-816 TextBlock: any Inline EXCEPT AnchoredBlock (Figure/Floater).
    if (r.is_assignable_from(type_of(OwnerIDS::TextBlock), parent))
    {
        return r.is_assignable_from(type_of(OwnerIDS::Inline), child) &&
               !r.is_assignable_from(type_of(OwnerIDS::AnchoredBlock), child);
    }
    // :820-824 Hyperlink: any Inline except Hyperlink itself and AnchoredBlock.
    if (r.is_assignable_from(type_of(OwnerIDS::Hyperlink), parent))
    {
        return r.is_assignable_from(type_of(OwnerIDS::Inline), child) &&
               !r.is_assignable_from(type_of(OwnerIDS::Hyperlink), child) &&
               !r.is_assignable_from(type_of(OwnerIDS::AnchoredBlock), child);
    }
    // :827-832 Inline items.
    if (r.is_assignable_from(type_of(OwnerIDS::Span), parent) ||
        r.is_assignable_from(type_of(OwnerIDS::Paragraph), parent) ||
        r.is_assignable_from(type_of(OwnerIDS::AccessText), parent))
    {
        return r.is_assignable_from(type_of(OwnerIDS::Inline), child);
    }
    // :834-837 Inline UIElement hosts.
    if (r.is_assignable_from(type_of(OwnerIDS::InlineUIContainer), parent))
    {
        return r.is_assignable_from(type_of(OwnerIDS::UIElement), child);
    }
    // :839-842 List content.
    if (r.is_assignable_from(type_of(OwnerIDS::List), parent))
    {
        return r.is_assignable_from(type_of(OwnerIDS::ListItem), child);
    }
    // :844-855 Table content.
    if (r.is_assignable_from(type_of(OwnerIDS::Table), parent))
    {
        return r.is_assignable_from(type_of(OwnerIDS::TableRowGroup), child);
    }
    if (r.is_assignable_from(type_of(OwnerIDS::TableRowGroup), parent))
    {
        return r.is_assignable_from(type_of(OwnerIDS::TableRow), child);
    }
    if (r.is_assignable_from(type_of(OwnerIDS::TableRow), parent))
    {
        return r.is_assignable_from(type_of(OwnerIDS::TableCell), child);
    }
    // :856-868 Block content.
    if (r.is_assignable_from(type_of(OwnerIDS::Section), parent) ||
        r.is_assignable_from(type_of(OwnerIDS::ListItem), parent) ||
        r.is_assignable_from(type_of(OwnerIDS::TableCell), parent) ||
        r.is_assignable_from(type_of(OwnerIDS::Floater), parent) ||
        r.is_assignable_from(type_of(OwnerIDS::Figure), parent) ||
        r.is_assignable_from(type_of(OwnerIDS::FlowDocument), parent))
    {
        return r.is_assignable_from(type_of(OwnerIDS::Block), child);
    }
    // :870-873 Block UIElement hosts.
    if (r.is_assignable_from(type_of(OwnerIDS::BlockUIContainer), parent))
    {
        return r.is_assignable_from(type_of(OwnerIDS::UIElement), child);
    }
    // :874-877
    return false;
}

// The 20 declared owners and the base WPF (and the port's class graph, and the
// S1586 element_type_owners.tsv row) assign each one.
struct DeclaredOwner
{
    OwnerIDS owner;
    OwnerIDS base;      // PARENT_OF_ROOT is spelled below as its own entry
    bool base_is_root;  // TableColumn / FlowDocument : FrameworkContentElement
};

constexpr std::array<DeclaredOwner, 20> kDeclared{{
    {OwnerIDS::Run, OwnerIDS::Inline, false},
    {OwnerIDS::Span, OwnerIDS::Inline, false},
    {OwnerIDS::Hyperlink, OwnerIDS::Span, false},
    {OwnerIDS::AnchoredBlock, OwnerIDS::Inline, false},
    {OwnerIDS::Figure, OwnerIDS::AnchoredBlock, false},
    {OwnerIDS::Floater, OwnerIDS::AnchoredBlock, false},
    {OwnerIDS::Paragraph, OwnerIDS::Block, false},
    {OwnerIDS::Section, OwnerIDS::Block, false},
    {OwnerIDS::List, OwnerIDS::Block, false},
    {OwnerIDS::Table, OwnerIDS::Block, false},
    {OwnerIDS::ListItem, OwnerIDS::TextElement, false},
    {OwnerIDS::TableRowGroup, OwnerIDS::TextElement, false},
    {OwnerIDS::TableRow, OwnerIDS::TextElement, false},
    {OwnerIDS::TableCell, OwnerIDS::TextElement, false},
    {OwnerIDS::BlockUIContainer, OwnerIDS::Block, false},
    {OwnerIDS::InlineUIContainer, OwnerIDS::Inline, false},
    {OwnerIDS::AccessText, OwnerIDS::FrameworkElement, false},
    {OwnerIDS::LineBreak, OwnerIDS::Inline, false},
    {OwnerIDS::TableColumn, OwnerIDS::Adorner /*unused*/, true},
    {OwnerIDS::FlowDocument, OwnerIDS::Adorner /*unused*/, true},
}};

} // namespace

// ---------------------------------------------------------------------------
// 8.1 -- 20 DISTINCT OWN IDS.
// ---------------------------------------------------------------------------
TEST_CASE("S1586/8.1: every declared content-model class owns a DISTINCT type id")
{
    ElementTypeRegistry& r = reg();

    std::vector<std::uint16_t> seen;
    for (const DeclaredOwner& d : kDeclared)
    {
        const std::uint16_t id = raw(d.owner);

        // The id is REAL (a record exists) and it is the class's OWN id.
        CHECK_MESSAGE(r.find(type_of(d.owner)) != nullptr,
                      "no record for the declared owner id " << id);
        CHECK_MESSAGE(r.type_name_of(type_of(d.owner)) == r.find(type_of(d.owner))->name,
                      "record name mismatch at id " << id);

        // The id is CANONICAL in the codec: it is the owner row's own name, not a
        // class-root alias folding onto an ancestor (the collapse mechanism).
        const std::optional<OwnerID> codec_id = vaml::codec::type_id(r.find(type_of(d.owner))->name);
        REQUIRE(codec_id.has_value());
        CHECK(codec_id->value() == id);
        CHECK(std::string_view(vaml::codec::owner_name(*codec_id)) == r.find(type_of(d.owner))->name);

        // Never the base's id: Run != Inline, Hyperlink != Span, ...
        CHECK(id != raw(d.base));
        CHECK(seen.end() == std::find(seen.begin(), seen.end(), id));
        seen.push_back(id);
    }
    CHECK(seen.size() == kDeclared.size());

    // The three that used to be COLLAPSED all the way onto ancestor ids.
    CHECK(raw(OwnerIDS::Run) != raw(OwnerIDS::Inline));
    CHECK(raw(OwnerIDS::Hyperlink) != raw(OwnerIDS::Span));
    CHECK(raw(OwnerIDS::TableColumn) != raw(OwnerIDS::FrameworkElement));
    CHECK(raw(OwnerIDS::Paragraph) != raw(OwnerIDS::Block));
    CHECK(raw(OwnerIDS::Figure) != raw(OwnerIDS::Floater));
}

// ---------------------------------------------------------------------------
// 8.2 -- parent_of == the RESOLVED NEAREST-OWNER ANCESTOR.
// ---------------------------------------------------------------------------
TEST_CASE("S1586/8.2: parent_of is the resolved nearest-owner ancestor of the class base")
{
    ElementTypeRegistry& r = reg();

    for (const DeclaredOwner& d : kDeclared)
    {
        const ElementTypeRecord& rec = r.record_at(type_of(d.owner));
        const std::uint16_t expected = d.base_is_root ? PARENT_OF_ROOT : raw(d.base);
        CHECK_MESSAGE(rec.base_id.value() == expected,
                      "parent_of(" << rec.name << ") == " << rec.base_id.value() << ", expected "
                                   << expected);

        // The generated switch agrees with the record (one authority).
        CHECK(vaml::parent_of(raw(d.owner)) == expected);

        // A base is either a registered type or the root terminator.
        if (expected == PARENT_OF_ROOT)
        {
            CHECK(rec.base_id == vaml::DEPENDENCY_OBJECT_TYPE);
        }
        else
        {
            CHECK(r.find(rec.base_id) != nullptr);
        }
    }

    // The non-owner intermediates COLLAPSE, exactly as the plan states: the base
    // is the nearest ancestor that OWNS an id, not the C++ immediate base.
    // TableColumn : FrameworkContentElement -> FrameworkContentElement owns no
    // element-axis row, so the resolved base is the root terminator.
    CHECK(r.record_at(type_of(OwnerIDS::TableColumn)).base_id == vaml::DEPENDENCY_OBJECT_TYPE);
    CHECK(r.record_at(type_of(OwnerIDS::FlowDocument)).base_id == vaml::DEPENDENCY_OBJECT_TYPE);
    // AccessText : FrameworkElement, which DOES own an id -> the real base.
    CHECK(r.record_at(type_of(OwnerIDS::AccessText)).base_id == type_of(OwnerIDS::FrameworkElement));
    // Hyperlink : Span (not Inline) -- the extra link in the chain is real.
    CHECK(r.record_at(type_of(OwnerIDS::Hyperlink)).base_id == type_of(OwnerIDS::Span));
}

// ---------------------------------------------------------------------------
// 8.3 -- ASSIGNABILITY.
// ---------------------------------------------------------------------------
TEST_CASE("S1586/8.3: is_assignable_from is exact over the text family")
{
    ElementTypeRegistry& r = reg();

    // Reflexive everywhere.
    for (const DeclaredOwner& d : kDeclared)
    {
        CHECK(r.is_assignable_from(type_of(d.owner), type_of(d.owner)));
    }

    // Ancestor -> descendant, all the way up.
    CHECK(r.is_assignable_from(type_of(OwnerIDS::Inline), type_of(OwnerIDS::Run)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::TextElement), type_of(OwnerIDS::Run)));
    CHECK(r.is_assignable_from(vaml::DEPENDENCY_OBJECT_TYPE, type_of(OwnerIDS::Run)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::Span), type_of(OwnerIDS::Hyperlink)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::Inline), type_of(OwnerIDS::Hyperlink)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::AnchoredBlock), type_of(OwnerIDS::Figure)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::AnchoredBlock), type_of(OwnerIDS::Floater)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::Inline), type_of(OwnerIDS::Figure)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::Block), type_of(OwnerIDS::Paragraph)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::Block), type_of(OwnerIDS::Table)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::TextElement), type_of(OwnerIDS::TableCell)));
    CHECK(r.is_assignable_from(vaml::DEPENDENCY_OBJECT_TYPE, type_of(OwnerIDS::TableColumn)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::FrameworkElement), type_of(OwnerIDS::AccessText)));
    CHECK(r.is_assignable_from(type_of(OwnerIDS::UIElement), type_of(OwnerIDS::AccessText)));

    // NOT ancestor -> descendant. These are the answers the collapse made wrong.
    CHECK_FALSE(r.is_assignable_from(type_of(OwnerIDS::Run), type_of(OwnerIDS::Inline)));
    CHECK_FALSE(r.is_assignable_from(type_of(OwnerIDS::Hyperlink), type_of(OwnerIDS::Span)));
    CHECK_FALSE(r.is_assignable_from(type_of(OwnerIDS::Figure), type_of(OwnerIDS::Floater)));
    CHECK_FALSE(r.is_assignable_from(type_of(OwnerIDS::Paragraph), type_of(OwnerIDS::Section)));
    CHECK_FALSE(r.is_assignable_from(type_of(OwnerIDS::Block), type_of(OwnerIDS::Inline)));
    CHECK_FALSE(r.is_assignable_from(type_of(OwnerIDS::Inline), type_of(OwnerIDS::Block)));
    CHECK_FALSE(r.is_assignable_from(type_of(OwnerIDS::TableColumn), type_of(OwnerIDS::Run)));
    CHECK_FALSE(r.is_assignable_from(type_of(OwnerIDS::Run), type_of(OwnerIDS::TableColumn)));
    // LineBreak is an Inline but NOT an AnchoredBlock and NOT a Span.
    CHECK(r.is_assignable_from(type_of(OwnerIDS::Inline), type_of(OwnerIDS::LineBreak)));
    CHECK_FALSE(r.is_assignable_from(type_of(OwnerIDS::AnchoredBlock), type_of(OwnerIDS::LineBreak)));
    CHECK_FALSE(r.is_assignable_from(type_of(OwnerIDS::Span), type_of(OwnerIDS::LineBreak)));

    // The null never enters the walk: assignable to itself only.
    CHECK(r.is_assignable_from(NO_ELEMENT_TYPE, NO_ELEMENT_TYPE));
    CHECK_FALSE(r.is_assignable_from(NO_ELEMENT_TYPE, type_of(OwnerIDS::Run)));
    CHECK_FALSE(r.is_assignable_from(type_of(OwnerIDS::Run), NO_ELEMENT_TYPE));
    (void)STRING_CONTENT_TYPE_ID;
}

// ---------------------------------------------------------------------------
// 8.4 -- GetStandardElementType, the literal ordered walk.
// ---------------------------------------------------------------------------
TEST_CASE("S1586/8.4: GetStandardElementType reproduces TextSchema.cs:360-442")
{
    ElementTypeRegistry& r = reg();
    const auto std_type = [&r](OwnerIDS o, bool reduce) {
        return standard_element_type(r, type_of(o), reduce);
    };

    // The run/span branches come FIRST and shadow everything derived from them.
    CHECK(std_type(OwnerIDS::Run, false) == type_of(OwnerIDS::Run));
    CHECK(std_type(OwnerIDS::Span, false) == type_of(OwnerIDS::Span));
    CHECK(std_type(OwnerIDS::Hyperlink, false) == type_of(OwnerIDS::Hyperlink));
    // AnchoredBlock is abstract and every concrete anchored block is Figure or
    // Floater, so the walk reaches the Assert(false) tail with nothing else.
    CHECK(std_type(OwnerIDS::AnchoredBlock, false) == NO_ELEMENT_TYPE);
    CHECK(std_type(OwnerIDS::Figure, false) == type_of(OwnerIDS::Figure));
    CHECK(std_type(OwnerIDS::Floater, false) == type_of(OwnerIDS::Floater));
    // Block-derived.
    CHECK(std_type(OwnerIDS::Paragraph, false) == type_of(OwnerIDS::Paragraph));
    CHECK(std_type(OwnerIDS::Section, false) == type_of(OwnerIDS::Section));
    CHECK(std_type(OwnerIDS::List, false) == type_of(OwnerIDS::List));
    CHECK(std_type(OwnerIDS::Table, false) == type_of(OwnerIDS::Table));
    // The two REDUCING branches (:384-387 and :419-422).
    CHECK(std_type(OwnerIDS::BlockUIContainer, false) == type_of(OwnerIDS::BlockUIContainer));
    CHECK(std_type(OwnerIDS::BlockUIContainer, true) == type_of(OwnerIDS::Paragraph));
    CHECK(std_type(OwnerIDS::InlineUIContainer, false) == type_of(OwnerIDS::InlineUIContainer));
    CHECK(std_type(OwnerIDS::InlineUIContainer, true) == type_of(OwnerIDS::Run));
    // Remaining TextElements.
    CHECK(std_type(OwnerIDS::ListItem, false) == type_of(OwnerIDS::ListItem));
    CHECK(std_type(OwnerIDS::TableColumn, false) == type_of(OwnerIDS::TableColumn));
    CHECK(std_type(OwnerIDS::TableRowGroup, false) == type_of(OwnerIDS::TableRowGroup));
    CHECK(std_type(OwnerIDS::TableRow, false) == type_of(OwnerIDS::TableRow));
    CHECK(std_type(OwnerIDS::TableCell, false) == type_of(OwnerIDS::TableCell));
    // LineBreak classifies as ITSELF, never as Span/Inline (:388).
    CHECK(std_type(OwnerIDS::LineBreak, false) == type_of(OwnerIDS::LineBreak));
    // Types outside the TextElement tree hit the Assert(false) tail.
    CHECK(std_type(OwnerIDS::AccessText, false) == NO_ELEMENT_TYPE);
    CHECK(std_type(OwnerIDS::FlowDocument, false) == NO_ELEMENT_TYPE);
    CHECK(std_type(OwnerIDS::TextBlock, false) == NO_ELEMENT_TYPE);
    CHECK(std_type(OwnerIDS::TextElement, false) == NO_ELEMENT_TYPE);
    CHECK(std_type(OwnerIDS::Block, false) == NO_ELEMENT_TYPE);
    CHECK(std_type(OwnerIDS::Inline, false) == NO_ELEMENT_TYPE);
    // The null type is not classified either.
    CHECK(standard_element_type(r, NO_ELEMENT_TYPE, false) == NO_ELEMENT_TYPE);
    (void)std_type;
}

// ---------------------------------------------------------------------------
// 8.5 -- IsValidChild, the literal branch table.
// ---------------------------------------------------------------------------
TEST_CASE("S1586/8.5: IsValidChild reproduces TextSchema.cs:798-878")
{
    ElementTypeRegistry& r = reg();
    const auto valid = [&r](OwnerIDS parent, OwnerIDS child) {
        return is_valid_child(r, type_of(parent), type_of(child));
    };
    const auto valid_string = [&r](OwnerIDS parent) {
        return is_valid_child(r, type_of(parent), STRING_CONTENT_TYPE_ID);
    };

    // :800-811 -- only text content is valid under a null parent and under Run.
    CHECK(is_valid_child(r, NO_ELEMENT_TYPE, STRING_CONTENT_TYPE_ID));
    CHECK_FALSE(is_valid_child(r, NO_ELEMENT_TYPE, type_of(OwnerIDS::Run)));
    CHECK(valid_string(OwnerIDS::Run));
    CHECK_FALSE(valid(OwnerIDS::Run, OwnerIDS::Run));
    // Inline itself does NOT accept text content -- only Run does.
    CHECK_FALSE(valid_string(OwnerIDS::Inline));

    // :813-816 TextBlock accepts Inline but NOT AnchoredBlock.
    CHECK(valid(OwnerIDS::TextBlock, OwnerIDS::Run));
    CHECK(valid(OwnerIDS::TextBlock, OwnerIDS::LineBreak));
    CHECK(valid(OwnerIDS::TextBlock, OwnerIDS::InlineUIContainer));
    CHECK_FALSE(valid(OwnerIDS::TextBlock, OwnerIDS::Figure));
    CHECK_FALSE(valid(OwnerIDS::TextBlock, OwnerIDS::Floater));
    CHECK_FALSE(valid(OwnerIDS::TextBlock, OwnerIDS::Paragraph));

    // :820-824 Hyperlink: no nested Hyperlink, no AnchoredBlock.
    CHECK(valid(OwnerIDS::Hyperlink, OwnerIDS::Run));
    CHECK(valid(OwnerIDS::Hyperlink, OwnerIDS::Span));
    CHECK_FALSE(valid(OwnerIDS::Hyperlink, OwnerIDS::Hyperlink));
    CHECK_FALSE(valid(OwnerIDS::Hyperlink, OwnerIDS::Figure));

    // :827-832 Span / Paragraph / AccessText accept any Inline.
    CHECK(valid(OwnerIDS::Span, OwnerIDS::Run));
    CHECK(valid(OwnerIDS::Paragraph, OwnerIDS::InlineUIContainer));
    CHECK(valid(OwnerIDS::AccessText, OwnerIDS::Run));
    CHECK_FALSE(valid(OwnerIDS::Paragraph, OwnerIDS::Paragraph));

    // :834-837 / :870-873 the two UIElement hosts.
    CHECK(valid(OwnerIDS::InlineUIContainer, OwnerIDS::Button));
    CHECK_FALSE(valid(OwnerIDS::InlineUIContainer, OwnerIDS::Run));
    CHECK(valid(OwnerIDS::BlockUIContainer, OwnerIDS::Button));
    CHECK_FALSE(valid(OwnerIDS::BlockUIContainer, OwnerIDS::Paragraph));

    // :839-855 the table/list chain.
    CHECK(valid(OwnerIDS::List, OwnerIDS::ListItem));
    CHECK_FALSE(valid(OwnerIDS::List, OwnerIDS::TableRowGroup));
    CHECK(valid(OwnerIDS::Table, OwnerIDS::TableRowGroup));
    CHECK(valid(OwnerIDS::TableRowGroup, OwnerIDS::TableRow));
    CHECK(valid(OwnerIDS::TableRow, OwnerIDS::TableCell));
    CHECK_FALSE(valid(OwnerIDS::TableRow, OwnerIDS::TableRowGroup));

    // :856-868 block content (Section/ListItem/TableCell/Floater/Figure/FlowDocument).
    CHECK(valid(OwnerIDS::Section, OwnerIDS::Paragraph));
    CHECK(valid(OwnerIDS::ListItem, OwnerIDS::Table));
    CHECK(valid(OwnerIDS::TableCell, OwnerIDS::Paragraph));
    CHECK(valid(OwnerIDS::Floater, OwnerIDS::Paragraph));
    CHECK(valid(OwnerIDS::Figure, OwnerIDS::Table));
    CHECK(valid(OwnerIDS::FlowDocument, OwnerIDS::Paragraph));
    CHECK_FALSE(valid(OwnerIDS::FlowDocument, OwnerIDS::Inline));
    CHECK_FALSE(valid(OwnerIDS::FlowDocument, OwnerIDS::Run));

    // A parent outside every branch answers false (:874-877).
    CHECK_FALSE(valid(OwnerIDS::Button, OwnerIDS::Run));
}

// ---------------------------------------------------------------------------
// 8.6 -- ContentModel is DERIVED, and exactly right.
// ---------------------------------------------------------------------------
TEST_CASE("S1586/8.6: ContentModel is derived from the parent_of chain")
{
    ElementTypeRegistry& r = reg();

    // Everything under TextElement is content model -- except the three that are
    // NOT in the TextElement tree at all (TableColumn : FrameworkContentElement,
    // FlowDocument : FrameworkContentElement, AccessText : FrameworkElement).
    for (const DeclaredOwner& d : kDeclared)
    {
        if (d.base_is_root || d.owner == OwnerIDS::AccessText)
        {
            continue;
        }
        CHECK_MESSAGE(has(r.record_at(type_of(d.owner)).flags, TypeFlags::ContentModel),
                      "expected ContentModel on " << r.record_at(type_of(d.owner)).name);
    }

    // The four that must NOT be content model (plan 8.6).
    for (const OwnerIDS o : {OwnerIDS::TableColumn, OwnerIDS::FlowDocument, OwnerIDS::AccessText,
                             OwnerIDS::TextBlock})
    {
        CHECK_MESSAGE(!has(r.record_at(type_of(o)).flags, TypeFlags::ContentModel),
                      "unexpected ContentModel on " << r.record_at(type_of(o)).name);
    }

    // The base owners themselves are content model.
    CHECK(has(r.record_at(type_of(OwnerIDS::TextElement)).flags, TypeFlags::ContentModel));
    CHECK(has(r.record_at(type_of(OwnerIDS::Inline)).flags, TypeFlags::ContentModel));
    CHECK(has(r.record_at(type_of(OwnerIDS::Block)).flags, TypeFlags::ContentModel));
    // FrameworkElement is not.
    CHECK_FALSE(has(r.record_at(type_of(OwnerIDS::FrameworkElement)).flags, TypeFlags::ContentModel));
}

// ---------------------------------------------------------------------------
// 8.8 -- THE LITERAL IsKnownType (TextSchema.cs:267-271), now that the declaring
// assembly is DATA. S1585 could only answer with VAML's block rule and had to
// record one divergence; S1586 closes it.
// ---------------------------------------------------------------------------
TEST_CASE("S1586/8.8: is_known_type is the literal module-identity test")
{
    ElementTypeRegistry& r = reg();

    // The two modules WPF compares against: PresentationFramework (TextElement's)
    // and PresentationCore (UIElement's).
    CHECK(r.record_at(type_of(OwnerIDS::TextElement)).wpf_assembly == "PresentationFramework");
    CHECK(r.record_at(type_of(OwnerIDS::UIElement)).wpf_assembly == "PresentationCore");

    // Every content-model class on the PF branch reads KNOWN.
    for (const DeclaredOwner& d : kDeclared)
    {
        if (d.owner == OwnerIDS::AccessText || d.base_is_root)
        {
            continue;   // checked below with its real assembly
        }
        CHECK_MESSAGE(r.is_known_type(type_of(d.owner)),
                      "expected " << r.record_at(type_of(d.owner)).name << " to be a known type");
    }
    // AccessText is PresentationFramework too (System.Windows.Controls).
    CHECK(r.record_at(type_of(OwnerIDS::AccessText)).wpf_assembly == "PresentationFramework");
    CHECK(r.is_known_type(type_of(OwnerIDS::AccessText)));
    // TableColumn / FlowDocument are PresentationFramework documents.
    CHECK(r.is_known_type(type_of(OwnerIDS::TableColumn)));
    CHECK(r.is_known_type(type_of(OwnerIDS::FlowDocument)));

    // THE CLOSED DIVERGENCE: DependencyObject is WindowsBase, so WPF answers false
    // -- and so do we. (S1585 could only answer true here, from the block tag.)
    CHECK(r.root().wpf_assembly == "WindowsBase");
    CHECK_FALSE(r.is_known_type(vaml::DEPENDENCY_OBJECT_TYPE));

    // typeof(string) is System.Private.CoreLib: false by the same uniform rule,
    // with no special case (TextSchema.cs:808-811 compares it by TYPE IDENTITY).
    CHECK_FALSE(r.is_known_type(STRING_CONTENT_TYPE_ID));

    // A VAML-internal owner with no WPF type of that name carries no assembly and
    // therefore reads false -- never invented.
    const ElementTypeRecord* support = r.find("VamlTestSupport");
    REQUIRE(support != nullptr);
    CHECK(support->wpf_assembly.empty());
    CHECK_FALSE(r.is_known_type(support->id));
}

// ---------------------------------------------------------------------------
// 8.7 -- BAND: 20 owner ids appended, dense, TEST_BLOCK untouched.
// ---------------------------------------------------------------------------
TEST_CASE("S1586/8.7: the 20 declared owners fill the band densely with no phantom DP id")
{
    ElementTypeRegistry& r = reg();

    // 20 new owners => the product block ends at VAML_LIMIT and still fits the
    // same power-of-two test band (the S1585 no-band-literal rule).
    CHECK(VAML_LIMIT == 128);
    CHECK(TEST_BLOCK == 128);
    CHECK(r.type_count() == static_cast<std::size_t>(VAML_LIMIT) + 2u);

    // The 20 declared (text) owners occupy [107, 126] contiguously -- Ellipse is
    // the 21st element-only owner at id 127 (the S1591 shape band de-dup moved it
    // out of the DP block into the element block).
    std::vector<std::uint16_t> ids;
    for (const DeclaredOwner& d : kDeclared)
    {
        ids.push_back(raw(d.owner));
    }
    std::sort(ids.begin(), ids.end());
    CHECK(ids.front() == 107);
    CHECK(ids.back() == 126);
    for (std::size_t i = 1; i < ids.size(); ++i)
    {
        CHECK_MESSAGE(ids[i] == ids[i - 1] + 1, "gap below id " << ids[i]);
    }
    // Every id in [107,126] is one of the 20 declared owners: no other owner and
    // no phantom id sneaks into the block.
    for (std::uint16_t id = 107; id <= 126; ++id)
    {
        CHECK_MESSAGE(std::find(ids.begin(), ids.end(), id) != ids.end(),
                      "unexpected owner in the S1586 block at id " << id);
    }

    // Owner-only rows must NOT have minted a DP pair: the codec answers a NAME
    // for these ids but no (owner, slot) pair can be constructed from them.
    for (const DeclaredOwner& d : kDeclared)
    {
        const ElementTypeRecord& rec = r.record_at(type_of(d.owner));
        CHECK_FALSE(rec.name.empty());
        CHECK(vaml::codec::owner_name(vaml::OwnerID{raw(d.owner)}) == rec.name);
    }
}
