#pragma once
// TextTreeRootNode — 1:1 with TextTreeRootNode.cs (PresentationFramework, MIT).
// The single root of a TextContainer's splay tree (tree-global data).
// STRIP: DispatcherProcessingDisabled (dispatcher machinery) — OMITTED-THREADING;
//        the observable contract (caret-unit cache, generations) is preserved.
// TRACKING: S1505 (text engine) — node layer.

#include <cstdint>

#include "vaml/core/TextTreeNode.h"
#include "vaml/core/export.h"

namespace vaml {

class TextContainer;
class TextTreeRootTextBlock;

class VAML_CORE_EXPORT TextTreeRootNode : public TextTreeNode
{
public:
    explicit TextTreeRootNode(TextContainer* tree);

    TextTreeNode* Clone() override;
    TextPointerContext GetPointerContext(LogicalDirection) override { return TextPointerContext::None; }

    SplayTreeNode* ParentNode() const override { return nullptr; }
    void SetParentNode(SplayTreeNode*) override { /* root has no parent */ }
    SplayTreeNode* ContainedNode() const override { return containedNode_; }
    void SetContainedNode(SplayTreeNode* node) override { containedNode_ = static_cast<TextTreeNode*>(node); }
    SplayTreeNode* LeftChildNode() const override { return nullptr; }
    void SetLeftChildNode(SplayTreeNode*) override { /* root has no siblings */ }
    SplayTreeNode* RightChildNode() const override { return nullptr; }
    void SetRightChildNode(SplayTreeNode*) override { /* root has no siblings */ }
    int LeftSymbolCount() const override { return 0; }
    void SetLeftSymbolCount(int) override { /* root never a sibling */ }
    int LeftCharCount() const override { return 0; }
    void SetLeftCharCount(int) override { /* root never a sibling */ }
    std::uint32_t Generation() const override { return generation_; }
    void SetGeneration(std::uint32_t value) override { generation_ = value; }
    int SymbolOffsetCache() const override { return 0; }
    void SetSymbolOffsetCache(int) override { /* root always at offset 0 */ }
    int SymbolCount() const override { return symbolCount_; }
    void SetSymbolCount(int value) override { symbolCount_ = value; }
    int IMECharCount() const override { return imeCharCount_; }
    void SetIMECharCount(int value) override { imeCharCount_ = value; }

    bool BeforeStartReferenceCount() const override { return false; }
    void SetBeforeStartReferenceCount(bool) override { /* root never referenced */ }
    bool AfterStartReferenceCount() const override { return false; }
    void SetAfterStartReferenceCount(bool) override { /* root never removed */ }
    bool BeforeEndReferenceCount() const override { return false; }
    void SetBeforeEndReferenceCount(bool) override { /* root never removed */ }
    bool AfterEndReferenceCount() const override { return false; }
    void SetAfterEndReferenceCount(bool) override { /* root never referenced */ }

    // Tree-global counters.
    std::uint32_t PositionGeneration() const { return positionGeneration_; }
    void SetPositionGeneration(std::uint32_t value) { positionGeneration_ = value; }
    std::uint32_t LayoutGeneration() const { return layoutGeneration_; }
    void SetLayoutGeneration(std::uint32_t value)
    {
        layoutGeneration_ = value;
        caretUnitBoundaryCacheOffset_ = -1;
    }

    TextContainer* GetTextContainer() const { return tree_; }
    TextTreeRootTextBlock* RootTextBlock() const { return rootTextBlock_; }
    void SetRootTextBlock(TextTreeRootTextBlock* value) { rootTextBlock_ = value; }
    bool CaretUnitBoundaryCache() const { return caretUnitBoundaryCache_; }
    void SetCaretUnitBoundaryCache(bool value) { caretUnitBoundaryCache_ = value; }
    int CaretUnitBoundaryCacheOffset() const { return caretUnitBoundaryCacheOffset_; }
    void SetCaretUnitBoundaryCacheOffset(int value) { caretUnitBoundaryCacheOffset_ = value; }

private:
    TextContainer* tree_;
    TextTreeNode* containedNode_ = nullptr;
    int symbolCount_;
    int imeCharCount_ = 0;
    std::uint32_t generation_ = 0;
    std::uint32_t positionGeneration_ = 0;
    std::uint32_t layoutGeneration_ = 0;
    TextTreeRootTextBlock* rootTextBlock_ = nullptr;
    bool caretUnitBoundaryCache_ = false;
    int caretUnitBoundaryCacheOffset_ = -1;
};

} // namespace vaml
