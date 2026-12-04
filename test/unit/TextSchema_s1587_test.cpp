// ===========================================================================
// S1587 (dep:S1586) -- D3: TextSchema, numeric -- the test gate.
//
// Exercises every DONE predicate against the WPF truth table (TextSchema.cs,
// read directly), the DIVERGED rows' faithful arms + the divergence guards, the
// derived TypeFlags::NonMergeable flag, and IsPropertyIncremental over
// test-registered DPs of every declared bound type.
// ===========================================================================

#include "doctest/doctest.h"

#include "vaml/core/Brush.h"
#include "vaml/core/Color.h"
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/ElementType.h"
#include "vaml/core/ElementTypeRegistry.h"
#include "vaml/core/Geometry.h"
#include "vaml/core/GridLength.h"
#include "vaml/core/PropertyFlags.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/TextSchema.h"
#include "vaml/core/Thickness.h"
#include "vaml/core/Transform.h"
#include "vaml/core/Value.h"
#include "vaml/core/generated/OwnerIds.h"

#include "VamlTestDp.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <utility>

namespace {

using vaml::DependencyProperty;
using vaml::ElementTypeId;
using vaml::OwnerID;
using vaml::OwnerIDS;
using vaml::TextSchema;
using vaml::Value;
using vaml::ValueType;

constexpr ElementTypeId T(OwnerIDS o) noexcept
{
    return ElementTypeId{OwnerID{static_cast<std::uint16_t>(o)}};
}

// Register (once) a standalone DP of a given bound type on a real owner type.
const DependencyProperty& inc_dp(std::string_view name, ValueType t, Value def)
{
    if (vaml_test::TryGet(name, "FrameworkElement") == nullptr)
    {
        return vaml_test::Register(name, t, "FrameworkElement",
                                   vaml::PropertyMetadata::WithDefault(std::move(def),
                                                                       vaml::PropertyFlags::None));
    }
    return vaml_test::Get(name, "FrameworkElement");
}

double bits_to_double(std::uint64_t bits)
{
    double d = 0.0;
    std::memcpy(&d, &bits, sizeof(d));
    return d;
}

} // namespace

// ---------------------------------------------------------------------------
// IsValidChild (TextSchema.cs:798) -- the literal branch table.
// ---------------------------------------------------------------------------
TEST_CASE("S1587: IsValidChild reproduces TextSchema.cs:798-878")
{
    const auto v = [](OwnerIDS parent, OwnerIDS child) {
        return TextSchema::IsValidChild(T(parent), T(child));
    };
    const auto vs = [](OwnerIDS parent) {
        return TextSchema::IsValidChild(T(parent), vaml::STRING_CONTENT_TYPE_ID);
    };

    // :800-811 -- only text content under a null parent / Run / TextBox / PasswordBox.
    CHECK(TextSchema::IsValidChild(vaml::NO_ELEMENT_TYPE, vaml::STRING_CONTENT_TYPE_ID));
    CHECK_FALSE(TextSchema::IsValidChild(vaml::NO_ELEMENT_TYPE, T(OwnerIDS::Run)));
    CHECK(vs(OwnerIDS::Run));
    CHECK_FALSE(v(OwnerIDS::Run, OwnerIDS::Run));
    CHECK(vs(OwnerIDS::TextBox));
    CHECK(vs(OwnerIDS::PasswordBox));
    CHECK_FALSE(vs(OwnerIDS::Inline)); // only Run accepts text content

    // :813-816 TextBlock: Inline but NOT AnchoredBlock.
    CHECK(v(OwnerIDS::TextBlock, OwnerIDS::Run));
    CHECK(v(OwnerIDS::TextBlock, OwnerIDS::LineBreak));
    CHECK(v(OwnerIDS::TextBlock, OwnerIDS::InlineUIContainer));
    CHECK_FALSE(v(OwnerIDS::TextBlock, OwnerIDS::Figure));
    CHECK_FALSE(v(OwnerIDS::TextBlock, OwnerIDS::Floater));
    CHECK_FALSE(v(OwnerIDS::TextBlock, OwnerIDS::Paragraph));

    // :820-824 Hyperlink: no nested Hyperlink, no AnchoredBlock.
    CHECK(v(OwnerIDS::Hyperlink, OwnerIDS::Run));
    CHECK(v(OwnerIDS::Hyperlink, OwnerIDS::Span));
    CHECK_FALSE(v(OwnerIDS::Hyperlink, OwnerIDS::Hyperlink));
    CHECK_FALSE(v(OwnerIDS::Hyperlink, OwnerIDS::Figure));

    // :827-832 Span / Paragraph / AccessText accept any Inline.
    CHECK(v(OwnerIDS::Span, OwnerIDS::Run));
    CHECK(v(OwnerIDS::Paragraph, OwnerIDS::InlineUIContainer));
    CHECK(v(OwnerIDS::AccessText, OwnerIDS::Run));
    CHECK_FALSE(v(OwnerIDS::Paragraph, OwnerIDS::Paragraph));

    // :834-837 / :870-873 the two UIElement hosts.
    CHECK(v(OwnerIDS::InlineUIContainer, OwnerIDS::Button));
    CHECK_FALSE(v(OwnerIDS::InlineUIContainer, OwnerIDS::Run));
    CHECK(v(OwnerIDS::BlockUIContainer, OwnerIDS::Button));
    CHECK_FALSE(v(OwnerIDS::BlockUIContainer, OwnerIDS::Paragraph));

    // :839-855 the list/table chain.
    CHECK(v(OwnerIDS::List, OwnerIDS::ListItem));
    CHECK_FALSE(v(OwnerIDS::List, OwnerIDS::TableRowGroup));
    CHECK(v(OwnerIDS::Table, OwnerIDS::TableRowGroup));
    CHECK(v(OwnerIDS::TableRowGroup, OwnerIDS::TableRow));
    CHECK(v(OwnerIDS::TableRow, OwnerIDS::TableCell));
    CHECK_FALSE(v(OwnerIDS::TableRow, OwnerIDS::TableRowGroup));

    // :856-868 block content.
    CHECK(v(OwnerIDS::Section, OwnerIDS::Paragraph));
    CHECK(v(OwnerIDS::ListItem, OwnerIDS::Table));
    CHECK(v(OwnerIDS::TableCell, OwnerIDS::Paragraph));
    CHECK(v(OwnerIDS::Floater, OwnerIDS::Paragraph));
    CHECK(v(OwnerIDS::Figure, OwnerIDS::Table));
    CHECK(v(OwnerIDS::FlowDocument, OwnerIDS::Paragraph));
    CHECK_FALSE(v(OwnerIDS::FlowDocument, OwnerIDS::Inline));
    CHECK_FALSE(v(OwnerIDS::FlowDocument, OwnerIDS::Run));

    // :874-877 a parent outside every branch answers false.
    CHECK_FALSE(v(OwnerIDS::Button, OwnerIDS::Run));
}

// ---------------------------------------------------------------------------
// IsValidChildOfContainer (:231) + IsValidSibling (:182).
// ---------------------------------------------------------------------------
TEST_CASE("S1587: IsValidChildOfContainer asserts !TextElement, then IsValidChild")
{
    // A non-TextElement container parent (TextBlock : FrameworkElement) passes
    // the assert, then IsValidChild answers.
    CHECK(TextSchema::IsValidChildOfContainer(T(OwnerIDS::TextBlock), T(OwnerIDS::Run)));
    CHECK_FALSE(TextSchema::IsValidChildOfContainer(T(OwnerIDS::TextBlock), T(OwnerIDS::Paragraph)));
    CHECK_FALSE(TextSchema::IsValidChildOfContainer(T(OwnerIDS::Button), T(OwnerIDS::Run)));
    // A TextElement parent trips Invariant.Assert(!TextElement.IsAssignableFrom).
    CHECK_THROWS_AS((void)TextSchema::IsValidChildOfContainer(T(OwnerIDS::TextElement), T(OwnerIDS::Run)),
                    vaml::TextSchemaDefect);
    CHECK_THROWS_AS((void)TextSchema::IsValidChildOfContainer(T(OwnerIDS::Run), T(OwnerIDS::Run)),
                    vaml::TextSchemaDefect);
    CHECK_THROWS_AS((void)TextSchema::IsValidChildOfContainer(T(OwnerIDS::TableRowGroup), T(OwnerIDS::TableRow)),
                    vaml::TextSchemaDefect);
}

TEST_CASE("S1587: IsValidSibling groups + the unexpected-newType defect")
{
    CHECK(TextSchema::IsValidSibling(T(OwnerIDS::Inline), T(OwnerIDS::Run)));
    CHECK(TextSchema::IsValidSibling(T(OwnerIDS::Run), T(OwnerIDS::LineBreak)));
    CHECK_FALSE(TextSchema::IsValidSibling(T(OwnerIDS::Inline), T(OwnerIDS::Block)));
    CHECK_FALSE(TextSchema::IsValidSibling(T(OwnerIDS::Block), T(OwnerIDS::Run)));
    CHECK(TextSchema::IsValidSibling(T(OwnerIDS::Block), T(OwnerIDS::Paragraph)));
    CHECK(TextSchema::IsValidSibling(T(OwnerIDS::TableRowGroup), T(OwnerIDS::TableRowGroup)));
    CHECK(TextSchema::IsValidSibling(T(OwnerIDS::TableRow), T(OwnerIDS::TableRow)));
    CHECK(TextSchema::IsValidSibling(T(OwnerIDS::TableCell), T(OwnerIDS::TableCell)));
    CHECK(TextSchema::IsValidSibling(T(OwnerIDS::ListItem), T(OwnerIDS::ListItem)));
    CHECK_FALSE(TextSchema::IsValidSibling(T(OwnerIDS::TableRow), T(OwnerIDS::TableRowGroup)));
    // unexpected value for newType -> Invariant.Assert(false).
    CHECK_THROWS_AS((void)TextSchema::IsValidSibling(T(OwnerIDS::TextElement), T(OwnerIDS::TextElement)),
                    vaml::TextSchemaDefect);
    CHECK_THROWS_AS((void)TextSchema::IsValidSibling(T(OwnerIDS::Block), vaml::NO_ELEMENT_TYPE),
                    vaml::TextSchemaDefect);
}

// ---------------------------------------------------------------------------
// The formatting/inline predicates (:256/:273/:278/:283).
// ---------------------------------------------------------------------------
TEST_CASE("S1587: formatting + inline predicates")
{
    CHECK(TextSchema::IsFormattingType(T(OwnerIDS::Run)));
    CHECK(TextSchema::IsFormattingType(T(OwnerIDS::Span)));
    CHECK(TextSchema::IsFormattingType(T(OwnerIDS::Hyperlink)));
    CHECK_FALSE(TextSchema::IsFormattingType(T(OwnerIDS::Inline)));
    CHECK_FALSE(TextSchema::IsFormattingType(T(OwnerIDS::TextBlock)));

    CHECK(TextSchema::IsNonFormattingInline(T(OwnerIDS::LineBreak)));
    CHECK(TextSchema::IsNonFormattingInline(T(OwnerIDS::Inline)));
    CHECK_FALSE(TextSchema::IsNonFormattingInline(T(OwnerIDS::Run)));
    CHECK_FALSE(TextSchema::IsNonFormattingInline(T(OwnerIDS::Hyperlink)));
    CHECK_FALSE(TextSchema::IsNonFormattingInline(T(OwnerIDS::TextBlock)));

    CHECK(TextSchema::IsMergeableInline(T(OwnerIDS::Run)));
    CHECK(TextSchema::IsMergeableInline(T(OwnerIDS::Span)));
    CHECK_FALSE(TextSchema::IsMergeableInline(T(OwnerIDS::Hyperlink)));
    CHECK_FALSE(TextSchema::IsMergeableInline(T(OwnerIDS::InlineUIContainer)));
    CHECK_FALSE(TextSchema::IsMergeableInline(T(OwnerIDS::Inline)));

    CHECK(TextSchema::IsNonMergeableInline(T(OwnerIDS::Hyperlink)));
    CHECK(TextSchema::IsNonMergeableInline(T(OwnerIDS::InlineUIContainer)));
    CHECK_FALSE(TextSchema::IsNonMergeableInline(T(OwnerIDS::Run)));
    CHECK_FALSE(TextSchema::IsNonMergeableInline(T(OwnerIDS::Span)));
    CHECK_FALSE(TextSchema::IsNonMergeableInline(T(OwnerIDS::TextElement)));
}

// ---------------------------------------------------------------------------
// The block/paragraph predicates (:302/:322/:330/:336).
// ---------------------------------------------------------------------------
TEST_CASE("S1587: block/paragraph predicates")
{
    CHECK(TextSchema::AllowsParagraphMerging(T(OwnerIDS::Paragraph)));
    CHECK(TextSchema::AllowsParagraphMerging(T(OwnerIDS::ListItem)));
    CHECK(TextSchema::AllowsParagraphMerging(T(OwnerIDS::List)));
    CHECK(TextSchema::AllowsParagraphMerging(T(OwnerIDS::Section)));
    CHECK_FALSE(TextSchema::AllowsParagraphMerging(T(OwnerIDS::Table)));

    CHECK(TextSchema::IsParagraphOrBlockUIContainer(T(OwnerIDS::Paragraph)));
    CHECK(TextSchema::IsParagraphOrBlockUIContainer(T(OwnerIDS::BlockUIContainer)));
    CHECK_FALSE(TextSchema::IsParagraphOrBlockUIContainer(T(OwnerIDS::Section)));

    CHECK(TextSchema::IsBlock(T(OwnerIDS::Block)));
    CHECK(TextSchema::IsBlock(T(OwnerIDS::Paragraph)));
    CHECK_FALSE(TextSchema::IsBlock(T(OwnerIDS::Run)));

    CHECK(TextSchema::IsBreak(T(OwnerIDS::LineBreak)));
    CHECK_FALSE(TextSchema::IsBreak(T(OwnerIDS::Run)));
}

// ---------------------------------------------------------------------------
// IsKnownType (:267) -- the literal module-identity test (S1586 data).
// ---------------------------------------------------------------------------
TEST_CASE("S1587: IsKnownType consumes the S1586 module-identity data")
{
    CHECK(TextSchema::IsKnownType(T(OwnerIDS::TextElement)));   // PresentationFramework
    CHECK(TextSchema::IsKnownType(T(OwnerIDS::UIElement)));     // PresentationCore
    CHECK(TextSchema::IsKnownType(T(OwnerIDS::Run)));           // PresentationFramework
    CHECK_FALSE(TextSchema::IsKnownType(vaml::DEPENDENCY_OBJECT_TYPE)); // WindowsBase
    CHECK_FALSE(TextSchema::IsKnownType(vaml::STRING_CONTENT_TYPE_ID)); // CoreLib
    CHECK_FALSE(TextSchema::IsKnownType(vaml::NO_ELEMENT_TYPE));        // null
}

// ---------------------------------------------------------------------------
// GetStandardElementType (:360) -- the ordered walk, both reduce branches, and
// the Invariant.Assert(false) tail.
// ---------------------------------------------------------------------------
TEST_CASE("S1587: GetStandardElementType order + reduceElement + terminal defect")
{
    const auto st = [](OwnerIDS o, bool reduce) {
        return TextSchema::GetStandardElementType(T(o), reduce);
    };

    CHECK(st(OwnerIDS::Run, false) == T(OwnerIDS::Run));
    CHECK(st(OwnerIDS::Span, false) == T(OwnerIDS::Span));
    CHECK(st(OwnerIDS::Hyperlink, false) == T(OwnerIDS::Hyperlink));
    CHECK(st(OwnerIDS::LineBreak, false) == T(OwnerIDS::LineBreak));
    CHECK(st(OwnerIDS::Floater, false) == T(OwnerIDS::Floater));
    CHECK(st(OwnerIDS::Figure, false) == T(OwnerIDS::Figure));
    CHECK(st(OwnerIDS::Paragraph, false) == T(OwnerIDS::Paragraph));
    CHECK(st(OwnerIDS::Section, false) == T(OwnerIDS::Section));
    CHECK(st(OwnerIDS::List, false) == T(OwnerIDS::List));
    CHECK(st(OwnerIDS::Table, false) == T(OwnerIDS::Table));
    CHECK(st(OwnerIDS::ListItem, false) == T(OwnerIDS::ListItem));
    CHECK(st(OwnerIDS::TableColumn, false) == T(OwnerIDS::TableColumn));
    CHECK(st(OwnerIDS::TableRowGroup, false) == T(OwnerIDS::TableRowGroup));
    CHECK(st(OwnerIDS::TableRow, false) == T(OwnerIDS::TableRow));
    CHECK(st(OwnerIDS::TableCell, false) == T(OwnerIDS::TableCell));

    // The two REDUCING branches (:384-387, :419-422).
    CHECK(st(OwnerIDS::InlineUIContainer, false) == T(OwnerIDS::InlineUIContainer));
    CHECK(st(OwnerIDS::InlineUIContainer, true) == T(OwnerIDS::Run));
    CHECK(st(OwnerIDS::BlockUIContainer, false) == T(OwnerIDS::BlockUIContainer));
    CHECK(st(OwnerIDS::BlockUIContainer, true) == T(OwnerIDS::Paragraph));

    // The Assert(false) tail.
    CHECK_THROWS_AS(st(OwnerIDS::AnchoredBlock, false), vaml::TextSchemaDefect);
    CHECK_THROWS_AS(st(OwnerIDS::TextElement, false), vaml::TextSchemaDefect);
    CHECK_THROWS_AS(st(OwnerIDS::Block, false), vaml::TextSchemaDefect);
    CHECK_THROWS_AS(st(OwnerIDS::Inline, false), vaml::TextSchemaDefect);
    CHECK_THROWS_AS(st(OwnerIDS::AccessText, false), vaml::TextSchemaDefect);
    CHECK_THROWS_AS(st(OwnerIDS::FlowDocument, false), vaml::TextSchemaDefect);
    CHECK_THROWS_AS((void)TextSchema::GetStandardElementType(vaml::NO_ELEMENT_TYPE, false),
                    vaml::TextSchemaDefect);
}

// ---------------------------------------------------------------------------
// ClassifyInheritableProperties (:453) / ClassifyNoninheritableProperties (:474).
// ---------------------------------------------------------------------------
TEST_CASE("S1587: ClassifyInheritableProperties walk + terminal defect")
{
    using L = TextSchema::TextPropertyList;
    const auto c = [](OwnerIDS o) { return TextSchema::ClassifyInheritableProperties(T(o)); };

    CHECK(static_cast<int>(c(OwnerIDS::TableCell)) == static_cast<int>(L::InheritableTableCell));
    CHECK(static_cast<int>(c(OwnerIDS::Block)) == static_cast<int>(L::InheritableBlock));
    CHECK(static_cast<int>(c(OwnerIDS::FlowDocument)) == static_cast<int>(L::InheritableBlock));
    CHECK(static_cast<int>(c(OwnerIDS::Paragraph)) == static_cast<int>(L::InheritableBlock));
    CHECK(static_cast<int>(c(OwnerIDS::TextElement)) == static_cast<int>(L::InheritableTextElement));
    CHECK(static_cast<int>(c(OwnerIDS::TableColumn)) == static_cast<int>(L::InheritableTextElement));
    CHECK(static_cast<int>(c(OwnerIDS::Run)) == static_cast<int>(L::InheritableTextElement));
    // Assert(TextElement || TableColumn).
    CHECK_THROWS_AS(c(OwnerIDS::Button), vaml::TextSchemaDefect);
    CHECK_THROWS_AS(c(OwnerIDS::FrameworkElement), vaml::TextSchemaDefect);
}

TEST_CASE("S1587: ClassifyNoninheritableProperties walk + terminal defect")
{
    using L = TextSchema::TextPropertyList;
    const auto c = [](OwnerIDS o) { return TextSchema::ClassifyNoninheritableProperties(T(o)); };

    CHECK(static_cast<int>(c(OwnerIDS::Run)) == static_cast<int>(L::Inline));
    CHECK(static_cast<int>(c(OwnerIDS::Hyperlink)) == static_cast<int>(L::Hyperlink));
    CHECK(static_cast<int>(c(OwnerIDS::Span)) == static_cast<int>(L::Inline));
    CHECK(static_cast<int>(c(OwnerIDS::InlineUIContainer)) == static_cast<int>(L::Inline));
    CHECK(static_cast<int>(c(OwnerIDS::LineBreak)) == static_cast<int>(L::Empty));
    CHECK(static_cast<int>(c(OwnerIDS::Floater)) == static_cast<int>(L::Floater));
    CHECK(static_cast<int>(c(OwnerIDS::Figure)) == static_cast<int>(L::Figure));
    CHECK(static_cast<int>(c(OwnerIDS::Paragraph)) == static_cast<int>(L::Paragraph));
    CHECK(static_cast<int>(c(OwnerIDS::Section)) == static_cast<int>(L::Block));
    CHECK(static_cast<int>(c(OwnerIDS::List)) == static_cast<int>(L::List));
    CHECK(static_cast<int>(c(OwnerIDS::Table)) == static_cast<int>(L::Table));
    CHECK(static_cast<int>(c(OwnerIDS::BlockUIContainer)) == static_cast<int>(L::Block));
    CHECK(static_cast<int>(c(OwnerIDS::ListItem)) == static_cast<int>(L::ListItem));
    CHECK(static_cast<int>(c(OwnerIDS::TableColumn)) == static_cast<int>(L::TableColumn));
    CHECK(static_cast<int>(c(OwnerIDS::TableRowGroup)) == static_cast<int>(L::TableRowGroup));
    CHECK(static_cast<int>(c(OwnerIDS::TableRow)) == static_cast<int>(L::TableRow));
    CHECK(static_cast<int>(c(OwnerIDS::TableCell)) == static_cast<int>(L::TableCell));
    // Assert(false) tail.
    CHECK_THROWS_AS(c(OwnerIDS::TextElement), vaml::TextSchemaDefect);
    CHECK_THROWS_AS(c(OwnerIDS::Block), vaml::TextSchemaDefect);
}

// ---------------------------------------------------------------------------
// IsPropertyIncremental (:745) -- every arm, over real DPs.
// ---------------------------------------------------------------------------
TEST_CASE("S1587: IsPropertyIncremental over every bound type")
{
    const DependencyProperty& dbl =
        inc_dp("S1587IncDouble", ValueType::Double, Value::Double(0.0));
    const DependencyProperty& i32 =
        inc_dp("S1587IncInt32", ValueType::Int32, Value::Int32(0));
    const DependencyProperty& i64 =
        inc_dp("S1587IncInt64", ValueType::Int64, Value::Int64(0));
    const DependencyProperty& thick =
        inc_dp("S1587IncThickness", ValueType::Thickness, Value::Thickness(vaml::Thickness{}));
    const DependencyProperty& str =
        inc_dp("S1587IncString", ValueType::String, Value::String(std::string{}));
    const DependencyProperty& obj =
        inc_dp("S1587IncObject", ValueType::Object, Value::Object(std::string{}));

    CHECK(TextSchema::IsPropertyIncremental(&dbl));
    CHECK(TextSchema::IsPropertyIncremental(&i32));
    CHECK(TextSchema::IsPropertyIncremental(&i64));
    CHECK(TextSchema::IsPropertyIncremental(&thick));
    CHECK_FALSE(TextSchema::IsPropertyIncremental(&str));
    CHECK_FALSE(TextSchema::IsPropertyIncremental(&obj));
    CHECK_FALSE(TextSchema::IsPropertyIncremental(nullptr));
}

// ---------------------------------------------------------------------------
// ValuesAreEqual (:583): the DOUBLE truth table + a bit-pattern fuzz.
// ---------------------------------------------------------------------------
TEST_CASE("S1587: ValuesAreEqual double truth table + fuzz")
{
    const auto eq = [](double a, double b) {
        if (std::isnan(a)) return std::isnan(b);
        if (a != b) return false;
        if (a == 0.0) return std::signbit(a) == std::signbit(b);
        return true;
    };

    // Fixed edges.
    CHECK(TextSchema::ValuesAreEqual(Value::Double(std::nan("")), Value::Double(std::nan(""))));
    CHECK_FALSE(TextSchema::ValuesAreEqual(Value::Double(std::nan("")), Value::Double(1.0)));
    CHECK_FALSE(TextSchema::ValuesAreEqual(Value::Double(0.0), Value::Double(-0.0)));
    CHECK(TextSchema::ValuesAreEqual(Value::Double(1.0), Value::Double(1.0)));
    CHECK(TextSchema::ValuesAreEqual(Value::Double(0.1), Value::Double(0.1)));
    CHECK_FALSE(TextSchema::ValuesAreEqual(Value::Double(1.0), Value::Double(2.0)));

    // Two nulls.
    CHECK(TextSchema::ValuesAreEqual(Value::Null(), Value::Null()));
    CHECK_FALSE(TextSchema::ValuesAreEqual(Value::Null(), Value::Int32(0)));

    // Type mismatch.
    CHECK_FALSE(TextSchema::ValuesAreEqual(Value::Int32(1), Value::Int64(1)));

    // Fuzz: seeded random double bit patterns vs the independent truth table.
    std::mt19937_64 rng(0x51587FULL);
    for (int i = 0; i < 2000; ++i)
    {
        const double a = bits_to_double(rng());
        const double b = bits_to_double(rng());
        CHECK(TextSchema::ValuesAreEqual(Value::Double(a), Value::Double(b)) == eq(a, b));
    }
}

// ---------------------------------------------------------------------------
// ValuesAreEqual: the struct / GridLength / Brush faithful arms + the DIVERGED
// guard.
// ---------------------------------------------------------------------------
TEST_CASE("S1587: ValuesAreEqual structs, GridLength, Brush, and divergence guards")
{
    // Thickness component-wise (each permits NaN).
    CHECK(TextSchema::ValuesAreEqual(Value::Thickness(vaml::Thickness{1, 2, 3, 4}),
                                     Value::Thickness(vaml::Thickness{1, 2, 3, 4})));
    CHECK_FALSE(TextSchema::ValuesAreEqual(Value::Thickness(vaml::Thickness{1, 2, 3, 4}),
                                           Value::Thickness(vaml::Thickness{1, 2, 3, 5})));
    {
        vaml::Thickness t{};
        t.left = static_cast<float>(std::nan(""));
        CHECK(TextSchema::ValuesAreEqual(Value::Thickness(t), Value::Thickness(t)));
    }

    // Point component-wise; Point(NaN,NaN) == itself.
    CHECK(TextSchema::ValuesAreEqual(Value::Point(vaml::Point{1, 2}), Value::Point(vaml::Point{1, 2})));
    CHECK_FALSE(TextSchema::ValuesAreEqual(Value::Point(vaml::Point{1, 2}), Value::Point(vaml::Point{1, 3})));
    {
        vaml::Point p{};
        p.x = static_cast<float>(std::nan(""));
        p.y = static_cast<float>(std::nan(""));
        CHECK(TextSchema::ValuesAreEqual(Value::Point(p), Value::Point(p)));
    }

    // Matrix2D component-wise.
    CHECK(TextSchema::ValuesAreEqual(Value::Matrix2D(vaml::Matrix2D::translation(1, 2)),
                                     Value::Matrix2D(vaml::Matrix2D::translation(1, 2))));
    CHECK_FALSE(TextSchema::ValuesAreEqual(Value::Matrix2D(vaml::Matrix2D::translation(1, 2)),
                                           Value::Matrix2D(vaml::Matrix2D::translation(1, 3))));

    // GridLength: Auto==Auto; Auto != Pixel(0); +0 != -0; unit-kind + value.
    CHECK(TextSchema::ValuesAreEqual(Value::GridLength(vaml::GridLength::Auto()),
                                     Value::GridLength(vaml::GridLength::Auto())));
    CHECK_FALSE(TextSchema::ValuesAreEqual(Value::GridLength(vaml::GridLength::Auto()),
                                           Value::GridLength(vaml::GridLength::Pixel(0.0f))));
    CHECK(TextSchema::ValuesAreEqual(Value::GridLength(vaml::GridLength::Pixel(1.0f)),
                                     Value::GridLength(vaml::GridLength::Pixel(1.0f))));
    CHECK_FALSE(TextSchema::ValuesAreEqual(Value::GridLength(vaml::GridLength::Pixel(0.0f)),
                                           Value::GridLength(vaml::GridLength::Pixel(-0.0f))));

    // SolidColorBrush -> Color (faithful): distinct objects, same color.
    vaml::Color red;
    red.r = 255; red.g = 0; red.b = 0; red.a = 255;
    vaml::Color green;
    green.r = 0; green.g = 255; green.b = 0; green.a = 255;

    auto s1 = std::make_shared<vaml::SolidColorBrush>();
    auto s2 = std::make_shared<vaml::SolidColorBrush>();
    auto s3 = std::make_shared<vaml::SolidColorBrush>();
    (void)s1->set_color(red);
    (void)s2->set_color(red);
    (void)s3->set_color(green);
    CHECK(TextSchema::ValuesAreEqual(Value::Brush(s1), Value::Brush(s2)));
    CHECK_FALSE(TextSchema::ValuesAreEqual(Value::Brush(s1), Value::Brush(s3)));

    // DIVERGENCE GUARD: distinct non-solid brushes with identical content are
    // NOT silently equal (WPF serialized-string arm is DIVERGED -> pointer id).
    auto g1 = std::make_shared<vaml::LinearGradientBrush>();
    auto g2 = std::make_shared<vaml::LinearGradientBrush>();
    CHECK_FALSE(TextSchema::ValuesAreEqual(Value::Brush(g1), Value::Brush(g2)));
    // Different concrete brush types (solid vs gradient) -> false (WPF :618).
    CHECK_FALSE(TextSchema::ValuesAreEqual(Value::Brush(s1), Value::Brush(g1)));

    // DIVERGENCE GUARD: distinct Transform objects with identical content are
    // NOT silently equal (general ToString() arm is DIVERGED -> pointer id).
    auto t1 = std::make_shared<vaml::TranslateTransform>(1.0f, 2.0f);
    auto t2 = std::make_shared<vaml::TranslateTransform>(1.0f, 2.0f);
    CHECK_FALSE(TextSchema::ValuesAreEqual(Value::Transform(t1), Value::Transform(t2)));
}

// ---------------------------------------------------------------------------
// The derived TypeFlags::NonMergeable flag (S1587 D2).
// ---------------------------------------------------------------------------
TEST_CASE("S1587: TypeFlags::NonMergeable is present + derived from parent_of")
{
    using vaml::ElementTypeRegistry;
    using vaml::TypeFlags;
    const ElementTypeRegistry& r = ElementTypeRegistry::global();

    const auto flag = [&r](OwnerIDS o) {
        const vaml::ElementTypeRecord* rec = r.find(T(o));
        REQUIRE(rec != nullptr);
        return vaml::has_type_flag(rec->flags, TypeFlags::NonMergeable);
    };

    CHECK(flag(OwnerIDS::Hyperlink));
    CHECK(flag(OwnerIDS::InlineUIContainer));
    CHECK_FALSE(flag(OwnerIDS::Inline));
    CHECK_FALSE(flag(OwnerIDS::Run));
    CHECK_FALSE(flag(OwnerIDS::Span));
    CHECK_FALSE(flag(OwnerIDS::Paragraph));
    CHECK_FALSE(flag(OwnerIDS::TextElement));
}
