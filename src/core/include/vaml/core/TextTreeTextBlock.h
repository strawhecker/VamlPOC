#pragma once
// TextTreeTextBlock — 1:1 with TextTreeTextBlock.cs (PresentationFramework, MIT).
// A gap-buffer block of raw UTF-16 text held in a TextContainer's block tree.
// char[] -> std::vector<char16_t>; object(text:string|char[]) -> std::u16string_view.
// TRACKING: S1505 (text engine) — raw text store.

#include <cstdint>
#include <string_view>
#include <vector>

#include "vaml/core/SplayTreeNode.h"
#include "vaml/core/export.h"

namespace vaml {

class VAML_CORE_EXPORT TextTreeTextBlock : public SplayTreeNode
{
public:
    static constexpr int MaxBlockSize = 4096;

    explicit TextTreeTextBlock(int size);

    int InsertText(int logicalOffset, std::u16string_view text, int textStartIndex, int textEndIndex);
    TextTreeTextBlock* SplitBlock();
    void RemoveText(int logicalOffset, int count);
    int ReadText(int logicalOffset, int count, char16_t* chars, int charsStartIndex);

    int Count() const { return static_cast<int>(text_.size()) - gapSize_; }
    int FreeCapacity() const { return gapSize_; }
    int GapOffset() const { return gapOffset_; }

    // ---- SplayTreeNode accessors ----
    SplayTreeNode* ParentNode() const override { return parentNode_; }
    void SetParentNode(SplayTreeNode* node) override { parentNode_ = node; }
    SplayTreeNode* ContainedNode() const override { return nullptr; }
    void SetContainedNode(SplayTreeNode*) override { /* none */ }
    int LeftSymbolCount() const override { return leftSymbolCount_; }
    void SetLeftSymbolCount(int value) override { leftSymbolCount_ = value; }
    int LeftCharCount() const override { return 0; }
    void SetLeftCharCount(int) override { /* unused */ }
    SplayTreeNode* LeftChildNode() const override { return leftChildNode_; }
    void SetLeftChildNode(SplayTreeNode* node) override { leftChildNode_ = static_cast<TextTreeTextBlock*>(node); }
    SplayTreeNode* RightChildNode() const override { return rightChildNode_; }
    void SetRightChildNode(SplayTreeNode* node) override { rightChildNode_ = static_cast<TextTreeTextBlock*>(node); }
    std::uint32_t Generation() const override { return 0; }
    void SetGeneration(std::uint32_t) override { /* unused */ }
    int SymbolOffsetCache() const override { return -1; }
    void SetSymbolOffsetCache(int) override { /* unused */ }
    int SymbolCount() const override { return Count(); }
    void SetSymbolCount(int) override { /* derived from Count */ }
    int IMECharCount() const override { return 0; }
    void SetIMECharCount(int) override { /* unused */ }

private:
    void MoveGap(int offset);

    int leftSymbolCount_ = 0;
    SplayTreeNode* parentNode_ = nullptr;
    TextTreeTextBlock* leftChildNode_ = nullptr;
    TextTreeTextBlock* rightChildNode_ = nullptr;
    std::vector<char16_t> text_;
    int gapOffset_ = 0;
    int gapSize_ = 0;
};

} // namespace vaml
