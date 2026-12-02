#pragma once
// TextContainerChangeEventHandler — 1:1 with PresentationFramework/System/Windows/Documents/
//   TextContainerChangeEventHandler.cs
//   internal delegate void TextContainerChangeEventHandler(object sender,
//                                                          TextContainerChangeEventArgs e);
// TRACKING: S1505 (text engine) — change-notification types.

#include <functional>

#include "vaml/core/export.h"

namespace vaml {

class TextContainerChangeEventArgs;

// WPF (object sender, TextContainerChangeEventArgs e). sender is `void*` because the
// translating code has no universal object base; callers pass the TextContainer*
// (or nullptr) as identity.
using TextContainerChangeEventHandler =
    std::function<void(void* sender, const TextContainerChangeEventArgs& e)>;

} // namespace vaml
