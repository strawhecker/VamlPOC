#pragma once

// VAML :: core :: ElementEdge
// 1:1 with WPF src/Microsoft.DotNet.Wpf/src/PresentationFramework/
//   System/Windows/Documents/ElementEdge.cs
//   [Flags] internal enum ElementEdge : byte
//     { BeforeStart = 1, AfterStart = 2, BeforeEnd = 4, AfterEnd = 8 }.
// Ordinals preserved. [Flags] => bitmask semantics (operator| / operator&).
//
// TRACKING: S1505 (text engine foundational enum; used by ITextPointer /
//   TextPointer.MoveToElementEdge).

namespace vaml {

enum class ElementEdge : unsigned char
{
    BeforeStart = 1,
    AfterStart  = 2,
    BeforeEnd   = 4,
    AfterEnd    = 8,
};

constexpr ElementEdge operator|(ElementEdge a, ElementEdge b) noexcept
{
    return static_cast<ElementEdge>(
        static_cast<unsigned char>(a) | static_cast<unsigned char>(b));
}

constexpr ElementEdge operator&(ElementEdge a, ElementEdge b) noexcept
{
    return static_cast<ElementEdge>(
        static_cast<unsigned char>(a) & static_cast<unsigned char>(b));
}

} // namespace vaml
