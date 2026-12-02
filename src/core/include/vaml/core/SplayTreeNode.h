#pragma once
// SplayTreeNode — 1:1 with PresentationFramework/System/Windows/Documents/SplayTreeNode.cs
// Base class for all nodes in a TextContainer or TextBlock splay tree.
// Intricate balanced-tree (splay) core of WPF's Text Object Model.
// TRACKING: S1505 (dep: S1505) — text engine.

#include <cstdint>

#include "vaml/core/ElementEdge.h"

#include "vaml/core/export.h"

namespace vaml {

// The relative position of a node in its sibling tree (SplayTreeNode.cs SplayTreeNodeRole).
enum class SplayTreeNodeRole
{
    LocalRoot = 0,
    LeftChild = 1,
    RightChild = 2,
};

// Element edges (ElementEdge.cs: [Flags] BeforeStart=1, AfterStart=2,
// BeforeEnd=4, AfterEnd=8). Unscoped so bitwise ops used by node edge-ref
// counts work; scoped names (ElementEdge::X) remain valid in C++11+.
// enum ElementEdge -> vaml/core/ElementEdge.h

class VAML_CORE_EXPORT SplayTreeNode
{
protected:
    SplayTreeNode();

public:
    virtual ~SplayTreeNode() = default;

    // ---- Abstract node accessors (implemented by concrete derived nodes) ----
    virtual SplayTreeNode* ParentNode() const = 0;
    virtual void SetParentNode(SplayTreeNode* node) = 0;
    virtual SplayTreeNode* ContainedNode() const = 0;
    virtual void SetContainedNode(SplayTreeNode* node) = 0;
    virtual SplayTreeNode* LeftChildNode() const = 0;
    virtual void SetLeftChildNode(SplayTreeNode* node) = 0;
    virtual SplayTreeNode* RightChildNode() const = 0;
    virtual void SetRightChildNode(SplayTreeNode* node) = 0;
    virtual int SymbolCount() const = 0;
    virtual void SetSymbolCount(int value) = 0;
    virtual int IMECharCount() const = 0;
    virtual void SetIMECharCount(int value) = 0;
    virtual int LeftSymbolCount() const = 0;
    virtual void SetLeftSymbolCount(int value) = 0;
    virtual int LeftCharCount() const = 0;
    virtual void SetLeftCharCount(int value) = 0;
    virtual std::uint32_t Generation() const = 0;
    virtual void SetGeneration(std::uint32_t value) = 0;
    virtual int SymbolOffsetCache() const = 0;
    virtual void SetSymbolOffsetCache(int value) = 0;

    // SplayTreeNode.cs GetIMECharOffset reads a defining TextTreeTextElementNode's
    // IMELeftEdgeCharCount via a runtime type test (`node as TextTreeTextElementNode`).
    // C++ decouples that cast to this hook: non-element nodes return 0; the concrete
    // TextTreeTextElementNode overrides it with its IME left-edge char count.
    virtual int get_IMELeftEdgeCharCount() const { return 0; }

    // SplayTreeNode.cs (#if DEBUG): GetDebugId() static allocator + DebugId property.
    static int GetDebugId();
    int get_DebugId() const;

    // ---- Concrete splay-tree machinery (SplayTreeNode.cs) ----
    SplayTreeNodeRole Role() const;

    SplayTreeNode* GetSiblingAtOffset(int offset, int& nodeOffset);
    SplayTreeNode* GetSiblingAtCharOffset(int charOffset, int& nodeCharOffset);
    SplayTreeNode* GetFirstContainedNode();
    SplayTreeNode* GetLastContainedNode();
    SplayTreeNode* GetContainingNode();
    SplayTreeNode* GetPreviousNode();
    SplayTreeNode* GetNextNode();
    int GetSymbolOffset(std::uint32_t treeGeneration);
    int GetIMECharOffset();

    void InsertAtNode(SplayTreeNode* positionNode, ElementEdge edge);
    void InsertAtNode(SplayTreeNode* location, bool insertBefore);
    void Remove();

    static void Join(SplayTreeNode* root, SplayTreeNode* leftSubTree, SplayTreeNode* rightSubTree);
    static SplayTreeNode* Join(SplayTreeNode* leftSubTree, SplayTreeNode* rightSubTree);

    SplayTreeNode* Split();
    SplayTreeNode* GetMinSibling();
    SplayTreeNode* GetMaxSibling();
    void Splay();
    bool IsChildOfNode(SplayTreeNode* parentNode) const;

private:
    // SplayTreeNode.cs (#if DEBUG) debug-only identifier.
    int debug_id_ = 0;

    void RotateLeft();
    void RotateRight();
};

} // namespace vaml
