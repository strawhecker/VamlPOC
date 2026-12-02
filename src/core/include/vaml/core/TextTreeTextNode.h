#pragma once
// TextTreeTextNode — 1:1 with TextTreeTextNode.cs (PresentationFramework, MIT).
// A TextContainer node representing a run of text. Self-contained over TextTreeNode.
// TRACKING: S1505 (text engine) — node layer.

#include <cstdint>

#include "vaml/core/TextTreeNode.h"
#include "vaml/core/export.h"

namespace vaml {

class VAML_CORE_EXPORT TextTreeTextNode : public TextTreeNode
{
public:
    TextTreeTextNode();

    // ---- SplayTreeNode abstract accessors ----
    SplayTreeNode* ParentNode() const override { return parentNode_; }
    void SetParentNode(SplayTreeNode* node) override { parentNode_ = node; }
    SplayTreeNode* ContainedNode() const override { return nullptr; }
    void SetContainedNode(SplayTreeNode*) override { /* no contained node */ }
    SplayTreeNode* LeftChildNode() const override { return leftChildNode_; }
    void SetLeftChildNode(SplayTreeNode* node) override { leftChildNode_ = node; }
    SplayTreeNode* RightChildNode() const override { return rightChildNode_; }
    void SetRightChildNode(SplayTreeNode* node) override { rightChildNode_ = node; }
    int LeftSymbolCount() const override { return leftSymbolCount_; }
    void SetLeftSymbolCount(int value) override { leftSymbolCount_ = value; }
    int LeftCharCount() const override { return leftCharCount_; }
    void SetLeftCharCount(int value) override { leftCharCount_ = value; }
    std::uint32_t Generation() const override { return generation_; }
    void SetGeneration(std::uint32_t value) override { generation_ = value; }
    int SymbolOffsetCache() const override { return symbolOffsetCache_; }
    void SetSymbolOffsetCache(int value) override { symbolOffsetCache_ = value; }
    int SymbolCount() const override { return symbolCount_; }
    void SetSymbolCount(int value) override { symbolCount_ = value; }
    int IMECharCount() const override { return symbolCount_; }
    void SetIMECharCount(int) override { /* tracked via symbolCount */ }

    // ---- TextTreeNode abstract members ----
    TextTreeNode* Clone() override;
    TextPointerContext GetPointerContext(LogicalDirection) override { return TextPointerContext::Text; }

    bool BeforeStartReferenceCount() const override
    {
        return referencedEdge_ == ElementEdge::BeforeStart ? positionRefCount_ > 0 : false;
    }
    void SetBeforeStartReferenceCount(bool) override { /* not settable */ }
    bool AfterStartReferenceCount() const override { return false; }
    void SetAfterStartReferenceCount(bool) override { /* no AfterStart edge */ }
    bool BeforeEndReferenceCount() const override { return false; }
    void SetBeforeEndReferenceCount(bool) override { /* no BeforeEnd edge */ }
    bool AfterEndReferenceCount() const override
    {
        return referencedEdge_ == ElementEdge::AfterEnd ? positionRefCount_ > 0 : false;
    }
    void SetAfterEndReferenceCount(bool) override { /* not settable */ }

    // ---- TextTreeNode references/merging overrides ----
    TextTreeNode* IncrementReferenceCount(ElementEdge edge, int delta) override;
    void DecrementReferenceCount(ElementEdge edge) override;

    TextTreeTextNode* Split(int localOffset, ElementEdge edge);

private:
    void Merge();

    int leftSymbolCount_ = 0;
    int leftCharCount_ = 0;
    SplayTreeNode* parentNode_ = nullptr;
    SplayTreeNode* leftChildNode_ = nullptr;
    SplayTreeNode* rightChildNode_ = nullptr;
    std::uint32_t generation_ = 0;
    int symbolOffsetCache_ = -1;
    int symbolCount_ = 0;
    int positionRefCount_ = 0;
    ElementEdge referencedEdge_ = ElementEdge::BeforeStart;
};

} // namespace vaml
