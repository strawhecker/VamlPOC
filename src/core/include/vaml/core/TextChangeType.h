#pragma once
// TextChangeType — 1:1 with PresentationFramework/System/Windows/Documents/TextChangeType.cs
//   internal enum TextChangeType
//     { ContentAdded, ContentRemoved, PropertyModified }
// Ordinals preserved (ContentAdded=0, ContentRemoved=1, PropertyModified=2).
// Specifies the type of change applied to TextContainer content.
// TRACKING: S1505 (text engine) — change-notification types.

#include "vaml/core/export.h"

namespace vaml {

enum class TextChangeType
{
    /// <summary>New content was inserted.</summary>
    ContentAdded = 0,

    /// <summary>Content was deleted.</summary>
    ContentRemoved = 1,

    /// <summary>A local DependencyProperty value changed.</summary>
    PropertyModified = 2,
};

} // namespace vaml
