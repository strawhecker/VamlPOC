// SplayTreeNode.cpp — concrete splay-tree core.
// 1:1 with PresentationFramework/System/Windows/Documents/SplayTreeNode.cs.
//
// Every algorithm here operates purely on the abstract node accessors
// (ParentNode/LeftChildNode/RightChildNode/ContainedNode/SymbolCount/...) so the
// tree core is independent of any concrete node or TextContainer.
//
// Invariant.Assert(...) in the source is a DEBUG-only assert -> <cassert> assert.
// TRACKING: S1505.

#include "vaml/core/SplayTreeNode.h"

#include <cassert>

namespace vaml {

// SplayTreeNode.cs (#if DEBUG): static allocator + per-node stored id.
int SplayTreeNode::GetDebugId()
{
    static int counter = 0;
    return counter++;
}

int SplayTreeNode::get_DebugId() const
{
    return debug_id_;
}

SplayTreeNode::SplayTreeNode()
    : debug_id_(GetDebugId())
{
}

// SplayTreeNode.cs: The relative position of this node in its sibling tree.
SplayTreeNodeRole SplayTreeNode::Role() const
{
    SplayTreeNode* parentNode = ParentNode();

    if (parentNode == nullptr || parentNode->ContainedNode() == this)
    {
        return SplayTreeNodeRole::LocalRoot;
    }
    else if (parentNode->LeftChildNode() == this)
    {
        return SplayTreeNodeRole::LeftChild;
    }
    else
    {
        assert(parentNode->RightChildNode() == this);
        return SplayTreeNodeRole::RightChild;
    }
}

// Returns the SplayTreeNode at a symbol offset relative to this node.
SplayTreeNode* SplayTreeNode::GetSiblingAtOffset(int offset, int& nodeOffset)
{
    SplayTreeNode* node = this;
    nodeOffset = 0;

    for (;;)
    {
        const int nodeLeftSymbolCount = node->LeftSymbolCount();

        if (offset < nodeOffset + nodeLeftSymbolCount)
        {
            // This node is to the right of the one we're looking for.
            node = node->LeftChildNode();
        }
        else
        {
            const int nodeSymbolCount = node->SymbolCount();

            if (offset <= nodeOffset + nodeLeftSymbolCount + nodeSymbolCount)
            {
                // We're somewhere inside this node.
                nodeOffset += nodeLeftSymbolCount;
                break;
            }
            else
            {
                // This node is to the left of the one we're looking for.
                nodeOffset += nodeLeftSymbolCount + nodeSymbolCount;
                node = node->RightChildNode();
            }
        }
    }

    node->Splay();
    return node;
}

// Returns the SplayTreeNode at a char offset relative to this node.
SplayTreeNode* SplayTreeNode::GetSiblingAtCharOffset(int charOffset, int& nodeCharOffset)
{
    SplayTreeNode* node = this;
    nodeCharOffset = 0;

    for (;;)
    {
        const int nodeLeftCharCount = node->LeftCharCount();

        if (charOffset < nodeCharOffset + nodeLeftCharCount)
        {
            // This node is to the right of the one we're looking for.
            node = node->LeftChildNode();
        }
        else if (charOffset == nodeCharOffset + nodeLeftCharCount && charOffset > 0)
        {
            // This node starts at the desired char offset; continue to the node
            // that ends at the char offset.
            node = node->LeftChildNode();
        }
        else
        {
            const int nodeCharCount = node->IMECharCount();

            if (nodeCharCount > 0 &&
                charOffset <= nodeCharOffset + nodeLeftCharCount + nodeCharCount)
            {
                nodeCharOffset += nodeLeftCharCount;
                break;
            }
            else
            {
                nodeCharOffset += nodeLeftCharCount + nodeCharCount;
                node = node->RightChildNode();
            }
        }
    }

    node->Splay();
    return node;
}

// Returns the first (lowest symbol offset) logical child of a node, if any.
SplayTreeNode* SplayTreeNode::GetFirstContainedNode()
{
    SplayTreeNode* containedNode = ContainedNode();

    if (containedNode == nullptr)
    {
        return nullptr;
    }

    return containedNode->GetMinSibling();
}

// Returns the last (highest symbol offset) logical child of a node, if any.
SplayTreeNode* SplayTreeNode::GetLastContainedNode()
{
    SplayTreeNode* containedNode = ContainedNode();

    if (containedNode == nullptr)
    {
        return nullptr;
    }

    return containedNode->GetMaxSibling();
}

// Returns a node's containing node.  If the node is a root, returns null.
SplayTreeNode* SplayTreeNode::GetContainingNode()
{
    Splay();
    return ParentNode();
}

// Returns the previous sibling node in logical (symbol offset) order.
SplayTreeNode* SplayTreeNode::GetPreviousNode()
{
    SplayTreeNode* previousNode = LeftChildNode();

    if (previousNode != nullptr)
    {
        // Return the max node of the left child.
        for (;;)
        {
            SplayTreeNode* walkerNode = previousNode->RightChildNode();
            if (walkerNode == nullptr)
            {
                break;
            }
            previousNode = walkerNode;
        }
    }
    else
    {
        // No left child, walk up the tree.
        SplayTreeNodeRole role = Role();
        previousNode = ParentNode();

        for (;;)
        {
            if (role == SplayTreeNodeRole::LocalRoot)
            {
                previousNode = nullptr;
                break;
            }
            if (role == SplayTreeNodeRole::RightChild)
            {
                break;
            }

            role = previousNode->Role();
            previousNode = previousNode->ParentNode();
        }
    }

    if (previousNode != nullptr)
    {
        previousNode->Splay();
    }

    return previousNode;
}

// Returns the next sibling node in logical (symbol offset) order.
SplayTreeNode* SplayTreeNode::GetNextNode()
{
    SplayTreeNode* nextNode = RightChildNode();

    if (nextNode != nullptr)
    {
        // Return the min node of the right child.
        for (;;)
        {
            SplayTreeNode* walkerNode = nextNode->LeftChildNode();
            if (walkerNode == nullptr)
            {
                break;
            }
            nextNode = walkerNode;
        }
    }
    else
    {
        // No right child, walk up the tree.
        SplayTreeNodeRole role = Role();
        nextNode = ParentNode();

        for (;;)
        {
            if (role == SplayTreeNodeRole::LocalRoot)
            {
                nextNode = nullptr;
                break;
            }
            if (role == SplayTreeNodeRole::LeftChild)
            {
                break;
            }

            role = nextNode->Role();
            nextNode = nextNode->ParentNode();
        }
    }

    if (nextNode != nullptr)
    {
        nextNode->Splay();
    }

    return nextNode;
}

// Returns the symbol offset of a node (log time worst case; cached per generation).
int SplayTreeNode::GetSymbolOffset(std::uint32_t treeGeneration)
{
    int offset = 0;
    SplayTreeNode* node = this;

    for (;;)
    {
        if (node->Generation() == treeGeneration && node->SymbolOffsetCache() >= 0)
        {
            offset += node->SymbolOffsetCache();
            break;
        }

        node->Splay();

        offset += node->LeftSymbolCount();
        offset += 1;

        node = node->ParentNode();
    }

    SetGeneration(treeGeneration);
    SetSymbolOffsetCache(offset);

    return offset;
}

// Returns the character offset of a node (log time worst case).
int SplayTreeNode::GetIMECharOffset()
{
    int charOffset = 0;
    SplayTreeNode* node = this;

    for (;;)
    {
        node->Splay();

        charOffset += node->LeftCharCount();

        node = node->ParentNode();
        if (node == nullptr)
        {
            break;
        }

        // Source: `node as TextTreeTextElementNode` -> IMELeftEdgeCharCount hook.
        charOffset += node->get_IMELeftEdgeCharCount();
    }

    return charOffset;
}

// Inserts this node at a specified position.
void SplayTreeNode::InsertAtNode(SplayTreeNode* positionNode, ElementEdge edge)
{
    if (edge == ElementEdge::BeforeStart || edge == ElementEdge::AfterEnd)
    {
        // Insert to this node's tree.
        InsertAtNode(positionNode, edge == ElementEdge::BeforeStart /* insertBefore */);
    }
    else
    {
        // Insert to this node's contained tree.
        SplayTreeNode* locationNode;
        bool insertBefore;

        if (edge == ElementEdge::AfterStart)
        {
            locationNode = positionNode->GetFirstContainedNode();
            insertBefore = true;
        }
        else // ElementEdge::BeforeEnd
        {
            locationNode = positionNode->GetLastContainedNode();
            insertBefore = false;
        }

        if (locationNode == nullptr)
        {
            // Inserting the first contained node.
            positionNode->SetContainedNode(this);
            SetParentNode(positionNode);
            assert(LeftChildNode() == nullptr);
            assert(RightChildNode() == nullptr);
            assert(LeftSymbolCount() == 0);
        }
        else
        {
            InsertAtNode(locationNode, insertBefore);
        }
    }
}

// Inserts a node before or after an existing node; the new node becomes local root.
void SplayTreeNode::InsertAtNode(SplayTreeNode* location, bool insertBefore)
{
    assert(ParentNode() == nullptr);
    assert(LeftChildNode() == nullptr);
    assert(RightChildNode() == nullptr);

    SplayTreeNode* leftSubTree = insertBefore ? location->GetPreviousNode() : location;
    SplayTreeNode* rightSubTree;
    SplayTreeNode* containingNode;

    if (leftSubTree != nullptr)
    {
        rightSubTree = leftSubTree->Split();
        containingNode = leftSubTree->ParentNode();
    }
    else
    {
        rightSubTree = location;

        location->Splay();
        assert(location->Role() == SplayTreeNodeRole::LocalRoot);
        containingNode = location->ParentNode();
    }

    // Merge everything into a new tree.
    Join(this, leftSubTree, rightSubTree);

    // Hook up the new tree to the containing node.
    SetParentNode(containingNode);
    if (containingNode != nullptr)
    {
        containingNode->SetContainedNode(this);
    }
}

// Removes this node from its tree.
void SplayTreeNode::Remove()
{
    Splay();
    assert(Role() == SplayTreeNodeRole::LocalRoot);

    SplayTreeNode* containerNode = ParentNode();
    SplayTreeNode* leftSubTree = LeftChildNode();
    SplayTreeNode* rightSubTree = RightChildNode();

    if (leftSubTree != nullptr)
    {
        leftSubTree->SetParentNode(nullptr);
    }
    if (rightSubTree != nullptr)
    {
        rightSubTree->SetParentNode(nullptr);
    }

    SplayTreeNode* root = Join(leftSubTree, rightSubTree);
    if (containerNode != nullptr)
    {
        containerNode->SetContainedNode(root);
    }
    if (root != nullptr)
    {
        root->SetParentNode(containerNode);
    }

    SetParentNode(nullptr);
    SetLeftChildNode(nullptr);
    SetRightChildNode(nullptr);
}

// Parents leftSubTree and rightSubTree to root (root becomes their local root).
void SplayTreeNode::Join(SplayTreeNode* root, SplayTreeNode* leftSubTree, SplayTreeNode* rightSubTree)
{
    root->SetLeftChildNode(leftSubTree);
    root->SetRightChildNode(rightSubTree);

    assert(root->Role() == SplayTreeNodeRole::LocalRoot);

    if (leftSubTree != nullptr)
    {
        leftSubTree->SetParentNode(root);
        root->SetLeftSymbolCount(leftSubTree->LeftSymbolCount() + leftSubTree->SymbolCount());
        root->SetLeftCharCount(leftSubTree->LeftCharCount() + leftSubTree->IMECharCount());
    }
    else
    {
        root->SetLeftSymbolCount(0);
        root->SetLeftCharCount(0);
    }

    if (rightSubTree != nullptr)
    {
        rightSubTree->SetParentNode(root);
    }
}

// Combines two trees (all of leftSubTree precedes all of rightSubTree).
SplayTreeNode* SplayTreeNode::Join(SplayTreeNode* leftSubTree, SplayTreeNode* rightSubTree)
{
    assert(leftSubTree == nullptr || leftSubTree->ParentNode() == nullptr);
    assert(rightSubTree == nullptr || rightSubTree->ParentNode() == nullptr);

    SplayTreeNode* maxNode;

    if (leftSubTree != nullptr)
    {
        // Get max of leftSubTree, and splay it.
        maxNode = leftSubTree->GetMaxSibling();

        maxNode->Splay();
        assert(maxNode->Role() == SplayTreeNodeRole::LocalRoot);
        assert(maxNode->RightChildNode() == nullptr);

        // Then merge the two trees.
        maxNode->SetRightChildNode(rightSubTree);
        if (rightSubTree != nullptr)
        {
            rightSubTree->SetParentNode(maxNode);
        }
    }
    else if (rightSubTree != nullptr)
    {
        maxNode = rightSubTree;
        assert(maxNode->Role() == SplayTreeNodeRole::LocalRoot);
    }
    else
    {
        maxNode = nullptr;
    }

    return maxNode;
}

// Splits the node's tree into two trees at this node.
SplayTreeNode* SplayTreeNode::Split()
{
    Splay();

    assert(Role() == SplayTreeNodeRole::LocalRoot);

    SplayTreeNode* rightSubTree = RightChildNode();
    if (rightSubTree != nullptr)
    {
        rightSubTree->SetParentNode(nullptr);
        SetRightChildNode(nullptr);
    }

    return rightSubTree;
}

// Returns the node with lowest symbol offset rooted by this node.
SplayTreeNode* SplayTreeNode::GetMinSibling()
{
    SplayTreeNode* node = this;

    for (;;)
    {
        SplayTreeNode* leftChildNode = node->LeftChildNode();
        if (leftChildNode == nullptr)
        {
            break;
        }
        node = leftChildNode;
    }

    node->Splay();
    return node;
}

// Returns the node with highest symbol offset rooted by this node.
SplayTreeNode* SplayTreeNode::GetMaxSibling()
{
    SplayTreeNode* node = this;

    for (;;)
    {
        SplayTreeNode* rightChildNode = node->RightChildNode();
        if (rightChildNode == nullptr)
        {
            break;
        }
        node = rightChildNode;
    }

    node->Splay();
    return node;
}

// Rotates this node to the top of its tree (standard splay).
void SplayTreeNode::Splay()
{
    SplayTreeNode* node = this;

    for (;;)
    {
        const SplayTreeNodeRole nodeRole = node->Role();

        // Stop when node is the local root.
        if (nodeRole == SplayTreeNodeRole::LocalRoot)
        {
            break;
        }

        SplayTreeNode* parentNode = node->ParentNode();
        const SplayTreeNodeRole parentNodeRole = parentNode->Role();

        if (parentNodeRole == SplayTreeNodeRole::LocalRoot)
        {
            // ZIG: Parent is the local root.
            if (nodeRole == SplayTreeNodeRole::LeftChild)
            {
                parentNode->RotateRight();
            }
            else
            {
                parentNode->RotateLeft();
            }
            break;
        }
        else
        {
            SplayTreeNode* grandParentNode = parentNode->ParentNode();

            if (nodeRole == parentNodeRole)
            {
                // ZIG-ZIG: node and parent are both left/right children.
                if (nodeRole == SplayTreeNodeRole::LeftChild)
                {
                    grandParentNode->RotateRight();
                    parentNode->RotateRight();
                }
                else
                {
                    grandParentNode->RotateLeft();
                    parentNode->RotateLeft();
                }
            }
            else
            {
                // ZIG-ZAG: node is left/right child and parent is right/left child.
                if (nodeRole == SplayTreeNodeRole::LeftChild)
                {
                    parentNode->RotateRight();
                    grandParentNode->RotateLeft();
                }
                else
                {
                    parentNode->RotateLeft();
                    grandParentNode->RotateRight();
                }
            }
        }
    }

    assert(Role() == SplayTreeNodeRole::LocalRoot);
}

// Returns true if this node is the left/right/contained node of parentNode.
bool SplayTreeNode::IsChildOfNode(SplayTreeNode* parentNode) const
{
    return (parentNode->LeftChildNode() == this ||
            parentNode->RightChildNode() == this ||
            parentNode->ContainedNode() == this);
}

// Moves this node up one level in its tree (preserving order).
void SplayTreeNode::RotateLeft()
{
    assert(RightChildNode() != nullptr);

    SplayTreeNode* rightChildNode = RightChildNode();
    SetRightChildNode(rightChildNode->LeftChildNode());
    if (rightChildNode->LeftChildNode() != nullptr)
    {
        rightChildNode->LeftChildNode()->SetParentNode(this);
    }

    SplayTreeNode* parentNode = ParentNode();
    rightChildNode->SetParentNode(parentNode);

    if (parentNode == nullptr)
    {
        // rightChildNode is the new local root (not parented).
    }
    else if (parentNode->ContainedNode() == this)
    {
        // rightChildNode is the new local root.
        parentNode->SetContainedNode(rightChildNode);
    }
    else
    {
        // rightChildNode is not local root.
        if (Role() == SplayTreeNodeRole::LeftChild)
        {
            parentNode->SetLeftChildNode(rightChildNode);
        }
        else
        {
            parentNode->SetRightChildNode(rightChildNode);
        }
    }

    rightChildNode->SetLeftChildNode(this);
    SetParentNode(rightChildNode);

    // Fix up the LeftSymbolCount/LeftCharCount for rightChildNode
    // (this node's LeftSymbolCount hasn't changed).
    rightChildNode->SetLeftSymbolCount(
        rightChildNode->LeftSymbolCount() + LeftSymbolCount() + SymbolCount());
    rightChildNode->SetLeftCharCount(
        rightChildNode->LeftCharCount() + LeftCharCount() + IMECharCount());
}

// Moves this node up one level in its tree (preserving order).
void SplayTreeNode::RotateRight()
{
    assert(LeftChildNode() != nullptr);

    SplayTreeNode* leftChildNode = LeftChildNode();
    SetLeftChildNode(leftChildNode->RightChildNode());
    if (leftChildNode->RightChildNode() != nullptr)
    {
        leftChildNode->RightChildNode()->SetParentNode(this);
    }

    SplayTreeNode* parentNode = ParentNode();
    leftChildNode->SetParentNode(parentNode);

    if (parentNode == nullptr)
    {
        // leftChildNode is the new local root (not parented).
    }
    else if (parentNode->ContainedNode() == this)
    {
        // leftChildNode is the new local root.
        parentNode->SetContainedNode(leftChildNode);
    }
    else
    {
        // leftChildNode is not local root.
        if (Role() == SplayTreeNodeRole::LeftChild)
        {
            parentNode->SetLeftChildNode(leftChildNode);
        }
        else
        {
            parentNode->SetRightChildNode(leftChildNode);
        }
    }

    leftChildNode->SetRightChildNode(this);
    SetParentNode(leftChildNode);

    // Fix up the LeftSymbolCount/LeftCharCount for this node
    // (leftChildNode's LeftSymbolCount hasn't changed).
    SetLeftSymbolCount(
        LeftSymbolCount() - leftChildNode->LeftSymbolCount() - leftChildNode->SymbolCount());
    SetLeftCharCount(
        LeftCharCount() - leftChildNode->LeftCharCount() - leftChildNode->IMECharCount());
}

} // namespace vaml
