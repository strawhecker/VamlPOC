// S1505 — TextContainer node-layer seams (WPF System/Windows/Documents/TextContainer.cs, MIT).
//
// STEP 1 white-box test of the tree-global seams shared by TextContainer + TextPointer:
//   InternalSymbolCount / SymbolCount / IMECharCount / Generation / PositionGeneration /
//   LayoutGeneration / RootTextBlock / PlainTextOnly / EmptyDeadPositionList / AssertTree /
//   GetContentHashCode / GetNodeAndEdgeAtOffset (+) / AdjustForZeroWidthNode.
//
// The seams are pure functions of the splay-node layer, so the test seeds a node tree
// directly (via the TextContainerSeamTestAccess white-box friend) and exercises the
// offset->(node,edge) resolution. The pointer-creating / change-block virtuals (which need
// the concrete TextPointer + change machinery, authored at steps 7/8) are given TEST-ONLY
// forward doubles below so the class is instantiable here. Those doubles NEVER ship in the
// library and are removed by the step that lands the real bodies.
#include "doctest/doctest.h"

#include <cstdint>

#include "vaml/core/DependencyObject.h"
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/ElementEdge.h"
#include "vaml/core/ITextPointer.h"
#include "vaml/core/LogicalDirection.h"
#include "vaml/core/SplayTreeNode.h"
#include "vaml/core/StaticTextPointer.h"
#include "vaml/core/TextContainer.h"
#include "vaml/core/TextPointerContext.h"
#include "vaml/core/TextTreeRootNode.h"
#include "vaml/core/TextTreeTextNode.h"
#include "vaml/core/Value.h"

namespace vaml {

// White-box access (friend declared in TextContainer.h) — seeds the private root node.
struct TextContainerSeamTestAccess
{
    static TextTreeRootNode*& root(TextContainer& c) { return c._rootNode; }
};

// --- TEST-ONLY forward doubles (removed at step 7/8 when the real bodies land) ---
void TextContainer::BeginChange() {}
void TextContainer::BeginChangeNoUndo() {}
void TextContainer::EndChange() {}
void TextContainer::EndChange(bool) {}
ITextPointer* TextContainer::CreatePointerAtOffset(int, LogicalDirection) { return nullptr; }
ITextPointer* TextContainer::CreatePointerAtCharOffset(int, LogicalDirection) { return nullptr; }
ITextPointer* TextContainer::CreateDynamicTextPointer(StaticTextPointer, LogicalDirection) { return nullptr; }
StaticTextPointer TextContainer::CreateStaticPointerAtOffset(int) { return StaticTextPointer::Null; }
TextPointerContext TextContainer::GetPointerContext(StaticTextPointer, LogicalDirection)
{
    return TextPointerContext::None;
}
int TextContainer::GetOffsetToPosition(StaticTextPointer, StaticTextPointer) { return 0; }
int TextContainer::GetTextInRun(StaticTextPointer, LogicalDirection, char16_t*, int, int) { return 0; }
Value TextContainer::GetAdjacentElement(StaticTextPointer, LogicalDirection) { return Value::Null(); }
DependencyObject* TextContainer::GetParent(StaticTextPointer) { return nullptr; }
StaticTextPointer TextContainer::CreatePointer(StaticTextPointer, int) { return StaticTextPointer::Null; }
StaticTextPointer TextContainer::GetNextContextPosition(StaticTextPointer, LogicalDirection)
{
    return StaticTextPointer::Null;
}
int TextContainer::CompareTo(StaticTextPointer, StaticTextPointer) { return 0; }
int TextContainer::CompareTo(StaticTextPointer, ITextPointer*) { return 0; }
Value TextContainer::GetValue(StaticTextPointer, DependencyProperty*) { return Value::Null(); }
ITextPointer* TextContainer::Start() { return nullptr; }
ITextPointer* TextContainer::End() { return nullptr; }

} // namespace vaml

namespace {

// Frees a seeded node tree (parent -> contained subtree, left/right siblings).
void free_tree(vaml::SplayTreeNode* node)
{
    if (node == nullptr)
    {
        return;
    }
    free_tree(node->LeftChildNode());
    free_tree(node->RightChildNode());
    free_tree(node->ContainedNode());
    delete node;
}

} // namespace

TEST_CASE("S1505 TextContainer node seams: ctor / flags / counts / generations / RootTextBlock")
{
    vaml::TextContainer c(nullptr, false);

    // No root node yet -> InternalSymbolCount == 2 (the two imaginary root edges).
    CHECK(c.InternalSymbolCount() == 2);
    CHECK(c.SymbolCount() == 0);        // ITextContainer count excludes the root.
    CHECK(c.IMECharCount() == 0);
    CHECK(c.GetContentHashCode() == 2);
    CHECK(c.PlainTextOnly() == false);
    CHECK(c.IsReadOnly() == false);
    CHECK(c.RootNode() == nullptr);

    // Seed the root node (lazily created by DemandCreatePositionState in production).
    auto* root = new vaml::TextTreeRootNode(&c);
    vaml::TextContainerSeamTestAccess::root(c) = root;

    CHECK(c.RootNode() == root);
    CHECK(c.InternalSymbolCount() == 2);   // fresh root carries its two edge symbols.
    CHECK(c.SymbolCount() == 0);
    CHECK(c.IMECharCount() == 0);
    CHECK(c.Generation() == 0);
    CHECK(c.PositionGeneration() == 0);
    CHECK(c.LayoutGeneration() == 0);
    CHECK(c.RootTextBlock() == nullptr);   // DemandCreateText has not run.

    // Generation / PositionGeneration / LayoutGeneration are faithful projections.
    root->SetGeneration(5);
    root->SetPositionGeneration(3);
    root->SetLayoutGeneration(7);
    CHECK(c.Generation() == 5);
    CHECK(c.PositionGeneration() == 3);
    CHECK(c.LayoutGeneration() == 7);

    // NextLayoutGeneration bumps only the layout generation.
    c.NextLayoutGeneration();
    CHECK(c.LayoutGeneration() == 8);
    CHECK(c.Generation() == 5);

    // EmptyDeadPositionList / AssertTree are the faithful REFCOUNT/DEBUG_SLOW-gated no-ops.
    c.EmptyDeadPositionList();
    c.AssertTree();

    // plainTextOnly ctor flag.
    vaml::TextContainer plain(nullptr, true);
    CHECK(plain.PlainTextOnly() == true);

    free_tree(root);
    vaml::TextContainerSeamTestAccess::root(c) = nullptr;
}

TEST_CASE("S1505 TextContainer GetNodeAndEdgeAtOffset: root edges (empty + one text node)")
{
    // --- Empty document: InternalSymbolCount == 2, so the only legal offset is 1. ---
    {
        vaml::TextContainer c(nullptr, false);
        auto* root = new vaml::TextTreeRootNode(&c);
        vaml::TextContainerSeamTestAccess::root(c) = root;

        vaml::SplayTreeNode* node = nullptr;
        vaml::ElementEdge edge = vaml::ElementEdge::AfterEnd;
        c.GetNodeAndEdgeAtOffset(1, node, edge);

        CHECK(node == root);
        CHECK(edge == vaml::ElementEdge::AfterStart);

        free_tree(root);
        vaml::TextContainerSeamTestAccess::root(c) = nullptr;
    }

    // --- Root + a single 5-symbol text node: root.SymbolCount == 7, offsets 1..6. ---
    {
        vaml::TextContainer c(nullptr, false);
        auto* root = new vaml::TextTreeRootNode(&c);
        vaml::TextContainerSeamTestAccess::root(c) = root;
        auto* text = new vaml::TextTreeTextNode();
        text->SetSymbolCount(5);
        text->SetParentNode(root);
        root->SetContainedNode(text);
        root->SetSymbolCount(7);

        CHECK(c.InternalSymbolCount() == 7);

        vaml::SplayTreeNode* node = nullptr;
        vaml::ElementEdge edge = vaml::ElementEdge::AfterEnd;

        c.GetNodeAndEdgeAtOffset(1, node, edge); // AfterStart of the root.
        CHECK(node == root);
        CHECK(edge == vaml::ElementEdge::AfterStart);

        c.GetNodeAndEdgeAtOffset(6, node, edge); // BeforeEnd of the root.
        CHECK(node == root);
        CHECK(edge == vaml::ElementEdge::BeforeEnd);

        free_tree(root);
        vaml::TextContainerSeamTestAccess::root(c) = nullptr;
    }
}

TEST_CASE("S1505 TextContainer GetNodeAndEdgeAtOffset: splits a text node at an interior offset")
{
    vaml::TextContainer c(nullptr, false);
    auto* root = new vaml::TextTreeRootNode(&c);
    vaml::TextContainerSeamTestAccess::root(c) = root;
    auto* text = new vaml::TextTreeTextNode();
    text->SetSymbolCount(5);
    text->SetParentNode(root);
    root->SetContainedNode(text);
    root->SetSymbolCount(7);

    // Offset 4 lies inside the run (internal offset 1..5 spans the text node) -> the node is
    // split and the BeforeStart edge of the left half is returned (TextContainer.cs).
    vaml::SplayTreeNode* node = nullptr;
    vaml::ElementEdge edge = vaml::ElementEdge::AfterEnd;
    c.GetNodeAndEdgeAtOffset(4, node, edge);

    REQUIRE(node != nullptr);
    CHECK(dynamic_cast<vaml::TextTreeTextNode*>(node) != nullptr);
    CHECK(edge == vaml::ElementEdge::BeforeStart);
    // The left half of the split carries the first 3 symbols (split at localOffset 3).
    CHECK(node->SymbolCount() == 2);

    free_tree(root);
    vaml::TextContainerSeamTestAccess::root(c) = nullptr;
}
