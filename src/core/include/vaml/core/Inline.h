// Inline — abstract inline-level flow element (WPF Documents\Inline.cs,
// public abstract class Inline : TextElement, IAddChild).

#pragma once

#include "vaml/core/TextElement.h"

namespace vaml {

class Inline : public TextElement
{
protected:
    Inline() = default;
};

} // namespace vaml
