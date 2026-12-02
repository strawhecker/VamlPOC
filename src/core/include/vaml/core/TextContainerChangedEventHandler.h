#pragma once
// TextContainerChangedEventHandler — 1:1 with PresentationFramework/System/Windows/Documents/
//   TextContainerChangedEventHandler.cs
//   internal delegate void TextContainerChangedEventHandler(object sender,
//                                                           TextContainerChangedEventArgs e);
// TRACKING: S1505 (text engine) — change-notification types.

#include <functional>

#include "vaml/core/export.h"

namespace vaml {

class TextContainerChangedEventArgs;

// WPF (object sender, TextContainerChangedEventArgs e). sender is `void*` (no universal
// object base in the translation); callers pass the TextContainer* (or nullptr).
using TextContainerChangedEventHandler =
    std::function<void(void* sender, const TextContainerChangedEventArgs& e)>;

} // namespace vaml
