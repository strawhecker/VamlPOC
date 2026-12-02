#pragma once
// TextTreeObjectNode — 1:1 with TextTreeObjectNode.cs (PresentationFramework, MIT).
// Concrete splay-tree leaf representing an embedded object (a single symbol).
// TRACKING: S1505 (text engine) — node layer.

#include <cstdint>

#include "vaml/core/TextTreeNode.h"
#include "vaml/core/export.h"

#include <cassert>

namespace vaml {

class DependencyObject;

class VAML_CORE_EXPORT TextTreeObjectNode : public TextTreeNode
{
public:
    explicit TextTreeObjectNode(DependencyObject* embeddedObject);

    DependencyObject* EmbeddedElement() const { return embeddedObject_; }

    // ---- SplayTreeNode abstract accessors ----
    SplayTreeNode* ParentNode() const override { return parentNode_; }
    void SetParentNode(SplayTreeNode* node) override { parentNode_ = node; }
    SplayTreeNode* ContainedNode() const override { return containedNode_; }
    void SetContainedNode(SplayTreeNode* node) override { containedNode_ = node; }
    SplayTreeNode* LeftChildNode() const override { return leftChildNode_; }
    void SetLeftChildNode(SplayTreeNode* node) override { leftChildNode_ = node; }
    SplayTreeNode* RightChildNode() const override { return rightChildNode_; }
    void SetRightChildNode(SplayTreeNode* node) override { rightChildNode_ = node; }
    int SymbolCount() const override { return 1; }
    void SetSymbolCount(int) override { /* object node: fixed at 1 */ }
    int IMECharCount() const override { return 1; }
    void SetIMECharCount(int) override { /* object node: fixed at 1 */ }
    int LeftSymbolCount() const override { return leftSymbolCount_; }
    void SetLeftSymbolCount(int value) override { leftSymbolCount_ = value; }
    int LeftCharCount() const override { return leftCharCount_; }
    void SetLeftCharCount(int value) override { leftCharCount_ = value; }
    std::uint32_t Generation() const override { return generation_; }
    void SetGeneration(std::uint32_t value) override { generation_ = value; }
    int SymbolOffsetCache() const override { return symbolOffsetCache_; }
    void SetSymbolOffsetCache(int value) override { symbolOffsetCache_ = value; }

    // ---- TextTreeNode abstract members ----
    TextTreeNode* Clone() override;
    TextPointerContext GetPointerContext(LogicalDirection /*direction*/) override
    {
        return TextPointerContext::EmbeddedElement;
    }

    // TextTreeObjectNode.cs — only the outer BeforeStart / AfterEnd edges exist;
    // the inner AfterStart / BeforeEnd edges assert. Setters of the real edges
    // assert(value) then OR (it is illegal to clear a set reference count).
    bool BeforeStartReferenceCount() const override
    {
        return (edgeReferenceCounts_ & static_cast<unsigned>(ElementEdge::BeforeStart)) != 0u;
    }
    void SetBeforeStartReferenceCount(bool v) override
    {
        assert(v); // "Illegal to clear a set ref count."
        (void)v;
        edgeReferenceCounts_ |= static_cast<unsigned>(ElementEdge::BeforeStart);
    }
    bool AfterStartReferenceCount() const override { return false; }
    void SetAfterStartReferenceCount(bool) override
    {
        assert(false); // "Object nodes don't have an AfterStart edge!"
    }
    bool BeforeEndReferenceCount() const override { return false; }
    void SetBeforeEndReferenceCount(bool) override
    {
        assert(false); // "Object nodes don't have a BeforeEnd edge!"
    }
    bool AfterEndReferenceCount() const override
    {
        return (edgeReferenceCounts_ & static_cast<unsigned>(ElementEdge::AfterEnd)) != 0u;
    }
    void SetAfterEndReferenceCount(bool v) override
    {
        assert(v); // "Illegal to clear a set ref count."
        (void)v;
        edgeReferenceCounts_ |= static_cast<unsigned>(ElementEdge::AfterEnd);
    }

private:
    DependencyObject* embeddedObject_;
    SplayTreeNode* parentNode_ = nullptr;
    SplayTreeNode* containedNode_ = nullptr;
    SplayTreeNode* leftChildNode_ = nullptr;
    SplayTreeNode* rightChildNode_ = nullptr;
    int leftSymbolCount_ = 0;
    int leftCharCount_ = 0;
    std::uint32_t generation_ = 0;
    int symbolOffsetCache_ = -1;
    unsigned edgeReferenceCounts_ = 0;
};

} // namespace vaml
