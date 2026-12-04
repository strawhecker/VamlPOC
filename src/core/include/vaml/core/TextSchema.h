#pragma once
// ===========================================================================
// S1587 (dep:S1586) -- D3: `TextSchema`, numeric.
//
// SOURCE OF TRUTH (read directly, Rule 2 -- E:\GitRepos\wpf):
//   PresentationFramework/System/Windows/Documents/TextSchema.cs
//
// WPF's `TextSchema` is an `internal static class` whose entire surface is a set
// of base-chain (`Type.IsAssignableFrom`) walks plus a few value comparisons.
// S1585/S1586 replaced the reflective `System.Type` with the NUMERIC element
// type id (`ElementTypeId`, an open id space over the ONE codec owner domain).
// This step translates every applicable WPF member onto those numeric
// base-chain walks (`ElementTypeRegistry::is_assignable_from`) -- NO RTTI, NO
// strings on any predicate.
//
// WPF `Type` is a REFERENCE type whose default IS null; `ElementTypeId{}` is
// `NULL_TYPE_ID`, so a null parentType/childType is representable and matches
// WPF's `parentType == null` branch (`TextSchema.cs:800-803`).
//
// COVERAGE TABLE -- TextSchema.cs members (59 = 34 methods + 3 property getters
// + 1 static ctor + 21 private static readonly fields). Status:
//   DONE      = faithfully translated here (on the numeric axis)
//   DIVERGED  = part-faithful + a forwarded arm (reason recorded inline)
//   OMITTED   = not on the numeric axis (live tree / DP-array / text-object);
//               each carries its named forward resolver (S1586 DP-surface,
//               S1588 ITextPointer, or the live text-object-tree programme).
//
//  #  Member (TextSchema.cs:LINE)                       Status
//  1  static TextSchema() :36                           OMITTED (S1586 DP-surface)
//  2  IsInTextContent(ITextPointer) :88                 DIVERGED (type-axis faithful = IsValidChild(parent, String); pos extraction -> S1588)
//  3  IsValidChild(TextElement,TextElement) :94         OMITTED (#if UNUSED, :94)
//  4  ValidateChild(TextElement,TextElement,bool,bool) :100  OMITTED (live tree)
//  5  IsValidChild(TextElement,Type) :119               OMITTED (live tree; type-core faithful)
//  6  ValidateChild(TextElement,Type,bool,bool) :124    OMITTED (live tree)
//  7  IsValidChild(TextPointer,Type) :150               OMITTED -> S1588
//  8  ValidateChild(TextPointer,Type,bool,bool) :155     OMITTED -> S1588
//  9  IsValidSibling(Type,Type) :182                    DONE (terminal -> defect)
// 10  IsValidChild(ITextPointer,Type) :215             OMITTED -> S1588
// 11  IsValidChildOfContainer(Type,Type) :231          DONE (Assert(!TextElement) -> defect)
// 12  HasHyperlinkAncestor(TextElement) :238           OMITTED (live tree)
// 13  IsFormattingType(Type) :256                      DONE
// 14  IsKnownType(Type) :267                           DONE (consumes S1586 is_known_type)
// 15  IsNonFormattingInline(Type) :273                 DONE
// 16  IsMergeableInline(Type) :278                     DONE
// 17  IsNonMergeableInline(Type) :283                  DONE (TypeFlags::NonMergeable)
// 18  AllowsParagraphMerging(Type) :302                DONE
// 19  IsParagraphOrBlockUIContainer(Type) :322         DONE
// 20  IsBlock(Type) :330                               DONE
// 21  IsBreak(Type) :336                               DONE
// 22  HasTextDecorations(object) :349                  OMITTED (no TextDecorationCollection)
// 23  GetStandardElementType(Type,bool) :360           DONE (terminal -> defect)
// 24  GetInheritableProperties(Type) :453              DIVERGED (walk faithful + Assert :465-466 -> defect; array -> S1586 DP-surface)
// 25  GetNoninheritableProperties(Type) :474           DIVERGED (walk faithful + Assert :561 -> defect; array -> S1586 DP-surface)
// 26  ValuesAreEqual(object,object) :583               DIVERGED (scalar/double/struct arms faithful; object/brush/collection arms forwarded)
// 27  IsParagraphProperty(DP) :652                     OMITTED (S1586 DP-surface)
// 28  IsCharacterProperty(DP) :677                     OMITTED (S1586 DP-surface)
// 29  IsNonFormattingCharacterProperty(DP) :702        OMITTED (S1586 DP-surface)
// 30  GetNonFormattingCharacterProperties() :715       OMITTED (S1586 DP-surface)
// 31  IsStructuralCharacterProperty(DP) :731           OMITTED (S1586 DP-surface)
// 32  IsPropertyIncremental(DP) :745                   DONE (metadata().boundType())
// 33  IsValidChild(Type,Type) private :798             DONE (core)
// 34  HasIllegalHyperlinkDescendant(TextElement,bool) :880  OMITTED (live tree)
// 35  AreBrushesEqual(Brush,Brush) :908                DIVERGED (Solid -> Color faithful; non-solid DIVERGED)
// 36  BehavioralProperties getter :765                 OMITTED (S1586 DP-surface)
// 37  ImageProperties getter :773                      OMITTED (S1586 DP-surface)
// 38  StructuralCharacterProperties getter :782        OMITTED (S1586 DP-surface)
// 39  _inheritableTextElementProperties :935           OMITTED (S1586 DP-surface)
// 40  _inheritableBlockProperties :939                 OMITTED (S1586 DP-surface)
// 41  _inheritableTableCellProperties :942             OMITTED (S1586 DP-surface)
// 42  _hyperlinkProperties :945                        OMITTED (S1586 DP-surface)
// 43  _inlineProperties :966                           OMITTED (S1586 DP-surface)
// 44  _paragraphProperties :977                        OMITTED (S1586 DP-surface)
// 45  _listProperties :998                             OMITTED (S1586 DP-surface)
// 46  _listItemProperties :1016                        OMITTED (S1586 DP-surface)
// 47  _tableProperties :1030                           OMITTED (S1586 DP-surface)
// 48  _tableColumnProperties :1046                     OMITTED (S1586 DP-surface)
// 49  _tableRowGroupProperties :1053                   OMITTED (S1586 DP-surface)
// 50  _tableRowProperties :1061                        OMITTED (S1586 DP-surface)
// 51  _tableCellProperties :1069                       OMITTED (S1586 DP-surface)
// 52  _floaterProperties :1085                         OMITTED (S1586 DP-surface)
// 53  _figureProperties :1102                          OMITTED (S1586 DP-surface)
// 54  _blockProperties :1125                           OMITTED (S1586 DP-surface)
// 55  _textElementPropertyList :1142                   OMITTED (S1586 DP-surface)
// 56  _imagePropertyList :1149                         OMITTED (S1586 DP-surface)
// 57  _behavioralPropertyList :1199                    OMITTED (S1586 DP-surface)
// 58  _structuralCharacterProperties :1206             OMITTED (S1586 DP-surface)
// 59  _nonFormattingCharacterProperties :1212          OMITTED (S1586 DP-surface)
//
// TOTALS: 59 = 14 DONE {9,11,13,14,15,16,17,18,19,20,21,23,32,33}
//            + 5 DIVERGED {2,24,25,26,35}
//            + 40 OMITTED.
//
// NO-GAP forward tokens (named, binding -- none silent):
//   * ITextPointer/TextPointer position overloads (:88,150,155,215) -> S1588.
//   * DependencyProperty[] arrays + Is*Property + the property getters
//     (rows 1,24,25,27-31,36-59) -> the S1586 DP-surface programme.
//   * live text-object-tree walks (:100,119,124,238,880) -> the live
//     text-object-tree programme.
//   * HasTextDecorations (:349) -> the live text-object-tree programme.
//   * Bold/Italic/Underline formatting-type coverage -> S1585/S1586
//     registry-completion (this step bounds it, does not close it).
//   * ValuesAreEqual/AreBrushesEqual serialized-string / opaque-object arms
//     (rows 26,35) -> recorded DIVERGED (no DPTypeDescriptorContext / no C++
//     ToString).
// ===========================================================================

#include "vaml/core/ElementType.h"
#include "vaml/core/export.h"

#include <cstdint>
#include <stdexcept>

namespace vaml {

class DependencyProperty; // IsPropertyIncremental
class Value;              // ValuesAreEqual

// The terminal of the WPF `Invariant.Assert(false)` / `Invariant.Assert(cond)`
// sites: WPF throws (Invariant.Assert fails the build's invariant in all
// builds, per the plan's contract). VAML surfaces it as a structured defect.
class VAML_CORE_EXPORT TextSchemaDefect : public std::logic_error
{
public:
    explicit TextSchemaDefect(const char* what) : std::logic_error(what) {}
};

// The WPF `TextSchema` static class, translated onto the numeric element-type
// axis. Every predicate consumes `ElementTypeRegistry::is_assignable_from`
// (the numeric `Type.IsAssignableFrom`), never RTTI or strings.
class VAML_CORE_EXPORT TextSchema
{
public:
    // The property-list selector `GetInheritableProperties` /
    // `GetNoninheritableProperties` RETURN (the arrays themselves are the
    // S1586 DP-surface programme -- this enum is the faithful CLASSIFICATION
    // walk only, rows 24/25).
    enum class TextPropertyList : std::uint8_t
    {
        InheritableTextElement = 0, // _inheritableTextElementProperties
        InheritableBlock,           // _inheritableBlockProperties
        InheritableTableCell,       // _inheritableTableCellProperties
        Inline,                     // _inlineProperties
        Hyperlink,                  // _hyperlinkProperties
        Paragraph,                  // _paragraphProperties
        List,                       // _listProperties
        ListItem,                   // _listItemProperties
        Table,                      // _tableProperties
        TableColumn,                // _tableColumnProperties
        TableRowGroup,              // _tableRowGroupProperties
        TableRow,                   // _tableRowProperties
        TableCell,                  // _tableCellProperties
        Floater,                    // _floaterProperties
        Figure,                     // _figureProperties
        Block,                      // _blockProperties
        Empty,                      // Array.Empty<DependencyProperty>() (LineBreak)
    };

    // :798 -- the private core, exposed (WPF `internal` == C++ `public` on the
    // class is the translation contract; no client is a "friend").
    //   parentType == null  OR  parent : Run/TextBox/PasswordBox -> text content
    //   TextBlock / Hyperlink / Span / Paragraph / AccessText / InlineUIContainer
    //   List / Table chain / Block content / BlockUIContainer.
    [[nodiscard]] static bool IsValidChild(ElementTypeId parentType, ElementTypeId childType); // :798

    // :231 -- `Invariant.Assert(!typeof(TextElement).IsAssignableFrom(parentType))`
    // then IsValidChild. A TextElement parent is a defect (WPF throws).
    [[nodiscard]] static bool IsValidChildOfContainer(ElementTypeId parentType,
                                                      ElementTypeId childType); // :231

    // :182 -- the sibling group walk; an unexpected `newType` is a defect.
    [[nodiscard]] static bool IsValidSibling(ElementTypeId siblingType,
                                             ElementTypeId newType); // :182

    // :256 -- Run || Span.
    [[nodiscard]] static bool IsFormattingType(ElementTypeId elementType); // :256

    // :267 -- the literal module-identity test (consumes S1586 is_known_type).
    [[nodiscard]] static bool IsKnownType(ElementTypeId elementType); // :267

    // :273 -- Inline && !IsFormattingType.
    [[nodiscard]] static bool IsNonFormattingInline(ElementTypeId elementType); // :273

    // :278 -- IsFormattingType && !IsNonMergeableInline.
    [[nodiscard]] static bool IsMergeableInline(ElementTypeId elementType); // :278

    // :283 -- the inherited TextElementEditingBehaviorAttribute(IsMergeable=false)
    // on the nearest attribute-bearing ancestor (Hyperlink / InlineUIContainer),
    // derived as TypeFlags::NonMergeable by S1587 D2.
    [[nodiscard]] static bool IsNonMergeableInline(ElementTypeId elementType); // :283

    // :302 -- Paragraph || ListItem || List || Section.
    [[nodiscard]] static bool AllowsParagraphMerging(ElementTypeId elementType); // :302

    // :322 -- Paragraph || BlockUIContainer.
    [[nodiscard]] static bool IsParagraphOrBlockUIContainer(ElementTypeId elementType); // :322

    // :330 -- Block.
    [[nodiscard]] static bool IsBlock(ElementTypeId type); // :330

    // :336 -- LineBreak.
    [[nodiscard]] static bool IsBreak(ElementTypeId type); // :336

    // :360 -- the ordered "reduce to a standard element" walk; the
    // `Invariant.Assert(false)` tail is a TextSchemaDefect.
    [[nodiscard]] static ElementTypeId GetStandardElementType(ElementTypeId type,
                                                              bool reduceElement); // :360

    // :453 -- the inheritable-property CLASSIFICATION walk (the arrays are the
    // S1586 DP-surface programme; the `Invariant.Assert(TextElement || TableColumn,
    // "type must be one of TextElement, FlowDocument or TableColumn")` (:465-466)
    // is a TextSchemaDefect).
    [[nodiscard]] static TextPropertyList ClassifyInheritableProperties(ElementTypeId type); // :453

    // :474 -- the non-inheritable-property CLASSIFICATION walk (the
    // `Invariant.Assert(false, ...)` tail (:561) is a TextSchemaDefect).
    [[nodiscard]] static TextPropertyList ClassifyNoninheritableProperties(ElementTypeId type); // :474

    // :745 -- `property == null --> false`; else
    // `propertyType in {double, long, int, Thickness}` (read from
    // `PropertyMetadata::boundType()` -- the DP VALUE-type axis, NOT the
    // element-type axis).
    [[nodiscard]] static bool IsPropertyIncremental(const DependencyProperty* property); // :745

    // :583 -- the serialized-representation equality. Faithful on the
    // scalar/double/struct arms (D4); the object/brush/collection arms are
    // DIVERGED and forwarded (pointer identity).
    [[nodiscard]] static bool ValuesAreEqual(const Value& a, const Value& b); // :583

private:
    // :641-643 -- WPF compares `value1.ToString() == value2.ToString()` for a
    // `double` payload; since `double.ToString()` is shortest-round-trippable
    // (net11.0), that is value equality EXCEPT the NaN/signed-zero truth table:
    // NaN == NaN (both stringify "NaN"), +0.0 != -0.0 (stringify "0"/"-0").
    [[nodiscard]] static bool WpfDoubleEqual(double a, double b) noexcept; // :641-643

    // :908 -- `brush1 as SolidColorBrush != null ? color equal`
    //         : GetStringValue(...) (DIVERGED -- no C++ ToString).
    [[nodiscard]] static bool AreBrushesEqual(const Value& a, const Value& b); // :908
};

} // namespace vaml
