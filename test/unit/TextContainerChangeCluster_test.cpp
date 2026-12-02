// S1505 — TextContainer change-notification cluster (WPF Documents *.cs, MIT).
// Proves the leaf dependency types TextContainer's change block + delete/extract
// tree-ops rely on, with NO TextContainer/TextPointer dependency:
//   TextChangeType / PrecursorTextChangeType   (WPF TextChangeType.cs / PrecursorTextChangeType.cs)
//   TextChange                                  (WPF Controls/TextChange.cs)
//   TextContainerChangedEventArgs               (WPF TextContainerChangedEventArgs.cs)
//   TextTreeFixupNode                           (WPF TextTreeFixupNode.cs)
//
// TextContainerChangeEventArgs's ctor freezes an ITextPointer (GetFrozenPointer) and is
// therefore exercised at the TextPointer step (a concrete ITextPointer is required to
// construct one) — a NAMED forward resolution, not a silent omission.
#include "doctest/doctest.h"

#include <memory>

#include "vaml/core/PrecursorTextChangeType.h"
#include "vaml/core/TextChange.h"
#include "vaml/core/TextChangeType.h"
#include "vaml/core/TextContainerChangedEventArgs.h"
#include "vaml/core/TextTreeFixupNode.h"
#include "vaml/core/TextTreeTextNode.h"
#include "vaml/core/TextTreeTextNode.h"
#include "vaml/core/TextTreeTextNode.h"

using namespace vaml;

TEST_CASE("S1505 TextChangeType / PrecursorTextChangeType: exact ordinals")
{
    CHECK(static_cast<int>(TextChangeType::ContentAdded) == 0);
    CHECK(static_cast<int>(TextChangeType::ContentRemoved) == 1);
    CHECK(static_cast<int>(TextChangeType::PropertyModified) == 2);

    // PrecursorTextChangeType binds its first three ordinals to TextChangeType.
    CHECK(static_cast<int>(PrecursorTextChangeType::ContentAdded) ==
          static_cast<int>(TextChangeType::ContentAdded));
    CHECK(static_cast<int>(PrecursorTextChangeType::ContentRemoved) ==
          static_cast<int>(TextChangeType::ContentRemoved));
    CHECK(static_cast<int>(PrecursorTextChangeType::PropertyModified) ==
          static_cast<int>(TextChangeType::PropertyModified));
    // ... then ElementAdded = 3, ElementExtracted = 4.
    CHECK(static_cast<int>(PrecursorTextChangeType::ElementAdded) == 3);
    CHECK(static_cast<int>(PrecursorTextChangeType::ElementExtracted) == 4);
}

TEST_CASE("S1505 TextChange: default fields + accessors")
{
    TextChange change;
    CHECK(change.Offset() == 0);
    CHECK(change.AddedLength() == 0);
    CHECK(change.RemovedLength() == 0);

    change.SetOffset(7);
    change.SetAddedLength(3);
    change.SetRemovedLength(2);
    CHECK(change.Offset() == 7);
    CHECK(change.AddedLength() == 3);
    CHECK(change.RemovedLength() == 2);
}

TEST_CASE("S1505 TextContainerChangedEventArgs: content-add raises the content flag")
{
    TextContainerChangedEventArgs args;
    CHECK_FALSE(args.HasContentAddedOrRemoved());

    args.AddChange(PrecursorTextChangeType::ContentAdded, /*offset*/ 0, /*length*/ 5,
                   /*collectTextChanges*/ true);

    CHECK(args.HasContentAddedOrRemoved());
    REQUIRE(args.Changes().size() == 1);
    const auto& change = args.Changes().at(0);
    CHECK(change->Offset() == 0);
    CHECK(change->AddedLength() == 5);
    CHECK(change->RemovedLength() == 0);
}

TEST_CASE("S1505 TextContainerChangedEventArgs: !collectTextChanges updates ONLY the flag")
{
    TextContainerChangedEventArgs args;
    args.AddChange(PrecursorTextChangeType::ContentAdded, 0, 5, /*collectTextChanges*/ false);

    CHECK(args.HasContentAddedOrRemoved()); // flag is set before the collectTextChanges gate
    CHECK(args.Changes().empty());          // ... but the list is untouched
}

TEST_CASE("S1505 TextContainerChangedEventArgs: removal cancels a prior addition in-place")
{
    SUBCASE("partial cancel")
    {
        TextContainerChangedEventArgs args;
        args.AddChange(PrecursorTextChangeType::ContentAdded, 0, 5, true);
        args.AddChange(PrecursorTextChangeType::ContentRemoved, 0, 3, true);
        // AddedLength = max(0, 5-3) = 2; RemovedLength += max(0, 3-5) = 0.
        REQUIRE(args.Changes().size() == 1);
        const auto& change = args.Changes().at(0);
        CHECK(change->AddedLength() == 2);
        CHECK(change->RemovedLength() == 0);
    }
    SUBCASE("cancel beyond the addition")
    {
        TextContainerChangedEventArgs args;
        args.AddChange(PrecursorTextChangeType::ContentAdded, 0, 2, true);
        args.AddChange(PrecursorTextChangeType::ContentRemoved, 0, 5, true);
        // AddedLength = max(0, 2-5) = 0; RemovedLength += max(0, 5-2) = 3.
        REQUIRE(args.Changes().size() == 1);
        const auto& change = args.Changes().at(0);
        CHECK(change->AddedLength() == 0);
        CHECK(change->RemovedLength() == 3);
    }
}

TEST_CASE("S1505 TextContainerChangedEventArgs: equal add+remove collapses away")
{
    TextContainerChangedEventArgs args;
    args.AddChange(PrecursorTextChangeType::ContentAdded, 4, 3, true);
    args.AddChange(PrecursorTextChangeType::ContentRemoved, 4, 3, true);
    // Fully cancelled -> DeleteChangeIfEmpty removes the entry.
    CHECK(args.Changes().empty());
}

TEST_CASE("S1505 TextContainerChangedEventArgs: property changes are ignored by the list")
{
    TextContainerChangedEventArgs args;
    args.AddChange(PrecursorTextChangeType::PropertyModified, 0, 2, true);
    CHECK(args.Changes().empty());
    CHECK_FALSE(args.HasContentAddedOrRemoved());

    args.SetLocalPropertyValueChanged();
    CHECK(args.HasLocalPropertyValueChange());
}

TEST_CASE("S1505 TextContainerChangedEventArgs: insertion at a lower offset shifts higher ones")
{
    // Existing change at offset 10 (added 2), then insert 5 chars at offset 0.
    TextContainerChangedEventArgs args;
    args.AddChange(PrecursorTextChangeType::ContentAdded, 10, 2, true);
    args.AddChange(PrecursorTextChangeType::ContentAdded, 0, 5, true);

    // The higher change is shifted by the lower insertion's length: 10 + 5 = 15.
    REQUIRE(args.Changes().size() == 2);
    CHECK(args.Changes().count(0) == 1);
    CHECK(args.Changes().count(15) == 1);
    CHECK(args.Changes().at(0)->AddedLength() == 5);
    CHECK(args.Changes().at(15)->AddedLength() == 2);
}

TEST_CASE("S1505 TextContainerChangedEventArgs: an insertion inside a prior one merges left")
{
    // Add 10 chars at offset 0, then add 2 chars at offset 3 (inside the first run).
    TextContainerChangedEventArgs args;
    args.AddChange(PrecursorTextChangeType::ContentAdded, 0, 10, true);
    args.AddChange(PrecursorTextChangeType::ContentAdded, 3, 2, true);

    // MergeTextChangeLeft folds the second into the first: one change, AddedLength 12.
    REQUIRE(args.Changes().size() == 1);
    CHECK(args.Changes().at(0)->AddedLength() == 12);
}

TEST_CASE("S1505 TextContainerChangedEventArgs: deletion merges rightward changes")
{
    // Existing change at offset 5 (added 4), then delete 8 chars at offset 0.
    TextContainerChangedEventArgs args;
    args.AddChange(PrecursorTextChangeType::ContentAdded, 5, 4, true);
    args.AddChange(PrecursorTextChangeType::ContentRemoved, 0, 8, true);

    // The deletion spans offset [0,8) which covers the addition at 5; MergeTextChangeRight
    // removes the addition and folds its counts into the deletion change.
    // Result: one change at 0 with AddedLength 0 and RemovedLength = 8 - cancelled(4) ... :
    //   remove-change: RemovedLength += max(0, 8 - 0) = 8, AddedLength = max(0, 0-8)=0 initially.
    // then MergeTextChangeRight(old=offset5 added4, new=offset0 remove):
    //   addedLengthOverlap = 0 + 8 - 5 = 3; 3 >= 4? no.
    //   new.RemovedLength += (old.RemovedLength(0) - 3) = -3 -> RemovedLength = 8-3 = 5
    //   new.AddedLength += (old.AddedLength(4) - 3) = 1 -> AddedLength = 0+1 = 1
    REQUIRE(args.Changes().size() == 1);
    const auto& change = args.Changes().at(0);
    CHECK(change->AddedLength() == 1);
    CHECK(change->RemovedLength() == 5);
}

TEST_CASE("S1505 TextContainerChangedEventArgs: ElementAdded records two edge changes")
{
    TextContainerChangedEventArgs args;
    // An empty element spanning `length` symbols records a 1-symbol change at each edge.
    args.AddChange(PrecursorTextChangeType::ElementAdded, /*offset*/ 2, /*length*/ 5, true);

    // Changes at offset 2 and offset 2+5-1 = 6, each AddedLength 1 (distinct, non-merging).
    REQUIRE(args.Changes().size() == 2);
    CHECK(args.Changes().at(2)->AddedLength() == 1);
    CHECK(args.Changes().at(6)->AddedLength() == 1);
    CHECK(args.HasContentAddedOrRemoved());
}

TEST_CASE("S1505 TextTreeFixupNode: fixup accessors + fixed base surface")
{
    // Stand-in surrounding nodes (fixup only stores the pointers; never dereferences them).
    TextTreeTextNode prevNode;
    TextTreeTextNode nextNode;
    TextTreeTextNode firstNode;
    TextTreeTextNode lastNode;
    TextTreeNode* prev = &prevNode;
    TextTreeNode* next = &nextNode;
    TextTreeNode* first = &firstNode;
    TextTreeNode* last = &lastNode;

    TextTreeFixupNode fixup(prev, ElementEdge::AfterEnd, next, ElementEdge::BeforeStart, first, last);

    CHECK(fixup.PreviousNode() == prev);
    CHECK(fixup.PreviousEdge() == ElementEdge::AfterEnd);
    CHECK(fixup.NextNode() == next);
    CHECK(fixup.NextEdge() == ElementEdge::BeforeStart);
    CHECK(fixup.FirstContainedNode() == first);
    CHECK(fixup.LastContainedNode() == last);

    // 4-arg ctor: first/last contained nodes default to null.
    TextTreeFixupNode shallow(prev, ElementEdge::AfterStart, next, ElementEdge::BeforeEnd);
    CHECK(shallow.PreviousNode() == prev);
    CHECK(shallow.PreviousEdge() == ElementEdge::AfterStart);
    CHECK(shallow.NextNode() == next);
    CHECK(shallow.NextEdge() == ElementEdge::BeforeEnd);
    CHECK(shallow.FirstContainedNode() == nullptr);
    CHECK(shallow.LastContainedNode() == nullptr);

    // Fixed base surface: no parent, no siblings, no counts, no refs.
    CHECK(fixup.ParentNode() == nullptr);
    CHECK(fixup.ContainedNode() == nullptr);
    CHECK(fixup.LeftChildNode() == nullptr);
    CHECK(fixup.RightChildNode() == nullptr);
    CHECK(fixup.LeftSymbolCount() == 0);
    CHECK(fixup.LeftCharCount() == 0);
    CHECK(fixup.Generation() == 0u);
    CHECK(fixup.SymbolOffsetCache() == -1);
    CHECK(fixup.SymbolCount() == 0);
    CHECK(fixup.IMECharCount() == 0);
    CHECK_FALSE(fixup.BeforeStartReferenceCount());
    CHECK_FALSE(fixup.AfterStartReferenceCount());
    CHECK_FALSE(fixup.BeforeEndReferenceCount());
    CHECK_FALSE(fixup.AfterEndReferenceCount());
}
