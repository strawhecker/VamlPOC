#pragma once
// TextTreeNode — implementation of TextTreeNode.cs (PresentationFramework, MIT).
// Abstract base over SplayTreeNode; the Text Object Model's node layer.
// 1:1 with TextTreeNode.cs. Concrete nodes supply the abstract accessors.

#include <cstdint>

#include "vaml/core/SplayTreeNode.h"
#include "vaml/core/LogicalDirection.h"
#include "vaml/core/TextPointerContext.h"
#include "vaml/core/export.h"

namespace vaml {

class TextContainer;
class TextTreeRootNode;
class TextTreeTextElementNode;
class TextTreeObjectNode;
class TextPointer;
class DependencyObject;
class FrameworkElement;
class Freezable;
class ITextPointer;

class VAML_CORE_EXPORT TextTreeNode : public SplayTreeNode
{
protected:
    TextTreeNode() = default;

public:
    ~TextTreeNode() override = default;

    // --- abstract members (supplied by concrete nodes) ---
    virtual TextTreeNode* Clone() = 0;
    virtual TextPointerContext GetPointerContext(LogicalDirection direction) = 0;

    virtual bool BeforeStartReferenceCount() const = 0;
    virtual void SetBeforeStartReferenceCount(bool v) = 0;
    virtual bool AfterStartReferenceCount() const = 0;
    virtual void SetAfterStartReferenceCount(bool v) = 0;
    virtual bool BeforeEndReferenceCount() const = 0;
    virtual void SetBeforeEndReferenceCount(bool v) = 0;
    virtual bool AfterEndReferenceCount() const = 0;
    virtual void SetAfterEndReferenceCount(bool v) = 0;

    // --- concrete helpers (impl in .cpp; need collaborator defs) ---
    TextContainer* GetTextTree();
    DependencyObject* GetDependencyParent();
    DependencyObject* GetLogicalTreeNode();

    virtual TextTreeNode* IncrementReferenceCount(ElementEdge edge);
    virtual TextTreeNode* IncrementReferenceCount(ElementEdge edge, bool delta);
    virtual TextTreeNode* IncrementReferenceCount(ElementEdge edge, int delta);
    // TextTreeNode.cs: virtual with an empty body under INT_EDGE_REF_COUNT==off
    // (only TextTreeTextNode overrides it to merge on the 1->0 transition).
    virtual void DecrementReferenceCount(ElementEdge edge);

    void InsertAtPosition(TextPointer* position);

    int GetEdgeFromOffsetNoBias(int nodeOffset);
    int GetEdgeFromOffset(int nodeOffset, LogicalDirection bias);
    int GetOffsetFromEdge(ElementEdge edge);
};

} // namespace vaml
