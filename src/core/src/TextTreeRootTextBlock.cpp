// TextTreeRootTextBlock — 1:1 with TextTreeRootTextBlock.cs (PresentationFramework, MIT).
#include "vaml/core/TextTreeRootTextBlock.h"

#include "vaml/core/TextTreeTextBlock.h"

namespace vaml {

TextTreeRootTextBlock::TextTreeRootTextBlock()
{
    // Allocate an initial block with just two characters -- one for each edge
    // of the root node. The block grows when/if additional content is added.
    TextTreeTextBlock* block = new TextTreeTextBlock(2);
    block->InsertAtNode(this, ElementEdge::AfterStart);
}

} // namespace vaml
