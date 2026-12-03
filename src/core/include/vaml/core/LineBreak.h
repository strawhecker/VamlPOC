// LineBreak -- an explicit line break inline (WPF Documents\LineBreak.cs,
//   public class LineBreak : Inline).
//
// S1586: REAL type with the source-exact base chain LineBreak : Inline.
// It carries NO content in WPF (it is the break itself), so it has no members
// beyond the base -- and it is a distinct type id all the same (TextSchema's
// IsBreak keys on exactly this type, TextSchema.cs:388-390).
//
// ADR-018: ZERO new locks.

#pragma once

#include "vaml/core/Inline.h"

namespace vaml {

class LineBreak : public Inline
{
public:
    LineBreak() = default;
};

} // namespace vaml
