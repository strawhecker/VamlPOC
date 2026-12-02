// TextTreeObjectNode — 1:1 with TextTreeObjectNode.cs (PresentationFramework, MIT).
#include "vaml/core/TextTreeObjectNode.h"

namespace vaml {

TextTreeObjectNode::TextTreeObjectNode(DependencyObject* embeddedObject)
    : embeddedObject_(embeddedObject)
{
}

TextTreeNode* TextTreeObjectNode::Clone()
{
    return new TextTreeObjectNode(embeddedObject_);
}

} // namespace vaml
