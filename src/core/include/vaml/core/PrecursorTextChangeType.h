#pragma once
// PrecursorTextChangeType — 1:1 with PresentationFramework/System/Windows/Documents/
//   PrecursorTextChangeType.cs
//   internal enum PrecursorTextChangeType
//     {
//       ContentAdded     = TextChangeType.ContentAdded,     // 0
//       ContentRemoved   = TextChangeType.ContentRemoved,   // 1
//       PropertyModified = TextChangeType.PropertyModified, // 2
//       ElementAdded,                                       // 3
//       ElementExtracted                                    // 4
//     }
// Ordinals preserved and bound to TextChangeType by construction. These are the
// possible changes added to a change list; ElementAdded/Extracted don't make sense
// after multiple changes are combined.
// TRACKING: S1505 (text engine) — change-notification types.

#include "vaml/core/TextChangeType.h"
#include "vaml/core/export.h"

namespace vaml {

enum class PrecursorTextChangeType
{
    ContentAdded = static_cast<int>(TextChangeType::ContentAdded),
    ContentRemoved = static_cast<int>(TextChangeType::ContentRemoved),
    PropertyModified = static_cast<int>(TextChangeType::PropertyModified),
    ElementAdded,
    ElementExtracted,
};

} // namespace vaml
