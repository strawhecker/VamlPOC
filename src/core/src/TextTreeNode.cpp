// TextTreeNode.cpp — S1505 concrete bodies for TextTreeNode (WPF TextTreeNode.cs,
// PresentationFramework, MIT).
//
// Implements the members that run purely on the abstract accessors + the bool
// edge-reference-count flags, plus the collaborator-bound members
// (GetTextTree / GetDependencyParent / GetLogicalTreeNode / InsertAtPosition) that
// walk the concrete TextTreeRootNode / TextTreeTextElementNode / TextTreeObjectNode /
// TextPointer cluster.
#include <cassert>

#include "vaml/core/TextTreeNode.h"

#include "vaml/core/DependencyObject.h"
#include "vaml/core/FrameworkElement.h"
#include "vaml/core/TextContainer.h"
#include "vaml/core/TextElement.h"
#include "vaml/core/TextTreeObjectNode.h"
#include "vaml/core/TextTreeRootNode.h"
#include "vaml/core/TextTreeTextElementNode.h"

namespace vaml {

// TextTreeNode.cs: GetTextTree — walks containing nodes to the root, returns its
// TextContainer.
TextContainer* TextTreeNode::GetTextTree()
{
    SplayTreeNode* node = this;

    for (;;)
    {
        SplayTreeNode* containingNode = node->GetContainingNode();
        if (containingNode == nullptr)
        {
            break;
        }
        node = containingNode;
    }

    return static_cast<TextTreeRootNode*>(node)->GetTextContainer();
}

// TextTreeNode.cs: GetDependencyParent — closest DependencyObject scoping a node
// (an enclosing TextTreeTextElementNode's TextElement, else TextContainer.Parent).
DependencyObject* TextTreeNode::GetDependencyParent()
{
    SplayTreeNode* node = this;
    DependencyObject* parent = nullptr;

    for (;;)
    {
        TextTreeTextElementNode* elementNode = dynamic_cast<TextTreeTextElementNode*>(node);
        if (elementNode != nullptr)
        {
            parent = elementNode->GetTextElement();
            assert(parent != nullptr); // "TextElementNode has null TextElement!"
            break;
        }

        SplayTreeNode* containingNode = node->GetContainingNode();
        if (containingNode == nullptr)
        {
            parent = static_cast<TextTreeRootNode*>(node)->GetTextContainer()->Parent(); // may be null
            break;
        }

        node = containingNode;
    }

    return parent;
}

// TextTreeNode.cs: GetLogicalTreeNode — closest Logical Tree Node (an embedded
// FrameworkElement, an enclosing TextElement, else TextContainer.Parent).
DependencyObject* TextTreeNode::GetLogicalTreeNode()
{
    TextTreeObjectNode* objectNode = dynamic_cast<TextTreeObjectNode*>(this);
    if (objectNode != nullptr)
    {
        DependencyObject* embedded = objectNode->EmbeddedElement();
        if (dynamic_cast<FrameworkElement*>(embedded) != nullptr)
        {
            return embedded;
        }
    }

    SplayTreeNode* node = this;
    DependencyObject* logicalTreeNode = nullptr;

    for (;;)
    {
        TextTreeTextElementNode* textElementNode = dynamic_cast<TextTreeTextElementNode*>(node);
        if (textElementNode != nullptr)
        {
            logicalTreeNode = textElementNode->GetTextElement();
            break;
        }

        SplayTreeNode* containingNode = node->GetContainingNode();
        if (containingNode == nullptr)
        {
            logicalTreeNode = static_cast<TextTreeRootNode*>(node)->GetTextContainer()->Parent();
            break;
        }

        node = containingNode;
    }

    return logicalTreeNode;
}

// TextTreeNode.cs: InsertAtPosition(position) => InsertAtNode(position.Node, position.Edge).
// RESOLVED BY the TextPointer step: the concrete TextPointer (System.Windows.Documents
// TextPointer, ~4280-line class) supplies Node()/Edge(); TextPointer.h is currently a
// forward-resolvable MINIMAL REAL. The node cluster below does not depend on it.

// TextTreeNode.cs: GetEdgeFromOffsetNoBias -> GetEdgeFromOffset(offset, Forward).
int TextTreeNode::GetEdgeFromOffsetNoBias(int nodeOffset)
{
    return GetEdgeFromOffset(nodeOffset, LogicalDirection::Forward);
}

// TextTreeNode.cs GetEdgeFromOffset. Branch order matters: a zero-width node keys off
// the bias; otherwise offset 0 / SymbolCount / 1 / (SymbolCount - 1) map to
// BeforeStart / AfterEnd / AfterStart / BeforeEnd respectively.
int TextTreeNode::GetEdgeFromOffset(int nodeOffset, LogicalDirection bias)
{
    ElementEdge edge;

    if (SymbolCount() == 0)
    {
        edge = (bias == LogicalDirection::Forward) ? ElementEdge::AfterEnd : ElementEdge::BeforeStart;
    }
    else if (nodeOffset == 0)
    {
        edge = ElementEdge::BeforeStart;
    }
    else if (nodeOffset == SymbolCount())
    {
        edge = ElementEdge::AfterEnd;
    }
    else if (nodeOffset == 1)
    {
        edge = ElementEdge::AfterStart;
    }
    else
    {
        assert(nodeOffset == SymbolCount() - 1);
        edge = ElementEdge::BeforeEnd;
    }

    return static_cast<int>(edge);
}

// TextTreeNode.cs GetOffsetFromEdge.
int TextTreeNode::GetOffsetFromEdge(ElementEdge edge)
{
    int offset;

    switch (edge)
    {
    case ElementEdge::BeforeStart:
        offset = 0;
        break;
    case ElementEdge::AfterStart:
        offset = 1;
        break;
    case ElementEdge::BeforeEnd:
        offset = SymbolCount() - 1;
        break;
    case ElementEdge::AfterEnd:
        offset = SymbolCount();
        break;
    default:
        offset = 0;
        assert(false); // "Bad ElementEdge value!"
        break;
    }

    return offset;
}

// TextTreeNode.cs IncrementReferenceCount(ElementEdge).
TextTreeNode* TextTreeNode::IncrementReferenceCount(ElementEdge edge)
{
    return IncrementReferenceCount(edge, +1);
}

// TextTreeNode.cs IncrementReferenceCount(ElementEdge, bool).
TextTreeNode* TextTreeNode::IncrementReferenceCount(ElementEdge edge, bool delta)
{
    return IncrementReferenceCount(edge, delta ? 1 : 0);
}

// TextTreeNode.cs IncrementReferenceCount(ElementEdge, int). Sets the boolean edge
// flag (the reference-count object model is the INT_EDGE_REF_COUNT==off variant -> bool).
TextTreeNode* TextTreeNode::IncrementReferenceCount(ElementEdge edge, int delta)
{
    assert(delta >= 0);

    if (delta > 0)
    {
        switch (edge)
        {
        case ElementEdge::BeforeStart:
            SetBeforeStartReferenceCount(true);
            break;
        case ElementEdge::AfterStart:
            SetAfterStartReferenceCount(true);
            break;
        case ElementEdge::BeforeEnd:
            SetBeforeEndReferenceCount(true);
            break;
        case ElementEdge::AfterEnd:
            SetAfterEndReferenceCount(true);
            break;
        default:
            assert(false); // "Bad ElementEdge value!"
            break;
        }
    }

    return this;
}

// TextTreeNode.cs DecrementReferenceCount is virtual with an empty body under
// INT_EDGE_REF_COUNT==off (the full decrement/assert body is guarded). Only
// TextTreeTextNode overrides it (to merge adjacent text nodes on the 1->0 transition).
void TextTreeNode::DecrementReferenceCount(ElementEdge /*edge*/)
{
}

} // namespace vaml
