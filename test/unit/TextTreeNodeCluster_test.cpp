// S1505 — TextTreeNode concrete node cluster (WPF Documents *.cs, MIT).
// Exercises the four concrete SplayTreeNode leaves over the already-tested
// SplayTreeNode core, with NO TextContainer/TextPointer dependency:
//   TextTreeRootNode        (WPF TextTreeRootNode.cs)
//   TextTreeTextNode        (WPF TextTreeTextNode.cs)
//   TextTreeObjectNode      (WPF TextTreeObjectNode.cs)
//   TextTreeTextElementNode (WPF TextTreeTextElementNode.cs)
#include "doctest/doctest.h"

#include <cstdint>
#include <string>

#include "vaml/core/DependencyObject.h"
#include "vaml/core/ElementEdge.h"
#include "vaml/core/LogicalDirection.h"
#include "vaml/core/TextElement.h"
#include "vaml/core/TextPointerContext.h"
#include "vaml/core/TextTreeObjectNode.h"
#include "vaml/core/TextTreeRootNode.h"
#include "vaml/core/TextTreeTextElementNode.h"
#include "vaml/core/TextTreeTextNode.h"

namespace {

// Concrete TextElement — TextElement's ctor is protected, so a derived test type
// is the way to feed IMELeftEdgeCharCount through TextTreeTextElementNode.
class TestTextElement : public vaml::TextElement
{
public:
    TestTextElement() = default;
};

} // namespace

TEST_CASE("S1505 TextTreeRootNode: ctor + tree-global surface")
{
    vaml::TextTreeRootNode root(nullptr);

    // Root carries two imaginary element edges.
    CHECK(root.SymbolCount() == 2);
    CHECK(root.GetTextContainer() == nullptr);
    CHECK(root.ParentNode() == nullptr);
    CHECK(root.GetPointerContext(vaml::LogicalDirection::Forward) == vaml::TextPointerContext::None);

    // root is never removed -> Clone is unreachable / null.
    CHECK(root.Clone() == nullptr);

    // Symbol offset is always 0.
    CHECK(root.SymbolOffsetCache() == 0);

    // Editable counters.
    root.SetSymbolCount(7);
    CHECK(root.SymbolCount() == 7);
    root.SetIMECharCount(4);
    CHECK(root.IMECharCount() == 4);
    root.SetGeneration(3u);
    CHECK(root.Generation() == 3u);
    root.SetPositionGeneration(9u);
    CHECK(root.PositionGeneration() == 9u);

    // LayoutGeneration invalidates the caret-unit boundary cache.
    root.SetCaretUnitBoundaryCache(true);
    root.SetCaretUnitBoundaryCacheOffset(5);
    CHECK(root.CaretUnitBoundaryCache());
    CHECK(root.CaretUnitBoundaryCacheOffset() == 5);
    root.SetLayoutGeneration(11u);
    CHECK(root.LayoutGeneration() == 11u);
    CHECK(root.CaretUnitBoundaryCacheOffset() == -1);

    // Root edges are never referenced.
    CHECK_FALSE(root.BeforeStartReferenceCount());
    CHECK_FALSE(root.AfterEndReferenceCount());
}

TEST_CASE("S1505 TextTreeTextNode: clone / context / char count")
{
    vaml::TextTreeTextNode node;
    CHECK(node.SymbolOffsetCache() == -1);
    CHECK(node.GetPointerContext(vaml::LogicalDirection::Forward) == vaml::TextPointerContext::Text);

    // Zero-width node: Clone returns null (no point allocating an unreferenced clone).
    CHECK(node.SymbolCount() == 0);
    CHECK(node.Clone() == nullptr);

    // A positive-width node clones with the same symbol count.
    node.SetSymbolCount(4);
    CHECK(node.IMECharCount() == 4); // IMECharCount tracks SymbolCount for text nodes.
    vaml::TextTreeNode* clone = node.Clone();
    REQUIRE(clone != nullptr);
    CHECK(clone->SymbolCount() == 4);
    CHECK(clone->GetPointerContext(vaml::LogicalDirection::Backward) == vaml::TextPointerContext::Text);
    delete clone;
}

TEST_CASE("S1505 TextTreeObjectNode: fixed-width embedded-object leaf")
{
    vaml::DependencyObject embedded;
    vaml::TextTreeObjectNode node(&embedded);

    CHECK(node.EmbeddedElement() == &embedded);
    CHECK(node.SymbolCount() == 1);          // fixed at 1
    CHECK(node.IMECharCount() == 1);         // fixed at 1
    CHECK(node.SymbolOffsetCache() == -1);
    CHECK(node.GetPointerContext(vaml::LogicalDirection::Forward) == vaml::TextPointerContext::EmbeddedElement);
    CHECK(node.GetPointerContext(vaml::LogicalDirection::Backward) == vaml::TextPointerContext::EmbeddedElement);

    // Only the outer BeforeStart / AfterEnd edges exist.
    CHECK_FALSE(node.BeforeStartReferenceCount());
    CHECK_FALSE(node.AfterEndReferenceCount());
    CHECK_FALSE(node.AfterStartReferenceCount());
    CHECK_FALSE(node.BeforeEndReferenceCount());
    node.SetBeforeStartReferenceCount(true);
    node.SetAfterEndReferenceCount(true);
    CHECK(node.BeforeStartReferenceCount());
    CHECK(node.AfterEndReferenceCount());

    // Clone carries the same embedded element.
    vaml::TextTreeNode* clone = node.Clone();
    REQUIRE(clone != nullptr);
    auto* objectClone = dynamic_cast<vaml::TextTreeObjectNode*>(clone);
    REQUIRE(objectClone != nullptr);
    CHECK(objectClone->EmbeddedElement() == &embedded);
    CHECK(objectClone->SymbolCount() == 1);
    delete clone;
}

TEST_CASE("S1505 TextTreeTextElementNode: TextElement wrapper + edge counts")
{
    TestTextElement element;
    element.SetIMELeftEdgeCharCount(3);

    // ctor is parameterless (WPF): symbol count / ime char count default to 0.
    vaml::TextTreeTextElementNode node;
    CHECK(node.SymbolCount() == 0);
    CHECK(node.IMECharCount() == 0);
    CHECK(node.SymbolOffsetCache() == -1);
    CHECK(node.GetTextElement() == nullptr);
    CHECK(node.IMELeftEdgeCharCount() == -1);   // null element -> -1

    node.SetTextElement(&element);
    CHECK(node.GetTextElement() == &element);
    CHECK(node.IMELeftEdgeCharCount() == 3);
    CHECK(node.get_IMELeftEdgeCharCount() == 3); // base hook used by SplayTreeNode::GetIMECharOffset

    // LeftCharCount is an independent stored field (not computed).
    node.SetLeftCharCount(12);
    CHECK(node.LeftCharCount() == 12);
    node.SetLeftSymbolCount(2);
    CHECK(node.LeftSymbolCount() == 2);
    CHECK(node.LeftCharCount() == 12); // unaffected by LeftSymbolCount

    // ElementStart (Forward) / ElementEnd (Backward).
    node.SetSymbolCount(5);
    node.SetIMECharCount(5);
    CHECK(node.GetPointerContext(vaml::LogicalDirection::Forward) == vaml::TextPointerContext::ElementStart);
    CHECK(node.GetPointerContext(vaml::LogicalDirection::Backward) == vaml::TextPointerContext::ElementEnd);

    // All four edges are tracked (set true then observed).
    CHECK_FALSE(node.BeforeStartReferenceCount());
    node.SetBeforeStartReferenceCount(true);
    node.SetAfterStartReferenceCount(true);
    node.SetBeforeEndReferenceCount(true);
    node.SetAfterEndReferenceCount(true);
    CHECK(node.BeforeStartReferenceCount());
    CHECK(node.AfterStartReferenceCount());
    CHECK(node.BeforeEndReferenceCount());
    CHECK(node.AfterEndReferenceCount());

    // Clone copies symbolCount / imeCharCount / textElement.
    vaml::TextTreeNode* clone = node.Clone();
    REQUIRE(clone != nullptr);
    auto* elementClone = dynamic_cast<vaml::TextTreeTextElementNode*>(clone);
    REQUIRE(elementClone != nullptr);
    CHECK(elementClone->SymbolCount() == 5);
    CHECK(elementClone->IMECharCount() == 5);
    CHECK(elementClone->GetTextElement() == &element);
    delete clone;

    // A lone node is the leftmost sibling of its (nonexistent) tree.
    CHECK(node.IsFirstSibling());
}
