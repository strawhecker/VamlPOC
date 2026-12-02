#pragma once

// VAML :: core :: LogicalDirection
// 1:1 with WPF PresentationCore/System/Windows/Documents/LogicalDirection.cs
//   (public enum LogicalDirection { Backward, Forward }). Ordinals preserved.
//
// TRACKING: S1505 (text engine foundational enum).

namespace vaml {

enum class LogicalDirection
{
    Backward = 0,
    Forward  = 1,
};

} // namespace vaml
