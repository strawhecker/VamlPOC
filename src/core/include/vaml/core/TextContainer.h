#pragma once
// TextContainer — 1:1 with PresentationFramework/System/Windows/Documents/TextContainer.cs
// (internal, 3,642 lines). The linear-text document; splay-tree store + undo + events.
// TRACKING: S1505.
//
// STEP 1 (node-layer seams shared by TextContainer + TextPointer). This header carries
// the faithful tree-global seams that are pure functions of the splay-node layer:
//   InternalSymbolCount / SymbolCount / IMECharCount / Generation / PositionGeneration /
//   LayoutGeneration / RootTextBlock / PlainTextOnly / EmptyDeadPositionList / AssertTree /
//   GetContentHashCode / NextLayoutGeneration / GetNodeAndEdgeAtOffset (+) / AdjustForZeroWidthNode.
// The pointer-creating / change-block bodies (which need the concrete TextPointer, the
// change-block machinery and TextSchema) stay forward-resolvable and are authored at their
// OWN steps (TextPointer concrete -> step 7; TextContainer body build -> step 8). They are
// declared here so the type surface is complete; no STUB — each undefined virtual is a
// named forward resolution, never a silent placeholder.

#include <cassert>
#include <cstdint>

#include "vaml/core/ElementEdge.h"
#include "vaml/core/ITextContainer.h"
#include "vaml/core/SplayTreeNode.h"
#include "vaml/core/TextTreeRootNode.h"
#include "vaml/core/TextTreeTextNode.h"
#include "vaml/core/TextTreeTextElementNode.h"
#include "vaml/core/export.h"

namespace vaml {

class DependencyObject;
class TextElement;
class TextPointer;
class TextTreeRootTextBlock;
class TextRange;
class Highlights;
class ITextView;
class ITextSelection;
class UndoManager;
class DependencyProperty;

class VAML_CORE_EXPORT TextContainer : public ITextContainer
{
public:
    // TextContainer.cs ctor `internal TextContainer(DependencyObject parent, bool plainTextOnly)`.
    TextContainer(DependencyObject* parent, bool plainTextOnly);
    ~TextContainer() override;

    // ---- Change notifications (bodies land with the container body build, step 8) ----
    void BeginChange() override;
    void BeginChangeNoUndo() override;
    void EndChange() override;
    void EndChange(bool skipEvents) override;

    // ---- Pointer creation / navigation (bodies land with TextPointer concrete, step 7/8) ----
    ITextPointer* CreatePointerAtOffset(int offset, LogicalDirection direction) override;
    ITextPointer* CreatePointerAtCharOffset(int charOffset, LogicalDirection direction) override;
    ITextPointer* CreateDynamicTextPointer(StaticTextPointer position, LogicalDirection direction) override;
    StaticTextPointer CreateStaticPointerAtOffset(int offset) override;
    TextPointerContext GetPointerContext(StaticTextPointer pointer, LogicalDirection direction) override;
    int GetOffsetToPosition(StaticTextPointer position1, StaticTextPointer position2) override;
    int GetTextInRun(StaticTextPointer position, LogicalDirection direction,
                     char16_t* textBuffer, int startIndex, int count) override;
    Value GetAdjacentElement(StaticTextPointer position, LogicalDirection direction) override;
    DependencyObject* GetParent(StaticTextPointer position) override;
    StaticTextPointer CreatePointer(StaticTextPointer position, int offset) override;
    StaticTextPointer GetNextContextPosition(StaticTextPointer position, LogicalDirection direction) override;
    int CompareTo(StaticTextPointer position1, StaticTextPointer position2) override;
    int CompareTo(StaticTextPointer position1, ITextPointer* position2) override;
    Value GetValue(StaticTextPointer position, DependencyProperty* formattingProperty) override;

    // ---- Properties (real now — pure projections of _rootNode / _flags) ----
    bool IsReadOnly() const override { return CheckFlags(Flags::ReadOnly); }
    ITextPointer* Start() override;
    ITextPointer* End() override;
    DependencyObject* Parent() override { return _parent; }
    vaml::Highlights* Highlights() override { return _highlights; }
    ITextSelection* TextSelection() override { return _textSelection; }
    void set_TextSelection(ITextSelection* value) override { _textSelection = value; }
    vaml::UndoManager* UndoManager() override { return _undoManager; }
    ITextView* TextView() override { return _textview; }
    void set_TextView(ITextView* value) override { _textview = value; }
    int SymbolCount() const override { return InternalSymbolCount() - 2; } // root node excluded
    int IMECharCount() const override { return _rootNode == nullptr ? 0 : _rootNode->IMECharCount(); }
    std::uint32_t Generation() const override;

    // ---- Node-layer seams (step 1) — faithful bodies over the splay-node layer ----
    // The symbol count for the entire tree, including the private root node (2 edge symbols).
    int InternalSymbolCount() const { return _rootNode == nullptr ? 2 : _rootNode->SymbolCount(); }
    // Like Generation, but only bumped when a change could affect positions (deletes/inserts).
    std::uint32_t PositionGeneration() const;
    // Like Generation, but bumped on each layout-related TextElement property change.
    std::uint32_t LayoutGeneration() const;
    // A tree of TextTreeTextBlocks used to store raw text (null until DemandCreateText).
    TextTreeRootTextBlock* RootTextBlock();
    // Set in the ctor. If true, only plain text may be inserted and perf optimizations apply.
    bool PlainTextOnly() const { return CheckFlags(Flags::PlainTextOnly); }
    // Checks for finalized positions and decrements their nodes' ref counts (refcount-gated).
    void EmptyDeadPositionList();
    // Debug-only tree walk. Bounded under DEBUG_SLOW (undefined in this translation).
    void AssertTree();
    // Hash code identifying the current content state; used to flag undo-code errors.
    int GetContentHashCode() const { return InternalSymbolCount(); }
    // Increments the tree's layout generation counter.
    void NextLayoutGeneration() { _rootNode->SetLayoutGeneration(_rootNode->LayoutGeneration() + 1); }

    // The root node — contains all content. May be null until DemandCreatePositionState.
    TextTreeRootNode* RootNode() { return _rootNode; }

    // GetNodeAndEdgeAtOffset (TextContainer.cs) — finds a node/edge pair matching a symbol
    // offset; splits a text node when the pair falls inside it. The out-params replace the
    // C# `out SplayTreeNode node, out ElementEdge edge`.
    void GetNodeAndEdgeAtOffset(int offset, SplayTreeNode*& node, ElementEdge& edge);
    void GetNodeAndEdgeAtOffset(int offset, bool splitNode, SplayTreeNode*& node, ElementEdge& edge);

private:
    // Test-only white-box access to the private root (the construction test at step 7 needs
    // to seed a node tree without the not-yet-built pointer/change machinery). No runtime effect.
    friend struct TextContainerSeamTestAccess;

    // TextContainer.cs AdjustForZeroWidthNode — adjust a node matching a symbol offset to the
    // correct member of a zero-width/adjoining text-node pair.
    SplayTreeNode* AdjustForZeroWidthNode(SplayTreeNode* node, ElementEdge edge);

    // Lazily allocates the root node (needed once a position is requested).
    void DemandCreatePositionState()
    {
        if (_rootNode == nullptr)
        {
            _rootNode = new TextTreeRootNode(this);
        }
    }

    // TextContainer.cs Flags [System.Flags] private enum Flags.
    enum class Flags : int
    {
        None = 0,
        ReadOnly = 0x1,          // Set during the Change event callback — edits disallowed.
        PlainTextOnly = 0x2,     // Set in the ctor.
        CollectTextChanges = 0x4 // Passed to TextContainerChangedEventArgs.
    };

    void SetFlags(bool value, Flags flags)
    {
        _flags = value ? static_cast<Flags>(static_cast<int>(_flags) | static_cast<int>(flags))
                       : static_cast<Flags>(static_cast<int>(_flags) & ~static_cast<int>(flags));
    }
    bool CheckFlags(Flags flags) const
    {
        return (static_cast<int>(_flags) & static_cast<int>(flags)) == static_cast<int>(flags);
    }

    // Parent DependencyObject supplied in ctor. May be null.
    DependencyObject* _parent;
    // Root node of the tree. Lazy allocated when the first position is requested.
    TextTreeRootNode* _rootNode = nullptr;
    // Collection of highlights applied to content (lazy-alloc lands with the Highlights cluster).
    vaml::Highlights* _highlights = nullptr;
    // TextView associated with this TextContainer.
    ITextView* _textview = nullptr;
    // Undo manager associated with this TextContainer. May be null.
    vaml::UndoManager* _undoManager = nullptr;
    // TextSelection associated with this container.
    ITextSelection* _textSelection = nullptr;
    // Boolean flags, set with the Flags enum.
    Flags _flags = Flags::None;
};

// ============================================================================
// Inline faithful bodies for the node-layer seams (TextContainer.cs).
// ============================================================================

inline TextContainer::TextContainer(DependencyObject* parent, bool plainTextOnly)
    : _parent(parent)
{
    SetFlags(plainTextOnly, Flags::PlainTextOnly);
}

inline TextContainer::~TextContainer() = default;

// TextContainer.cs Generation — asserts a root node exists, returns its generation.
inline std::uint32_t TextContainer::Generation() const
{
    assert(_rootNode != nullptr); // "Asking for Generation before root node create!"
    return _rootNode->Generation();
}

// TextContainer.cs PositionGeneration.
inline std::uint32_t TextContainer::PositionGeneration() const
{
    assert(_rootNode != nullptr); // "Asking for PositionGeneration before root node create!"
    return _rootNode->PositionGeneration();
}

// TextContainer.cs LayoutGeneration.
inline std::uint32_t TextContainer::LayoutGeneration() const
{
    assert(_rootNode != nullptr); // "Asking for LayoutGeneration before root node create!"
    return _rootNode->LayoutGeneration();
}

// TextContainer.cs RootTextBlock.
inline TextTreeRootTextBlock* TextContainer::RootTextBlock()
{
    assert(_rootNode != nullptr); // "Asking for TextBlocks before root node create!"
    return _rootNode->RootTextBlock();
}

// TextContainer.cs EmptyDeadPositionList. The entire C# body is inside
// `#if REFCOUNT_DEAD_TEXTPOINTERS`, which is undefined in this translation, so the method
// is a faithful no-op under that configuration (NOT a placeholder).
inline void TextContainer::EmptyDeadPositionList()
{
}

// TextContainer.cs AssertTree. The entire C# body is inside `#if DEBUG_SLOW`, undefined
// here, so the method is a faithful no-op under this configuration.
inline void TextContainer::AssertTree()
{
}

// TextContainer.cs GetNodeAndEdgeAtOffset(offset) — forwards splitNode = true.
inline void TextContainer::GetNodeAndEdgeAtOffset(int offset, SplayTreeNode*& node, ElementEdge& edge)
{
    GetNodeAndEdgeAtOffset(offset, true /* splitNode */, node, edge);
}

// TextContainer.cs GetNodeAndEdgeAtOffset(offset, splitNode, out node, out edge).
inline void TextContainer::GetNodeAndEdgeAtOffset(int offset, bool splitNode,
                                                  SplayTreeNode*& node, ElementEdge& edge)
{
    int nodeOffset;
    int siblingTreeOffset;
    bool checkZeroWidthNode;

    // Offset zero/SymbolCount-1 are before/after the root node — illegal positions.
    assert(offset >= 1 && offset <= this->InternalSymbolCount() - 1); // "Bogus symbol offset!"

    checkZeroWidthNode = false;

    // Find the node.
    node = _rootNode;
    nodeOffset = 0;

    // Each iteration walks through one tree.
    while (true)
    {
        // Fix up the node's SymbolOffsetCache while we are doing the work already.
        assert(node->Generation() != _rootNode->Generation() ||
               node->SymbolOffsetCache() == -1 ||
               node->SymbolOffsetCache() == nodeOffset); // "Bad node offset cache!"

        node->SetGeneration(_rootNode->Generation());
        node->SetSymbolOffsetCache(nodeOffset);

        if (offset == nodeOffset)
        {
            edge = ElementEdge::BeforeStart;
            checkZeroWidthNode = true;
            break;
        }
        if (dynamic_cast<TextTreeRootNode*>(node) != nullptr ||
            dynamic_cast<TextTreeTextElementNode*>(node) != nullptr)
        {
            if (offset == nodeOffset + 1)
            {
                edge = ElementEdge::AfterStart;
                break;
            }
            if (offset == nodeOffset + node->SymbolCount() - 1)
            {
                edge = ElementEdge::BeforeEnd;
                break;
            }
        }
        if (offset == nodeOffset + node->SymbolCount())
        {
            edge = ElementEdge::AfterEnd;
            checkZeroWidthNode = true;
            break;
        }

        // No child node? That means we are inside a TextTreeTextNode.
        if (node->ContainedNode() == nullptr)
        {
            assert(dynamic_cast<TextTreeTextNode*>(node) != nullptr); // inside a text node
            // Need to split the TextTreeTextNode (a character buried inside a single node).
            if (splitNode)
            {
                node = static_cast<TextTreeTextNode*>(node)->Split(offset - nodeOffset, ElementEdge::AfterEnd);
            }
            edge = ElementEdge::BeforeStart;
            break;
        }

        // Need to look into one of the child nodes.
        node = node->ContainedNode();
        nodeOffset += 1; // Skip over the parent element start edge.

        // Walk down the sibling tree.
        node = node->GetSiblingAtOffset(offset - nodeOffset, siblingTreeOffset);
        nodeOffset += siblingTreeOffset;
    }

    // If we are on a zero-width TextTreeTextNode we need some special handling.
    if (checkZeroWidthNode)
    {
        node = AdjustForZeroWidthNode(node, edge);
    }
}

// TextContainer.cs AdjustForZeroWidthNode.
inline SplayTreeNode* TextContainer::AdjustForZeroWidthNode(SplayTreeNode* node, ElementEdge edge)
{
    TextTreeTextNode* textNode = dynamic_cast<TextTreeTextNode*>(node);
    SplayTreeNode* nextNode;
    SplayTreeNode* previousNode;

    if (textNode == nullptr)
    {
        assert(node->SymbolCount() > 0); // "Only TextTreeTextNodes may have zero symbol counts!"
        return node;
    }

    if (textNode->SymbolCount() == 0)
    {
        // At most two consecutive zero-width text nodes (one per gravity); pick the following.
        nextNode = textNode->GetNextNode();
        if (nextNode != nullptr)
        {
            if (!textNode->BeforeStartReferenceCount())
            {
                // node and nextNode are logically one text run; choose the following one.
                node = nextNode;
            }
        }
    }
    else if (edge == ElementEdge::BeforeStart)
    {
        if (textNode->AfterEndReferenceCount())
        {
            // Case A. Check for a previous zero-width node.
            previousNode = textNode->GetPreviousNode();
            if (previousNode != nullptr && previousNode->SymbolCount() == 0 &&
                !static_cast<TextTreeNode*>(previousNode)->AfterEndReferenceCount())
            {
                assert(dynamic_cast<TextTreeTextNode*>(previousNode) != nullptr);
                node = previousNode;
            }
        }
    }
    else // edge == ElementEdge::AfterEnd
    {
        if (textNode->BeforeStartReferenceCount())
        {
            // Case B. Check for a following zero-width node.
            nextNode = textNode->GetNextNode();
            if (nextNode != nullptr && nextNode->SymbolCount() == 0 &&
                !static_cast<TextTreeNode*>(nextNode)->BeforeStartReferenceCount())
            {
                assert(dynamic_cast<TextTreeTextNode*>(nextNode) != nullptr);
                node = nextNode;
            }
        }
    }

    return node;
}

} // namespace vaml
