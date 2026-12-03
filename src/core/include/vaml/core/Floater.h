// Floater -- an anchored block that flows with the text
//   (WPF Documents\Floater.cs, public class Floater : AnchoredBlock).
//
// S1586: REAL type with the source-exact base chain Floater : AnchoredBlock.
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/AnchoredBlock.h"

namespace vaml {

class Floater : public AnchoredBlock
{
public:
    Floater() = default;
};

} // namespace vaml
