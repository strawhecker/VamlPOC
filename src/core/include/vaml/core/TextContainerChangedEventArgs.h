#pragma once
// TextContainerChangedEventArgs — 1:1 with PresentationFramework/System/Windows/Documents/
//   TextContainerChangedEventArgs.cs
// The arguments sent when a TextChanged event is fired in a TextContainer.
//
// C++ mapping of the WPF `SortedList<int, TextChange> Changes`:
//   std::map<int, std::shared_ptr<TextChange>>  — ordered by offset (SortedList order),
//   shared_ptr gives the C# reference-object lifetime the merge algorithm relies on
//   (a change removed from the list is kept alive by the local reference until the
//   enclosing method returns), so reference semantics are preserved exactly.
//
// PROPERTY_CHANGES is NOT defined in this WPF source: `TextChange` carries only
// Offset/AddedLength/RemovedLength (no PropertyCount / SetPropertyCount), so the
// `#if PROPERTY_CHANGES` arms of the merge code are compiled out of WPF. The faithful
// translation therefore implements the non-PROPERTY_CHANGES branch only.
// TRACKING: S1505 (text engine) — change-notification types.

#include <map>
#include <memory>

#include "vaml/core/PrecursorTextChangeType.h"
#include "vaml/core/TextChange.h"
#include "vaml/core/export.h"

namespace vaml {

class VAML_CORE_EXPORT TextContainerChangedEventArgs
{
public:
    using ChangeMap = std::map<int, std::shared_ptr<TextChange>>;

    TextContainerChangedEventArgs();

    // Called by TextElement when a local property value changes.
    void SetLocalPropertyValueChanged();

    // Adds a new change to the Delta list.
    void AddChange(PrecursorTextChangeType textChange, int offset, int length,
                   bool collectTextChanges);

    // Returns true if at least one of the changes is content added/removed rather
    // than a local dependency-property value change.
    [[nodiscard]] bool HasContentAddedOrRemoved() const noexcept { return hasContentAddedOrRemoved_; }

    // Returns true if the collection contains one or more local-property-value changes.
    [[nodiscard]] bool HasLocalPropertyValueChange() const noexcept { return hasLocalPropertyValueChange_; }

    // List of TextChanges representing the aggregate changes made to the container.
    [[nodiscard]] ChangeMap& Changes() noexcept { return changes_; }
    [[nodiscard]] const ChangeMap& Changes() const noexcept { return changes_; }

private:
    // Private helpers (TextContainerChangedEventArgs.cs Private Methods region).
    void AddChangeToList(PrecursorTextChangeType textChange, int offset, int length);
    void DeleteChangeIfEmpty(TextChange& change);
    bool MergeTextChangeLeft(TextChange& oldChange, TextChange& newChange, bool isDeletion,
                             int length);
    void MergeTextChangeRight(TextChange& oldChange, TextChange& newChange, int offset, int length);

    // std::map index helpers mirroring SortedList<int,TextChange>.{IndexOfKey,Values,...}.
    [[nodiscard]] int IndexOfKey(int key) const;
    [[nodiscard]] std::shared_ptr<TextChange>& Values(int index);
    [[nodiscard]] TextChange& valueAt(int index);
    void Remove(int key) { changes_.erase(key); }
    [[nodiscard]] int Count() const noexcept { return static_cast<int>(changes_.size()); }

    // true if at least one change is content added/removed.
    bool hasContentAddedOrRemoved_ = false;

    // True if the collection contains one or more local-property-value changes.
    bool hasLocalPropertyValueChange_ = false;

    ChangeMap changes_;
};

} // namespace vaml
