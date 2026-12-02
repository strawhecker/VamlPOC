#pragma once

// VAML :: core :: TextPointerContext
// 1:1 with WPF src/Microsoft.DotNet.Wpf/src/PresentationFramework/
//   System/Windows/Documents/TextPointerContext.cs
//   (public enum TextPointerContext { None=0, Text=1, EmbeddedElement=2,
//    ElementStart=3, ElementEnd=4 }). Ordinals preserved; EXACTLY 5 members.
//
// TRACKING: S1505 (text engine foundational enum).

namespace vaml {

enum class TextPointerContext
{
    None            = 0,
    Text            = 1,
    EmbeddedElement = 2,
    ElementStart    = 3,
    ElementEnd      = 4,
};

} // namespace vaml
