// Block — abstract block-level flow element (WPF Documents\Block.cs,
// public abstract class Block : TextElement, IAddChild).

#pragma once

#include "vaml/core/TextElement.h"

namespace vaml {

class Block : public TextElement
{
protected:
    Block() = default;
};

} // namespace vaml
