// TextTreeNode_test.cpp — S1505 unit tests for the concrete TextTreeNode members that
// run purely on the abstract accessors (GetEdgeFromOffset[NoBias], GetOffsetFromEdge,
// IncrementReferenceCount, DecrementReferenceCount).
#include "doctest/doctest.h"

#include <cstdint>

#include "vaml/core/TextTreeNode.h"

namespace {

// Minimal concrete TextTreeNode: implements the SplayTreeNode accessors + the
// TextTreeNode abstract members so the concrete edge/reference-count helpers can be
// exercised without the full TextContainer/TextPointer cluster.
class MockTextTreeNode final : public vaml::TextTreeNode
{
public:
    explicit MockTextTreeNode(int symbolCount = 1) : symbolCount_(symbolCount) {}

    // --- SplayTreeNode accessors ---
    vaml::SplayTreeNode* ParentNode() const override { return parent_; }
    void SetParentNode(vaml::SplayTreeNode* n) override { parent_ = n; }
    vaml::SplayTreeNode* ContainedNode() const override { return contained_; }
    void SetContainedNode(vaml::SplayTreeNode* n) override { contained_ = n; }
    vaml::SplayTreeNode* LeftChildNode() const override { return left_; }
    void SetLeftChildNode(vaml::SplayTreeNode* n) override { left_ = n; }
    vaml::SplayTreeNode* RightChildNode() const override { return right_; }
    void SetRightChildNode(vaml::SplayTreeNode* n) override { right_ = n; }
    int SymbolCount() const override { return symbolCount_; }
    void SetSymbolCount(int v) override { symbolCount_ = v; }
    int IMECharCount() const override { return imeCharCount_; }
    void SetIMECharCount(int v) override { imeCharCount_ = v; }
    int LeftSymbolCount() const override { return leftSymbolCount_; }
    void SetLeftSymbolCount(int v) override { leftSymbolCount_ = v; }
    int LeftCharCount() const override { return leftCharCount_; }
    void SetLeftCharCount(int v) override { leftCharCount_ = v; }
    std::uint32_t Generation() const override { return generation_; }
    void SetGeneration(std::uint32_t v) override { generation_ = v; }
    int SymbolOffsetCache() const override { return symbolOffsetCache_; }
    void SetSymbolOffsetCache(int v) override { symbolOffsetCache_ = v; }

    // --- TextTreeNode abstract members ---
    vaml::TextTreeNode* Clone() override { return new MockTextTreeNode(symbolCount_); }
    vaml::TextPointerContext GetPointerContext(vaml::LogicalDirection) override
    {
        return vaml::TextPointerContext::Text;
    }
    bool BeforeStartReferenceCount() const override { return bs_; }
    void SetBeforeStartReferenceCount(bool v) override { bs_ = v; }
    bool AfterStartReferenceCount() const override { return as_; }
    void SetAfterStartReferenceCount(bool v) override { as_ = v; }
    bool BeforeEndReferenceCount() const override { return be_; }
    void SetBeforeEndReferenceCount(bool v) override { be_ = v; }
    bool AfterEndReferenceCount() const override { return ae_; }
    void SetAfterEndReferenceCount(bool v) override { ae_ = v; }

    // TextTreeNode.cs: DecrementReferenceCount is abstract; the concrete node supplies
    // the INT_EDGE_REF_COUNT==off logic (clear the bool edge flag).
    void DecrementReferenceCount(vaml::ElementEdge edge) override
    {
        switch (edge)
        {
        case vaml::ElementEdge::BeforeStart: bs_ = false; break;
        case vaml::ElementEdge::AfterStart:  as_ = false; break;
        case vaml::ElementEdge::BeforeEnd:   be_ = false; break;
        case vaml::ElementEdge::AfterEnd:    ae_ = false; break;
        default: break;
        }
    }

private:
    vaml::SplayTreeNode* parent_ = nullptr;
    vaml::SplayTreeNode* contained_ = nullptr;
    vaml::SplayTreeNode* left_ = nullptr;
    vaml::SplayTreeNode* right_ = nullptr;
    int symbolCount_ = 1;
    int imeCharCount_ = 1;
    int leftSymbolCount_ = 0;
    int leftCharCount_ = 0;
    std::uint32_t generation_ = 0;
    int symbolOffsetCache_ = -1;
    bool bs_ = false;
    bool as_ = false;
    bool be_ = false;
    bool ae_ = false;
};

} // namespace

TEST_CASE("S1505 TextTreeNode::GetEdgeFromOffset (unit-width node)")
{
    MockTextTreeNode node(1); // SymbolCount == 1
    CHECK(node.GetEdgeFromOffset(0, vaml::LogicalDirection::Forward) == static_cast<int>(vaml::ElementEdge::BeforeStart));
    CHECK(node.GetEdgeFromOffset(1, vaml::LogicalDirection::Forward) == static_cast<int>(vaml::ElementEdge::AfterEnd));
    // GetEdgeFromOffsetNoBias is GetEdgeFromOffset(offset, Forward).
    CHECK(node.GetEdgeFromOffsetNoBias(0) == static_cast<int>(vaml::ElementEdge::BeforeStart));
    CHECK(node.GetEdgeFromOffsetNoBias(1) == static_cast<int>(vaml::ElementEdge::AfterEnd));
}

TEST_CASE("S1505 TextTreeNode::GetEdgeFromOffset (multi-symbol node + zero-width bias)")
{
    MockTextTreeNode multi(2);
    CHECK(multi.GetEdgeFromOffset(0, vaml::LogicalDirection::Forward) == static_cast<int>(vaml::ElementEdge::BeforeStart));
    CHECK(multi.GetEdgeFromOffset(1, vaml::LogicalDirection::Forward) == static_cast<int>(vaml::ElementEdge::AfterStart));
    CHECK(multi.GetEdgeFromOffset(2, vaml::LogicalDirection::Forward) == static_cast<int>(vaml::ElementEdge::AfterEnd));

    MockTextTreeNode three(3);
    CHECK(three.GetEdgeFromOffset(2, vaml::LogicalDirection::Forward) == static_cast<int>(vaml::ElementEdge::BeforeEnd));

    MockTextTreeNode zero(0);
    CHECK(zero.GetEdgeFromOffset(0, vaml::LogicalDirection::Forward) == static_cast<int>(vaml::ElementEdge::AfterEnd));
    CHECK(zero.GetEdgeFromOffset(0, vaml::LogicalDirection::Backward) == static_cast<int>(vaml::ElementEdge::BeforeStart));
}

TEST_CASE("S1505 TextTreeNode::GetOffsetFromEdge")
{
    MockTextTreeNode node(3);
    CHECK(node.GetOffsetFromEdge(vaml::ElementEdge::BeforeStart) == 0);
    CHECK(node.GetOffsetFromEdge(vaml::ElementEdge::AfterStart) == 1);
    CHECK(node.GetOffsetFromEdge(vaml::ElementEdge::BeforeEnd) == 2);  // SymbolCount - 1
    CHECK(node.GetOffsetFromEdge(vaml::ElementEdge::AfterEnd) == 3);   // SymbolCount
    // Must not mutate SymbolCount.
    CHECK(node.SymbolCount() == 3);
}

TEST_CASE("S1505 TextTreeNode::IncrementReferenceCount / DecrementReferenceCount")
{
    MockTextTreeNode node(1);
    CHECK_FALSE(node.BeforeStartReferenceCount());

    // Single-arg increment sets the flag and returns this.
    CHECK(node.IncrementReferenceCount(vaml::ElementEdge::BeforeStart) == &node);
    CHECK(node.BeforeStartReferenceCount());

    // (edge, bool) overload.
    node.IncrementReferenceCount(vaml::ElementEdge::AfterEnd, true);
    CHECK(node.AfterEndReferenceCount());

    // (edge, int) with 0 is a no-op.
    node.IncrementReferenceCount(vaml::ElementEdge::BeforeEnd, 0);
    CHECK_FALSE(node.BeforeEndReferenceCount());

    // DecrementReferenceCount (concrete node impl) clears the bool edge flag.
    node.DecrementReferenceCount(vaml::ElementEdge::BeforeStart);
    CHECK_FALSE(node.BeforeStartReferenceCount());
}
