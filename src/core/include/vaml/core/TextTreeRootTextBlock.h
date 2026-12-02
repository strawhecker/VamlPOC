#pragma once
// TextTreeRootTextBlock — 1:1 with TextTreeRootTextBlock.cs (PresentationFramework, MIT).
// Root node of a TextBlock splay tree (holds the raw-text TextTreeTextBlocks).
// TRACKING: S1505 (text engine) — raw text store.

#include <cstdint>

#include "vaml/core/SplayTreeNode.h"
#include "vaml/core/TextTreeTextBlock.h"
#include "vaml/core/export.h"

namespace vaml {

class VAML_CORE_EXPORT TextTreeRootTextBlock : public SplayTreeNode
{
public:
    TextTreeRootTextBlock();

    SplayTreeNode* ParentNode() const override { return nullptr; }
    void SetParentNode(SplayTreeNode*) override { /* root has no parent */ }
    SplayTreeNode* ContainedNode() const override { return containedNode_; }
    void SetContainedNode(SplayTreeNode* node) override { containedNode_ = static_cast<TextTreeTextBlock*>(node); }
    int LeftSymbolCount() const override { return 0; }
    void SetLeftSymbolCount(int) override { /* root never a sibling */ }
    int LeftCharCount() const override { return 0; }
    void SetLeftCharCount(int) override { /* root never a sibling */ }
    SplayTreeNode* LeftChildNode() const override { return nullptr; }
    void SetLeftChildNode(SplayTreeNode*) override { /* root never has siblings */ }
    SplayTreeNode* RightChildNode() const override { return nullptr; }
    void SetRightChildNode(SplayTreeNode*) override { /* root never has siblings */ }
    std::uint32_t Generation() const override { return 0; }
    void SetGeneration(std::uint32_t) override { /* unused */ }
    int SymbolOffsetCache() const override { return 0; }
    void SetSymbolOffsetCache(int) override { /* unused */ }
    int SymbolCount() const override { return -1; }
    void SetSymbolCount(int) override { /* unused */ }
    int IMECharCount() const override { return 0; }
    void SetIMECharCount(int) override { /* unused */ }

private:
    TextTreeTextBlock* containedNode_ = nullptr;
};

} // namespace vaml
