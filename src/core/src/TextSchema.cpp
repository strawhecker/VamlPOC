// ===========================================================================
// S1587 (dep:S1586) -- D3: `TextSchema` bodies (numeric).
//
// SOURCE OF TRUTH: TextSchema.cs, cited line-by-line. Every predicate is a
// base-chain walk over the numeric element type id (`ElementTypeId`) via
// `ElementTypeRegistry::is_assignable_from` -- the numeric `Type.IsAssignableFrom`.
// NO RTTI, NO strings on any predicate. `ElementTypeRegistry` is derived from
// the S1578_7 codec / S1585/S1586 owner rows, so this file adds no second table.
// ===========================================================================

#include "vaml/core/TextSchema.h"

#include "vaml/core/Brush.h"
#include "vaml/core/Color.h"
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/ElementTypeRegistry.h"
#include "vaml/core/Geometry.h"   // Point
#include "vaml/core/GridLength.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/Thickness.h"
#include "vaml/core/Transform.h"  // Matrix2D
#include "vaml/core/Value.h"
#include "vaml/core/generated/OwnerIds.h"

#include <cmath>
#include <cstdint>
#include <memory>

namespace vaml {

namespace {

// The numeric `ElementTypeId` for a generated owner row. `OwnerIDS` enumerators
// are the numeric ids (the ONE codec owner domain).
constexpr ElementTypeId type_of(OwnerIDS owner) noexcept
{
    return ElementTypeId{OwnerID{static_cast<std::uint16_t>(owner)}};
}

const ElementTypeRegistry& types() noexcept
{
    return ElementTypeRegistry::global();
}

// The numeric `Type.IsAssignableFrom(derived)` for a named WPF base type.
bool is_a(OwnerIDS base, ElementTypeId derived) noexcept
{
    return types().is_assignable_from(type_of(base), derived);
}

} // namespace

// ---------------------------------------------------------------------------
// :798 -- private static bool IsValidChild(Type parentType, Type childType)
// ---------------------------------------------------------------------------
bool TextSchema::IsValidChild(ElementTypeId parentType, ElementTypeId childType)
{
    // Text Content (a null parent is REAL: TextBox / PasswordBox hand a null
    // TextPointer.ParentType, TextSchema.cs:800-803).
    if (!parentType.has_value() || is_a(OwnerIDS::Run, parentType) ||
        is_a(OwnerIDS::TextBox, parentType) || is_a(OwnerIDS::PasswordBox, parentType))
    {
        // :808-811 -- text content is ONE sentinel type compared by IDENTITY.
        return childType == STRING_CONTENT_TYPE_ID;
    }
    // :813-816 -- TextBlock: any Inline EXCEPT AnchoredBlock (Figure/Floater).
    if (is_a(OwnerIDS::TextBlock, parentType))
    {
        return is_a(OwnerIDS::Inline, childType) &&
               !is_a(OwnerIDS::AnchoredBlock, childType);
    }
    // :820-824 -- Hyperlink: an Inline, never a Hyperlink, never an AnchoredBlock.
    if (is_a(OwnerIDS::Hyperlink, parentType))
    {
        return is_a(OwnerIDS::Inline, childType) &&
               !is_a(OwnerIDS::Hyperlink, childType) &&
               !is_a(OwnerIDS::AnchoredBlock, childType);
    }
    // :827-832 -- Span / Paragraph / AccessText accept any Inline.
    if (is_a(OwnerIDS::Span, parentType) || is_a(OwnerIDS::Paragraph, parentType) ||
        is_a(OwnerIDS::AccessText, parentType))
    {
        return is_a(OwnerIDS::Inline, childType);
    }
    // :834-837 -- Inline UIElement hosts.
    if (is_a(OwnerIDS::InlineUIContainer, parentType))
    {
        return is_a(OwnerIDS::UIElement, childType);
    }
    // :839-842 -- List content.
    if (is_a(OwnerIDS::List, parentType))
    {
        return is_a(OwnerIDS::ListItem, childType);
    }
    // :844-855 -- Table content chain.
    if (is_a(OwnerIDS::Table, parentType))
    {
        return is_a(OwnerIDS::TableRowGroup, childType);
    }
    if (is_a(OwnerIDS::TableRowGroup, parentType))
    {
        return is_a(OwnerIDS::TableRow, childType);
    }
    if (is_a(OwnerIDS::TableRow, parentType))
    {
        return is_a(OwnerIDS::TableCell, childType);
    }
    // :856-868 -- Block content.
    if (is_a(OwnerIDS::Section, parentType) || is_a(OwnerIDS::ListItem, parentType) ||
        is_a(OwnerIDS::TableCell, parentType) || is_a(OwnerIDS::Floater, parentType) ||
        is_a(OwnerIDS::Figure, parentType) || is_a(OwnerIDS::FlowDocument, parentType))
    {
        return is_a(OwnerIDS::Block, childType);
    }
    // :870-873 -- Block UIElement hosts.
    if (is_a(OwnerIDS::BlockUIContainer, parentType))
    {
        return is_a(OwnerIDS::UIElement, childType);
    }
    // :874-877
    return false;
}

// ---------------------------------------------------------------------------
// :231 -- Invariant.Assert(!typeof(TextElement).IsAssignableFrom(parentType));
//         return IsValidChild(parentType, childType);
// ---------------------------------------------------------------------------
bool TextSchema::IsValidChildOfContainer(ElementTypeId parentType, ElementTypeId childType)
{
    if (is_a(OwnerIDS::TextElement, parentType))
    {
        throw TextSchemaDefect(
            "TextSchema::IsValidChildOfContainer: parentType is a TextElement "
            "(Invariant.Assert(!typeof(TextElement).IsAssignableFrom(parentType)))");
    }
    return IsValidChild(parentType, childType);
}

// ---------------------------------------------------------------------------
// :182 -- IsValidSibling(Type siblingType, Type newType)
// ---------------------------------------------------------------------------
bool TextSchema::IsValidSibling(ElementTypeId siblingType, ElementTypeId newType)
{
    if (is_a(OwnerIDS::Inline, newType))
    {
        return is_a(OwnerIDS::Inline, siblingType);
    }
    if (is_a(OwnerIDS::Block, newType))
    {
        return is_a(OwnerIDS::Block, siblingType);
    }
    if (is_a(OwnerIDS::TableRowGroup, newType))
    {
        return is_a(OwnerIDS::TableRowGroup, siblingType);
    }
    if (is_a(OwnerIDS::TableRow, newType))
    {
        return is_a(OwnerIDS::TableRow, siblingType);
    }
    if (is_a(OwnerIDS::TableCell, newType))
    {
        return is_a(OwnerIDS::TableCell, siblingType);
    }
    if (is_a(OwnerIDS::ListItem, newType))
    {
        return is_a(OwnerIDS::ListItem, siblingType);
    }
    throw TextSchemaDefect("TextSchema::IsValidSibling: unexpected value for newType");
}

// ---------------------------------------------------------------------------
// :256 -- return Run.IsAssignableFrom || Span.IsAssignableFrom;
// ---------------------------------------------------------------------------
bool TextSchema::IsFormattingType(ElementTypeId elementType)
{
    return is_a(OwnerIDS::Run, elementType) || is_a(OwnerIDS::Span, elementType);
}

// ---------------------------------------------------------------------------
// :267 -- module identity (PresentationFramework / PresentationCore). S1586's
// `is_known_type` is the LITERAL translation over the cited wpf_assembly data.
// ---------------------------------------------------------------------------
bool TextSchema::IsKnownType(ElementTypeId elementType)
{
    return types().is_known_type(elementType);
}

// ---------------------------------------------------------------------------
// :273 -- Inline.IsAssignableFrom && !IsFormattingType;
// ---------------------------------------------------------------------------
bool TextSchema::IsNonFormattingInline(ElementTypeId elementType)
{
    return is_a(OwnerIDS::Inline, elementType) && !IsFormattingType(elementType);
}

// ---------------------------------------------------------------------------
// :278 -- IsFormattingType && !IsNonMergeableInline;
// ---------------------------------------------------------------------------
bool TextSchema::IsMergeableInline(ElementTypeId elementType)
{
    return IsFormattingType(elementType) && !IsNonMergeableInline(elementType);
}

// ---------------------------------------------------------------------------
// :283 -- Attribute.GetCustomAttribute(elementType, TextElementEditingBehaviorAttribute)
//         with inherited lookup: the nearest ancestor carrying the attribute
//         (Inline IsMergeable=true; Hyperlink / InlineUIContainer IsMergeable=false).
//         Derived by S1587 D2 as TypeFlags::NonMergeable.
// ---------------------------------------------------------------------------
bool TextSchema::IsNonMergeableInline(ElementTypeId elementType)
{
    const ElementTypeRecord* rec = types().find(elementType);
    return rec != nullptr && has_type_flag(rec->flags, TypeFlags::NonMergeable);
}

// ---------------------------------------------------------------------------
// :302 -- Paragraph || ListItem || List || Section.
// ---------------------------------------------------------------------------
bool TextSchema::AllowsParagraphMerging(ElementTypeId elementType)
{
    return is_a(OwnerIDS::Paragraph, elementType) || is_a(OwnerIDS::ListItem, elementType) ||
           is_a(OwnerIDS::List, elementType) || is_a(OwnerIDS::Section, elementType);
}

// ---------------------------------------------------------------------------
// :322 -- Paragraph || BlockUIContainer.
// ---------------------------------------------------------------------------
bool TextSchema::IsParagraphOrBlockUIContainer(ElementTypeId elementType)
{
    return is_a(OwnerIDS::Paragraph, elementType) ||
           is_a(OwnerIDS::BlockUIContainer, elementType);
}

// ---------------------------------------------------------------------------
// :330 -- return Block.IsAssignableFrom(type);
// ---------------------------------------------------------------------------
bool TextSchema::IsBlock(ElementTypeId type)
{
    return is_a(OwnerIDS::Block, type);
}

// ---------------------------------------------------------------------------
// :336 -- return LineBreak.IsAssignableFrom(type);
// ---------------------------------------------------------------------------
bool TextSchema::IsBreak(ElementTypeId type)
{
    return is_a(OwnerIDS::LineBreak, type);
}

// ---------------------------------------------------------------------------
// :360 -- GetStandardElementType(Type type, bool reduceElement)
// Ordered walk; the `Invariant.Assert(false)` tail (:447-449) is a defect.
// ---------------------------------------------------------------------------
ElementTypeId TextSchema::GetStandardElementType(ElementTypeId type, bool reduceElement)
{
    // Run-derived (:364).
    if (is_a(OwnerIDS::Run, type))
    {
        return type_of(OwnerIDS::Run);
    }
    // Span-derived; Hyperlink first (:372), then Span (:376).
    if (is_a(OwnerIDS::Hyperlink, type))
    {
        return type_of(OwnerIDS::Hyperlink);
    }
    if (is_a(OwnerIDS::Span, type))
    {
        return type_of(OwnerIDS::Span);
    }
    // Other Inline elements (:384).
    if (is_a(OwnerIDS::InlineUIContainer, type))
    {
        return reduceElement ? type_of(OwnerIDS::Run) : type_of(OwnerIDS::InlineUIContainer);
    }
    if (is_a(OwnerIDS::LineBreak, type))
    {
        return type_of(OwnerIDS::LineBreak);
    }
    if (is_a(OwnerIDS::Floater, type))
    {
        return type_of(OwnerIDS::Floater);
    }
    if (is_a(OwnerIDS::Figure, type))
    {
        return type_of(OwnerIDS::Figure);
    }
    // Block-derived elements (:403-422).
    if (is_a(OwnerIDS::Paragraph, type))
    {
        return type_of(OwnerIDS::Paragraph);
    }
    if (is_a(OwnerIDS::Section, type))
    {
        return type_of(OwnerIDS::Section);
    }
    if (is_a(OwnerIDS::List, type))
    {
        return type_of(OwnerIDS::List);
    }
    if (is_a(OwnerIDS::Table, type))
    {
        return type_of(OwnerIDS::Table);
    }
    if (is_a(OwnerIDS::BlockUIContainer, type))
    {
        return reduceElement ? type_of(OwnerIDS::Paragraph) : type_of(OwnerIDS::BlockUIContainer);
    }
    // Other TextElements (:426-442).
    if (is_a(OwnerIDS::ListItem, type))
    {
        return type_of(OwnerIDS::ListItem);
    }
    if (is_a(OwnerIDS::TableColumn, type))
    {
        return type_of(OwnerIDS::TableColumn);
    }
    if (is_a(OwnerIDS::TableRowGroup, type))
    {
        return type_of(OwnerIDS::TableRowGroup);
    }
    if (is_a(OwnerIDS::TableRow, type))
    {
        return type_of(OwnerIDS::TableRow);
    }
    if (is_a(OwnerIDS::TableCell, type))
    {
        return type_of(OwnerIDS::TableCell);
    }
    // :447-449 Invariant.Assert(false, "...")
    throw TextSchemaDefect(
        "TextSchema::GetStandardElementType: unknown element derived directly from "
        "TextElement/Block/Inline (Schema must have been checking for that)");
}

// ---------------------------------------------------------------------------
// :453 -- GetInheritableProperties(Type) -- the CLASSIFICATION walk (arrays are
// the S1586 DP-surface programme).
// ---------------------------------------------------------------------------
TextSchema::TextPropertyList TextSchema::ClassifyInheritableProperties(ElementTypeId type)
{
    if (is_a(OwnerIDS::TableCell, type))
    {
        return TextPropertyList::InheritableTableCell;
    }
    if (is_a(OwnerIDS::Block, type) || is_a(OwnerIDS::FlowDocument, type))
    {
        return TextPropertyList::InheritableBlock;
    }
    // :465-466 Invariant.Assert(TextElement || TableColumn,
    //   "type must be one of TextElement, FlowDocument or TableColumn").
    if (!is_a(OwnerIDS::TextElement, type) && !is_a(OwnerIDS::TableColumn, type))
    {
        throw TextSchemaDefect(
            "TextSchema::ClassifyInheritableProperties: type must be one of "
            "TextElement, FlowDocument or TableColumn");
    }
    return TextPropertyList::InheritableTextElement;
}

// ---------------------------------------------------------------------------
// :474 -- GetNoninheritableProperties(Type) -- the CLASSIFICATION walk.
// ---------------------------------------------------------------------------
TextSchema::TextPropertyList TextSchema::ClassifyNoninheritableProperties(ElementTypeId type)
{
    // Run-derived.
    if (is_a(OwnerIDS::Run, type))
    {
        return TextPropertyList::Inline;
    }
    // Span-derived (Hyperlink first).
    if (is_a(OwnerIDS::Hyperlink, type))
    {
        return TextPropertyList::Hyperlink;
    }
    if (is_a(OwnerIDS::Span, type))
    {
        return TextPropertyList::Inline;
    }
    // Other Inline elements.
    if (is_a(OwnerIDS::InlineUIContainer, type))
    {
        return TextPropertyList::Inline;
    }
    if (is_a(OwnerIDS::LineBreak, type))
    {
        return TextPropertyList::Empty; // Array.Empty<DependencyProperty>()
    }
    if (is_a(OwnerIDS::Floater, type))
    {
        return TextPropertyList::Floater;
    }
    if (is_a(OwnerIDS::Figure, type))
    {
        return TextPropertyList::Figure;
    }
    // Block-derived elements.
    if (is_a(OwnerIDS::Paragraph, type))
    {
        return TextPropertyList::Paragraph;
    }
    if (is_a(OwnerIDS::Section, type))
    {
        return TextPropertyList::Block;
    }
    if (is_a(OwnerIDS::List, type))
    {
        return TextPropertyList::List;
    }
    if (is_a(OwnerIDS::Table, type))
    {
        return TextPropertyList::Table;
    }
    if (is_a(OwnerIDS::BlockUIContainer, type))
    {
        return TextPropertyList::Block;
    }
    // Other TextElements.
    if (is_a(OwnerIDS::ListItem, type))
    {
        return TextPropertyList::ListItem;
    }
    if (is_a(OwnerIDS::TableColumn, type))
    {
        return TextPropertyList::TableColumn;
    }
    if (is_a(OwnerIDS::TableRowGroup, type))
    {
        return TextPropertyList::TableRowGroup;
    }
    if (is_a(OwnerIDS::TableRow, type))
    {
        return TextPropertyList::TableRow;
    }
    if (is_a(OwnerIDS::TableCell, type))
    {
        return TextPropertyList::TableCell;
    }
    // :561 Invariant.Assert(false, "...")
    throw TextSchemaDefect(
        "TextSchema::ClassifyNoninheritableProperties: unknown element derived "
        "directly from TextElement");
}

// ---------------------------------------------------------------------------
// :745 -- IsPropertyIncremental(DependencyProperty property)
//   property == null                                        -> false
//   typeof(double/long/int/Thickness).IsAssignableFrom(t)    -> the VALUE-type axis
// `boundType()` is the DP VALUE-type (PropertyMetadata), NOT the element type.
// ---------------------------------------------------------------------------
bool TextSchema::IsPropertyIncremental(const DependencyProperty* property)
{
    if (property == nullptr)
    {
        return false;
    }
    switch (property->metadata().boundType())
    {
        case ValueType::Double:
        case ValueType::Int64:
        case ValueType::Int32:
        case ValueType::Thickness:
            return true;
        default:
            return false;
    }
}

// ---------------------------------------------------------------------------
// :583 -- ValuesAreEqual(object value1, object value2)
// ---------------------------------------------------------------------------
bool TextSchema::ValuesAreEqual(const Value& a, const Value& b)
{
    // :585 -- `(object)value1 == (object)value2` (reference equality; includes
    // two nulls). `Value` has no reference identity, so the observable part of
    // that arm is the two-null case.
    if (a.type() == ValueType::Null && b.type() == ValueType::Null)
    {
        return true;
    }
    // :591-614 -- null vs empty collection: DIVERGED (no TextDecorationCollection
    // / TextEffectCollection types in VAML). Both branches reduce to "not equal"
    // here, since the only null payload is Value::Null and the collections do not
    // exist; the faithful empty-collection arm is unreachable (recorded).
    if (a.type() == ValueType::Null || b.type() == ValueType::Null)
    {
        return false;
    }
    // :618-619 -- `value1.GetType() != value2.GetType()` -> false. On the numeric
    // axis this is the ValueType tag.
    if (a.type() != b.type())
    {
        return false;
    }
    switch (a.type())
    {
        case ValueType::Null:
            return true; // unreachable (handled above)
        case ValueType::Bool:
            return a.get<bool>() == b.get<bool>();
        case ValueType::Int32:
        case ValueType::BrushId:
            return a.get<std::int32_t>() == b.get<std::int32_t>();
        case ValueType::Int64:
            return a.get<std::int64_t>() == b.get<std::int64_t>();
        case ValueType::Float:
            // VAML-only scalar; a numeric value compares by value, not identity.
            return WpfDoubleEqual(static_cast<double>(a.get<float>()),
                                  static_cast<double>(b.get<float>()));
        case ValueType::Double:
            // :641-643 -- `value1.ToString() == value2.ToString()` for a double.
            return WpfDoubleEqual(a.get<double>(), b.get<double>());
        case ValueType::String:
        case ValueType::Object:
            // String / boxed-string object: ToString() value equality.
            return a.get<std::u16string>() == b.get<std::u16string>();
        case ValueType::Color:
            return a.get<Color>() == b.get<Color>();
        case ValueType::Thickness:
        {
            const Thickness x = a.get<Thickness>();
            const Thickness y = b.get<Thickness>();
            return WpfDoubleEqual(x.left, y.left) && WpfDoubleEqual(x.top, y.top) &&
                   WpfDoubleEqual(x.right, y.right) && WpfDoubleEqual(x.bottom, y.bottom);
        }
        case ValueType::Point:
        {
            const Point x = a.get<Point>();
            const Point y = b.get<Point>();
            return WpfDoubleEqual(x.x, y.x) && WpfDoubleEqual(x.y, y.y);
        }
        case ValueType::Matrix2D:
        {
            const Matrix2D x = a.get<Matrix2D>();
            const Matrix2D y = b.get<Matrix2D>();
            return WpfDoubleEqual(x.m11, y.m11) && WpfDoubleEqual(x.m12, y.m12) &&
                   WpfDoubleEqual(x.m21, y.m21) && WpfDoubleEqual(x.m22, y.m22) &&
                   WpfDoubleEqual(x.dx, y.dx) && WpfDoubleEqual(x.dy, y.dy);
        }
        case ValueType::GridLength:
        {
            const GridLength x = a.get<GridLength>();
            const GridLength y = b.get<GridLength>();
            if (x.unitType != y.unitType)
            {
                return false;
            }
            // Both Auto -> equal by unit-kind only (WPF Auto stores 0.0 and the
            // getter reports 1.0; do NOT compare the stored value).
            if (x.unitType == GridUnitType::Auto)
            {
                return true;
            }
            return WpfDoubleEqual(static_cast<double>(x.value), static_cast<double>(y.value));
        }
        case ValueType::Brush:
            return AreBrushesEqual(a, b);
        default:
            // Transform / Geometry / ItemCollection / FlowDocument / UntypedPtr:
            // WPF falls to `value1.ToString() == value2.ToString()`, which VAML
            // cannot reproduce (no faithful C++ ToString). DIVERGED: pointer
            // identity via Value::operator== (recorded, not silent).
            return a == b;
    }
}

// ---------------------------------------------------------------------------
// :641-643 -- the double truth table.
// ---------------------------------------------------------------------------
bool TextSchema::WpfDoubleEqual(double a, double b) noexcept
{
    if (std::isnan(a))
    {
        return std::isnan(b); // NaN stringifies "NaN" == "NaN"
    }
    if (a != b)
    {
        return false;
    }
    if (a == 0.0)
    {
        // +0.0 stringifies "0", -0.0 stringifies "-0": NOT equal.
        return std::signbit(a) == std::signbit(b);
    }
    return true;
}

// ---------------------------------------------------------------------------
// :908 -- AreBrushesEqual(Brush brush1, Brush brush2)
//   SolidColorBrush -> Color equality (faithful)
//   else             -> DPTypeDescriptorContext.GetStringValue(...) (DIVERGED:
//                       no C++ serialized-string edge; pointer identity).
// VAML's `Brush` is the closed-ish payload type (SolidColorBrush /
// LinearGradientBrush); `is_solid_color_brush()` is the non-RTTI `as
// SolidColorBrush` discriminator.
// ---------------------------------------------------------------------------
bool TextSchema::AreBrushesEqual(const Value& a, const Value& b)
{
    std::shared_ptr<Brush> brush1 = a.get<std::shared_ptr<Brush>>();
    std::shared_ptr<Brush> brush2 = b.get<std::shared_ptr<Brush>>();

    const bool solid1 = brush1 != nullptr && brush1->is_solid_color_brush();
    const bool solid2 = brush2 != nullptr && brush2->is_solid_color_brush();

    // Different concrete brush types: WPF's :618 `GetType() != GetType()` already
    // returned false (both carry the same ValueType::Brush tag here).
    if (solid1 != solid2)
    {
        return false;
    }
    if (solid1)
    {
        // `solidBrush1.Color.Equals(((SolidColorBrush)brush2).Color)`.
        return brush1->color() == brush2->color();
    }
    // Non-solid: DIVERGED (no serialized-string edge) -> pointer identity.
    return a == b;
}

} // namespace vaml
