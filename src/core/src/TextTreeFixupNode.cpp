// TextTreeFixupNode — concrete bodies (WPF TextTreeFixupNode.cs).
#include "vaml/core/TextTreeFixupNode.h"

namespace vaml {

TextTreeFixupNode::TextTreeFixupNode(TextTreeNode* previousNode, ElementEdge previousEdge,
                                     TextTreeNode* nextNode, ElementEdge nextEdge)
    : TextTreeFixupNode(previousNode, previousEdge, nextNode, nextEdge, nullptr, nullptr)
{
}

TextTreeFixupNode::TextTreeFixupNode(TextTreeNode* previousNode, ElementEdge previousEdge,
                                     TextTreeNode* nextNode, ElementEdge nextEdge,
                                     TextTreeNode* firstContainedNode, TextTreeNode* lastContainedNode)
    : previousNode_(previousNode),
      previousEdge_(previousEdge),
      nextNode_(nextNode),
      nextEdge_(nextEdge),
      firstContainedNode_(firstContainedNode),
      lastContainedNode_(lastContainedNode)
{
}

// TextTreeFixupNode.cs: Clone — Invariant.Assert(false, "Unexpected call ..."); return null.
TextTreeNode* TextTreeFixupNode::Clone()
{
    assert(false); // "Unexpected call to TextTreeFixupNode.Clone!"
    return nullptr;
}

// TextTreeFixupNode.cs: GetPointerContext — Invariant.Assert(false); return None.
TextPointerContext TextTreeFixupNode::GetPointerContext(LogicalDirection /*direction*/)
{
    assert(false); // "Unexpected call to TextTreeFixupNode.GetPointerContext!"
    return TextPointerContext::None;
}

} // namespace vaml
