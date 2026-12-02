// TextTreeTextElementNode — implementation. 1:1 with
// PresentationFramework/.../Documents/TextTreeTextElementNode.cs (MIT).

#include "vaml/core/TextTreeTextElementNode.h"

#include "vaml/core/TextElement.h"

namespace vaml {

// TextTreeTextElementNode.cs ctor: parameterless; only _symbolOffsetCache = -1.
TextTreeTextElementNode::TextTreeTextElementNode()
{
    _symbolOffsetCache = -1;
}

int TextTreeTextElementNode::IMELeftEdgeCharCount() const noexcept
{
    // TextTreeTextElementNode.cs: (_textElement == null) ? -1 : _textElement.IMELeftEdgeCharCount.
    return _textElement != nullptr ? _textElement->IMELeftEdgeCharCount() : -1;
}

TextTreeNode* TextTreeTextElementNode::Clone()
{
    // TextTreeTextElementNode.cs Clone (object initializer):
    //   { _symbolCount = _symbolCount, _imeCharCount = _imeCharCount, _textElement = _textElement }
    auto* clone = new TextTreeTextElementNode();
    clone->_symbolCount = _symbolCount;
    clone->_imeCharCount = _imeCharCount;
    clone->_textElement = _textElement;
    return clone;
}

} // namespace vaml
