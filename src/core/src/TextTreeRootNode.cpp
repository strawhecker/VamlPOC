// TextTreeRootNode — 1:1 with TextTreeRootNode.cs (PresentationFramework, MIT).
#include "vaml/core/TextTreeRootNode.h"

namespace vaml {

TextTreeRootNode::TextTreeRootNode(TextContainer* tree)
    : tree_(tree),
      symbolCount_(2),
      caretUnitBoundaryCacheOffset_(-1)
{
}

TextTreeNode* TextTreeRootNode::Clone()
{
    // Root node is never involved in delete operations; Clone is unreachable.
    return nullptr;
}

} // namespace vaml
