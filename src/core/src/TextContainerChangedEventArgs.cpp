// TextContainerChangedEventArgs — concrete bodies (WPF TextContainerChangedEventArgs.cs).
//
// Faithful translation of the non-PROPERTY_CHANGES branch (that symbol is undefined in
// the WPF source — see the header note). SortedList<int,TextChange> -> std::map with
// shared_ptr values to preserve C# reference-object lifetime through the merge.
#include "vaml/core/TextContainerChangedEventArgs.h"

#include <algorithm>
#include <iterator>

namespace vaml {

TextContainerChangedEventArgs::TextContainerChangedEventArgs() = default;

// TextContainerChangedEventArgs.cs: SetLocalPropertyValueChanged.
void TextContainerChangedEventArgs::SetLocalPropertyValueChanged()
{
    hasLocalPropertyValueChange_ = true;
}

// TextContainerChangedEventArgs.cs: AddChange.
void TextContainerChangedEventArgs::AddChange(PrecursorTextChangeType textChange, int offset,
                                              int length, bool collectTextChanges)
{
    if (textChange == PrecursorTextChangeType::ContentAdded ||
        textChange == PrecursorTextChangeType::ElementAdded ||
        textChange == PrecursorTextChangeType::ContentRemoved ||
        textChange == PrecursorTextChangeType::ElementExtracted)
    {
        hasContentAddedOrRemoved_ = true;
    }

    if (!collectTextChanges)
    {
        return;
    }

    // We only want to add or remove the edges for empty elements (and ElementAdded /
    // ElementExtracted are only used with empty elements). Note the order matters.
    if (textChange == PrecursorTextChangeType::ElementAdded)
    {
        AddChangeToList(textChange, offset, 1);
        AddChangeToList(textChange, offset + length - 1, 1);
    }
    else if (textChange == PrecursorTextChangeType::ElementExtracted)
    {
        AddChangeToList(textChange, offset + length - 1, 1);
        AddChangeToList(textChange, offset, 1);
    }
    else if (textChange == PrecursorTextChangeType::PropertyModified)
    {
        // ignore property changes
        return;
    }
    else
    {
        AddChangeToList(textChange, offset, length);
    }
}

// TextContainerChangedEventArgs.cs Private Methods: AddChangeToList (non-PROPERTY_CHANGES).
void TextContainerChangedEventArgs::AddChangeToList(PrecursorTextChangeType textChange, int offset,
                                                    int length)
{
    int offsetDelta = 0; // Value by which to adjust other offsets in list
    int curIndex;        // loop counter
    std::shared_ptr<TextChange> change;
    bool isDeletion = false;

    //
    // Is there already a change at this offset in our list?  If so, use it.
    //
    int keyIndex = IndexOfKey(offset);
    if (keyIndex != -1)
    {
        change = Values(keyIndex);
    }
    else
    {
        change = std::make_shared<TextChange>();
        change->SetOffset(offset);
        changes_.emplace(offset, change);
        keyIndex = IndexOfKey(offset);
    }

    //
    // Merge values from new change into empty or pre-existing change.
    //
    if (textChange == PrecursorTextChangeType::ContentAdded ||
        textChange == PrecursorTextChangeType::ElementAdded)
    {
        change->SetAddedLength(change->AddedLength() + length);
        offsetDelta = length;
    }
    else if (textChange == PrecursorTextChangeType::ContentRemoved ||
             textChange == PrecursorTextChangeType::ElementExtracted)
    {
        // Any deletions made after an addition just cancel out the earlier addition.
        change->SetRemovedLength(change->RemovedLength() +
                                 std::max(0, length - change->AddedLength()));
        change->SetAddedLength(std::max(0, change->AddedLength() - length));

        offsetDelta = -length;
        isDeletion = true;
    }

    //
    // Done with simple case. Now look for changes that intersect.
    //
    if (keyIndex > 0 && textChange != PrecursorTextChangeType::PropertyModified)
    {
        curIndex = keyIndex - 1;
        std::shared_ptr<TextChange> mergedChange;
        while (curIndex >= 0)
        {
            std::shared_ptr<TextChange> prevChangePtr = Values(curIndex);
            if (prevChangePtr->Offset() + prevChangePtr->AddedLength() >= offset)
            {
                if (MergeTextChangeLeft(*prevChangePtr, *change, isDeletion, length))
                {
                    mergedChange = prevChangePtr;
                }
            }
            curIndex--;
        }
        if (mergedChange != nullptr)
        {
            // the change got merged. Use the merged change as the basis for righthand merging.
            change = mergedChange;
        }
        // changes may have been deleted, so update the index of the change we're working with
        keyIndex = IndexOfKey(change->Offset());
    }

    curIndex = keyIndex + 1;
    if (isDeletion && curIndex < Count())
    {
        while (curIndex < Count() && valueAt(curIndex).Offset() <= offset + length)
        {
            // offset and length must be passed because if we've also merged left, we haven't
            // yet adjusted indices. MergeTextChangeRight always removes Values[curIndex] from
            // the list, so we don't increment curIndex.
            std::shared_ptr<TextChange> oldChangePtr = Values(curIndex);
            MergeTextChangeRight(*oldChangePtr, *change, offset, length);
        }
        // changes may have been deleted, so update the index of the change we're working with
        keyIndex = IndexOfKey(change->Offset());
    }

    // Update all changes to reflect new offsets.
    // If offsetDelta is positive, go right to left; otherwise, go left to right.
    // To avoid nasty N-squared perf, create a new list instead of moving things within
    // the old one.
    if (offsetDelta != 0)
    {
        ChangeMap newChanges;
        for (curIndex = 0; curIndex < Count(); curIndex++)
        {
            std::shared_ptr<TextChange> curChange = Values(curIndex);
            if (curIndex > keyIndex)
            {
                curChange->SetOffset(curChange->Offset() + offsetDelta);
            }
            newChanges.emplace(curChange->Offset(), curChange);
        }
        changes_ = std::move(newChanges);
    }

    DeleteChangeIfEmpty(*change);
}

// TextContainerChangedEventArgs.cs: DeleteChangeIfEmpty (non-PROPERTY_CHANGES).
void TextContainerChangedEventArgs::DeleteChangeIfEmpty(TextChange& change)
{
    if (change.AddedLength() == 0 && change.RemovedLength() == 0)
    {
        changes_.erase(change.Offset());
    }
}

// TextContainerChangedEventArgs.cs: MergeTextChangeLeft (non-PROPERTY_CHANGES).
// returns true if the change merged into an earlier insertion.
bool TextContainerChangedEventArgs::MergeTextChangeLeft(TextChange& oldChange, TextChange& newChange,
                                                        bool isDeletion, int length)
{
    if (oldChange.Offset() + oldChange.AddedLength() >= newChange.Offset())
    {
        // If any text was deleted in the new change, adjust the added count of the previous
        // change accordingly. The removed count of the new change must be adjusted by the
        // same amount.
        if (isDeletion)
        {
            int overlap = oldChange.AddedLength() - (newChange.Offset() - oldChange.Offset());
            int cancelledCount = std::min(overlap, newChange.RemovedLength());
            oldChange.SetAddedLength(oldChange.AddedLength() - cancelledCount);
            oldChange.SetRemovedLength(oldChange.RemovedLength() + (length - cancelledCount));
        }
        else
        {
            oldChange.SetAddedLength(oldChange.AddedLength() + length);
        }
        // We've merged the data from the new change into an older one, so we can
        // delete the change from the list.
        Remove(newChange.Offset());
        return true;
    }
    return false;
}

// TextContainerChangedEventArgs.cs: MergeTextChangeRight (non-PROPERTY_CHANGES).
void TextContainerChangedEventArgs::MergeTextChangeRight(TextChange& oldChange, TextChange& newChange,
                                                         int offset, int length)
{
    // If the old change is an addition, find the length of the overlap
    // and adjust the addition and new deletion counts accordingly.
    int addedLengthOverlap = oldChange.AddedLength() > 0 ? offset + length - oldChange.Offset() : 0;

    if (addedLengthOverlap >= oldChange.AddedLength())
    {
        // old change is entirely within new one
        newChange.SetRemovedLength(newChange.RemovedLength() +
                                   (oldChange.RemovedLength() - oldChange.AddedLength()));
        Remove(oldChange.Offset());
    }
    else
    {
        newChange.SetRemovedLength(newChange.RemovedLength() +
                                   (oldChange.RemovedLength() - addedLengthOverlap));
        newChange.SetAddedLength(newChange.AddedLength() +
                                 (oldChange.AddedLength() - addedLengthOverlap));
        Remove(oldChange.Offset());
    }
}

// std::map index helper mirroring SortedList.IndexOfKey (-1 if absent).
int TextContainerChangedEventArgs::IndexOfKey(int key) const
{
    const auto it = changes_.find(key);
    if (it == changes_.end())
    {
        return -1;
    }
    return static_cast<int>(std::distance(changes_.begin(), it));
}

// std::map index helper mirroring SortedList.Values[index].
std::shared_ptr<TextChange>& TextContainerChangedEventArgs::Values(int index)
{
    auto it = changes_.begin();
    std::advance(it, index);
    return it->second;
}

TextChange& TextContainerChangedEventArgs::valueAt(int index)
{
    return *Values(index);
}

} // namespace vaml
