// TextTreeTextNode — 1:1 with TextTreeTextNode.cs (PresentationFramework, MIT).
#include "vaml/core/TextTreeTextNode.h"

namespace vaml {

TextTreeTextNode::TextTreeTextNode()
{
    symbolOffsetCache_ = -1;
}

TextTreeNode* TextTreeTextNode::Clone()
{
    TextTreeTextNode* clone = nullptr;
    if (symbolCount_ > 0)
    {
        clone = new TextTreeTextNode();
        clone->symbolCount_ = symbolCount_;
    }
    return clone;
}

TextTreeNode* TextTreeTextNode::IncrementReferenceCount(ElementEdge edge, int delta)
{
    TextTreeTextNode* node;
    TextTreeTextNode* mergeNode;

    if (delta == 0)
    {
        return this;
    }

    if (positionRefCount_ > 0 && edge != referencedEdge_)
    {
        node = Split(edge == ElementEdge::BeforeStart ? 0 : symbolCount_, edge);

        node->referencedEdge_ = edge;
        node->positionRefCount_ += delta;

        if (edge == ElementEdge::BeforeStart)
        {
            mergeNode = dynamic_cast<TextTreeTextNode*>(node->GetPreviousNode());
        }
        else
        {
            mergeNode = dynamic_cast<TextTreeTextNode*>(node->GetNextNode());
        }
        if (mergeNode != nullptr && mergeNode->positionRefCount_ == 0)
        {
            mergeNode->Merge();
        }
    }
    else
    {
        node = this;
        referencedEdge_ = edge;
        positionRefCount_ += delta;
    }

    return node;
}

void TextTreeTextNode::DecrementReferenceCount(ElementEdge edge)
{
    (void)edge;
    positionRefCount_--;
    if (positionRefCount_ == 0)
    {
        Merge();
    }
}

TextTreeTextNode* TextTreeTextNode::Split(int localOffset, ElementEdge edge)
{
    TextTreeTextNode* newNode = new TextTreeTextNode();
    TextTreeTextNode* edgeNode;
    ElementEdge newNodeEdge;

    newNode->generation_ = generation_;

    Splay();

    if (positionRefCount_ > 0 && referencedEdge_ == ElementEdge::BeforeStart)
    {
        newNode->symbolOffsetCache_ = (symbolOffsetCache_ == -1) ? -1 : symbolOffsetCache_ + localOffset;
        newNode->symbolCount_ = symbolCount_ - localOffset;

        symbolCount_ = localOffset;

        newNodeEdge = ElementEdge::AfterEnd;
        edgeNode = (edge == ElementEdge::BeforeStart) ? this : newNode;
    }
    else
    {
        newNode->symbolOffsetCache_ = symbolOffsetCache_;
        newNode->symbolCount_ = localOffset;

        symbolOffsetCache_ = (symbolOffsetCache_ == -1) ? -1 : symbolOffsetCache_ + localOffset;
        symbolCount_ -= localOffset;

        newNodeEdge = ElementEdge::BeforeStart;
        edgeNode = (edge == ElementEdge::BeforeStart) ? newNode : this;
    }

    newNode->InsertAtNode(this, newNodeEdge);

    return edgeNode;
}

void TextTreeTextNode::Merge()
{
    TextTreeTextNode* previousNode = dynamic_cast<TextTreeTextNode*>(GetPreviousNode());
    TextTreeTextNode* nextNode;

    if (previousNode != nullptr &&
        (previousNode->positionRefCount_ == 0 || previousNode->referencedEdge_ == ElementEdge::BeforeStart))
    {
        Remove();
        parentNode_ = nullptr;
        previousNode->Splay();

        previousNode->symbolCount_ += symbolCount_;
    }
    else
    {
        previousNode = this;
    }

    nextNode = dynamic_cast<TextTreeTextNode*>(previousNode->GetNextNode());

    if (nextNode != nullptr)
    {
        if (previousNode->positionRefCount_ == 0 &&
            (nextNode->positionRefCount_ == 0 || nextNode->referencedEdge_ == ElementEdge::AfterEnd))
        {
            previousNode->Remove();
            previousNode->parentNode_ = nullptr;
            nextNode->Splay();

            if (nextNode->symbolOffsetCache_ != -1)
            {
                nextNode->symbolOffsetCache_ -= previousNode->symbolCount_;
            }
            nextNode->symbolCount_ += previousNode->symbolCount_;
        }
        else if ((previousNode->positionRefCount_ == 0 ||
                  previousNode->referencedEdge_ == ElementEdge::BeforeStart) &&
                 nextNode->positionRefCount_ == 0)
        {
            nextNode->Remove();
            nextNode->parentNode_ = nullptr;
            previousNode->Splay();

            previousNode->symbolCount_ += nextNode->symbolCount_;
        }
    }
}

} // namespace vaml
