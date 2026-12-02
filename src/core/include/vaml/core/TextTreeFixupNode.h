#pragma once
// TextTreeFixupNode — 1:1 with PresentationFramework/System/Windows/Documents/
//   TextTreeFixupNode.cs
//   internal class TextTreeFixupNode : TextTreeNode
//
// Fixup nodes never actually appear in live trees. Whenever nodes are removed from the
// tree, we parent them to a fixup node whose job it is to serve as a guide for any
// orphaned TextPositions that might later need to find their way back to the tree.
//
// Every accessor either returns a fixed value or asserts: fixup nodes have no parent,
// no siblings, no contained nodes, no symbol/char counts, and are never referenced by
// TextPositions. Setters Invariant.Assert(false) in WPF -> C++ assert(false).
// TRACKING: S1505 (text engine) — node layer.

#include <cassert>
#include <cstdint>

#include "vaml/core/TextTreeNode.h"
#include "vaml/core/export.h"

namespace vaml {

class VAML_CORE_EXPORT TextTreeFixupNode : public TextTreeNode
{
public:
    // Creates a new TextTreeFixupNode instance.
    // previousNode/Edge should point to the node TextPositions will move to after
    // synchronizing against the deleted content.
    TextTreeFixupNode(TextTreeNode* previousNode, ElementEdge previousEdge, TextTreeNode* nextNode,
                      ElementEdge nextEdge);

    // This ctor should only be called when extracting a single TextTreeTextElementNode.
    // first/lastContainedNode point to the first and last contained nodes of an
    // extracted element node. Positions may move into these nodes.
    TextTreeFixupNode(TextTreeNode* previousNode, ElementEdge previousEdge, TextTreeNode* nextNode,
                      ElementEdge nextEdge, TextTreeNode* firstContainedNode,
                      TextTreeNode* lastContainedNode);

    // --- TextTreeNode abstract ---
    TextTreeNode* Clone() override; // Invariant.Assert(false) -> assert(false)
    TextPointerContext GetPointerContext(LogicalDirection direction) override; // asserts

    // --- SplayTreeNode accessors (fixup nodes have none of these) ---
    SplayTreeNode* ParentNode() const override
    {
        return nullptr;
    }
    void SetParentNode(SplayTreeNode*) override { assert(false); /* "FixupNode" */ }

    SplayTreeNode* ContainedNode() const override { return nullptr; }
    void SetContainedNode(SplayTreeNode*) override { assert(false); /* "FixupNode" */ }

    int LeftSymbolCount() const override { return 0; }
    void SetLeftSymbolCount(int) override { assert(false); /* "FixupNode" */ }

    int LeftCharCount() const override { return 0; }
    void SetLeftCharCount(int) override { assert(false); /* "FixupNode" */ }

    SplayTreeNode* LeftChildNode() const override { return nullptr; }
    void SetLeftChildNode(SplayTreeNode*) override { assert(false); /* "FixupNode" */ }

    SplayTreeNode* RightChildNode() const override { return nullptr; }
    void SetRightChildNode(SplayTreeNode*) override { assert(false); /* "FixupNode" */ }

    std::uint32_t Generation() const override { return 0; }
    void SetGeneration(std::uint32_t) override { assert(false); /* "FixupNode" */ }

    int SymbolOffsetCache() const override { return -1; }
    void SetSymbolOffsetCache(int) override { assert(false); /* "FixupNode" */ }

    int SymbolCount() const override { return 0; }
    void SetSymbolCount(int) override { assert(false); /* "FixupNode" */ }

    int IMECharCount() const override { return 0; }
    void SetIMECharCount(int) override { assert(false); /* "FixupNode" */ }

    // Fixup nodes are never referenced by TextPositions.
    bool BeforeStartReferenceCount() const override { return false; }
    void SetBeforeStartReferenceCount(bool) override { assert(false); }
    bool AfterStartReferenceCount() const override { return false; }
    void SetAfterStartReferenceCount(bool) override { assert(false); }
    bool BeforeEndReferenceCount() const override { return false; }
    void SetBeforeEndReferenceCount(bool) override { assert(false); }
    bool AfterEndReferenceCount() const override { return false; }
    void SetAfterEndReferenceCount(bool) override { assert(false); }

    // --- Internal Properties (fixup guidance) ---
    // The node TextPositions with Backward gravity should move to when leaving the
    // deleted content.
    [[nodiscard]] TextTreeNode* PreviousNode() const noexcept { return previousNode_; }
    [[nodiscard]] ElementEdge PreviousEdge() const noexcept { return previousEdge_; }

    // The node TextPositions with Forward gravity should move to when leaving the
    // deleted content.
    [[nodiscard]] TextTreeNode* NextNode() const noexcept { return nextNode_; }
    [[nodiscard]] ElementEdge NextEdge() const noexcept { return nextEdge_; }

    // If this fixup is for a single TextElementNode extraction, the first contained
    // node of the extracted element node (else null).
    [[nodiscard]] TextTreeNode* FirstContainedNode() const noexcept { return firstContainedNode_; }
    [[nodiscard]] TextTreeNode* LastContainedNode() const noexcept { return lastContainedNode_; }

private:
    // The node immediately preceding the deleted content parented by this fixup node.
    TextTreeNode* previousNode_;
    // The edge immediately preceding the deleted content.
    ElementEdge previousEdge_;
    // The node immediately following the deleted content.
    TextTreeNode* nextNode_;
    // The edge immediately following the deleted content.
    ElementEdge nextEdge_;
    // If this fixup is for a single TextElementNode extraction, the first contained node.
    TextTreeNode* firstContainedNode_;
    // If this fixup is for a single TextElementNode extraction, the last contained node.
    TextTreeNode* lastContainedNode_;
};

} // namespace vaml
