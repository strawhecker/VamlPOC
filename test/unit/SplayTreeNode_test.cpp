// S1505 — SplayTreeNode unit tests.
// Exercised through a minimal MockNode that implements only the abstract node
// accessors, proving the splay-tree core is correct over the abstract interface
// (independent of any TextContainer / concrete node).
//
// Covers: ordered InsertAtNode, global min/max, in-order next/previous traversal
// (which drives Splay), GetSiblingAtOffset (symbol-offset lookup, drives Splay),
// Remove, Role / IsChildOfNode. Faithful to SplayTreeNode.cs behavior.

#include "doctest/doctest.h"

#include "vaml/core/SplayTreeNode.h"

#include <cstdint>
#include <vector>

namespace
{
class MockNode final : public vaml::SplayTreeNode
{
public:
    explicit MockNode(int nodeId) : id(nodeId) {}

    const int id;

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
};

int IdOf(const vaml::SplayTreeNode* node)
{
    return static_cast<const MockNode*>(node)->id;
}

vaml::SplayTreeNode* RootOf(vaml::SplayTreeNode* node)
{
    while (node->ParentNode() != nullptr)
    {
        node = node->ParentNode();
    }
    return node;
}

// Builds a 4-node sibling chain by InsertAtNode(AfterEnd), returning the current
// local root (the last inserted node, d).
void Build1234(MockNode& a, MockNode& b, MockNode& c, MockNode& d)
{
    b.InsertAtNode(&a, vaml::ElementEdge::AfterEnd);
    c.InsertAtNode(&b, vaml::ElementEdge::AfterEnd);
    d.InsertAtNode(&c, vaml::ElementEdge::AfterEnd);
}
} // namespace

TEST_CASE("S1505 SplayTreeNode: ordered insert, min/max, in-order splay traversal")
{
    MockNode a(0);
    MockNode b(1);
    MockNode c(2);
    MockNode d(3);
    Build1234(a, b, c, d);

    // d is the local root after the last insert.
    CHECK(d.Role() == vaml::SplayTreeNodeRole::LocalRoot);

    // Global max relative to the root is d itself.
    CHECK(d.GetMaxSibling() == &d);

    // Global min is a; GetMinSibling splays it to local root.
    vaml::SplayTreeNode* min = d.GetMinSibling();
    CHECK(min == &a);
    CHECK(a.Role() == vaml::SplayTreeNodeRole::LocalRoot);

    // Ascending in-order traversal (drives Splay at each hop).
    std::vector<int> asc;
    vaml::SplayTreeNode* maxNode = nullptr;
    for (vaml::SplayTreeNode* n = min; n != nullptr; n = n->GetNextNode())
    {
        asc.push_back(IdOf(n));
        maxNode = n;
    }
    CHECK(asc == std::vector<int>{0, 1, 2, 3});

    // Descending traversal from the max.
    std::vector<int> desc;
    for (vaml::SplayTreeNode* n = maxNode; n != nullptr; n = n->GetPreviousNode())
    {
        desc.push_back(IdOf(n));
    }
    CHECK(desc == std::vector<int>{3, 2, 1, 0});
}

TEST_CASE("S1505 SplayTreeNode: GetSiblingAtOffset symbol lookup")
{
    // GetSiblingAtOffset splays the found node to local root (by design), so each
    // lookup uses a freshly built tree and is issued once from the root.
    {
        MockNode a(0), b(1), c(2), d(3);
        Build1234(a, b, c, d);
        int off = -1;
        CHECK(d.GetSiblingAtOffset(0, off) == &a);
        CHECK(off == 0);
    }
    {
        MockNode a(0), b(1), c(2), d(3);
        Build1234(a, b, c, d);
        int off = -1;
        CHECK(d.GetSiblingAtOffset(1, off) == &b);
        CHECK(off == 1);
    }
    {
        MockNode a(0), b(1), c(2), d(3);
        Build1234(a, b, c, d);
        int off = -1;
        CHECK(d.GetSiblingAtOffset(2, off) == &c);
        CHECK(off == 2);
    }
    {
        MockNode a(0), b(1), c(2), d(3);
        Build1234(a, b, c, d);
        int off = -1;
        CHECK(d.GetSiblingAtOffset(3, off) == &d);
        CHECK(off == 3);
    }
}

TEST_CASE("S1505 SplayTreeNode: Remove keeps order")
{
    MockNode a(0);
    MockNode b(1);
    MockNode c(2);
    MockNode d(3);
    Build1234(a, b, c, d);

    b.Remove();

    // a, c, d remain connected; walk from a surviving node to the global min.
    vaml::SplayTreeNode* min = RootOf(&a)->GetMinSibling();

    std::vector<int> order;
    for (vaml::SplayTreeNode* n = min; n != nullptr; n = n->GetNextNode())
    {
        order.push_back(IdOf(n));
    }
    CHECK(order == std::vector<int>{0, 2, 3});
}

TEST_CASE("S1505 SplayTreeNode: Role and IsChildOfNode")
{
    // Fresh pair: q inserted after p => q is local root, p is q's left child.
    MockNode p(10);
    MockNode q(11);
    q.InsertAtNode(&p, vaml::ElementEdge::AfterEnd);

    CHECK(q.Role() == vaml::SplayTreeNodeRole::LocalRoot);
    CHECK(p.Role() == vaml::SplayTreeNodeRole::LeftChild);
    CHECK(q.IsChildOfNode(&q) == false);
    CHECK(p.IsChildOfNode(&q) == true);
}
