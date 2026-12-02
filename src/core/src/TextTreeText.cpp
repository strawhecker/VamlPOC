// TextTreeText — 1:1 with TextTreeText.cs (PresentationFramework, MIT).
#include "vaml/core/TextTreeText.h"

#include <algorithm>

#include "vaml/core/TextTreeTextBlock.h"
#include "vaml/core/TextTreeRootTextBlock.h"
#include "vaml/core/SplayTreeNode.h"

namespace vaml {

void TextTreeText::InsertText(TextTreeRootTextBlock* rootTextBlock, int offset, std::u16string_view text)
{
    int localOffset = 0;
    TextTreeTextBlock* block = FindBlock(rootTextBlock, offset, localOffset);

    const int textLength = static_cast<int>(text.size());
    int insertCount = block->InsertText(localOffset, text, 0, textLength);

    if (insertCount < textLength)
    {
        if (block->GapOffset() < TextTreeTextBlock::MaxBlockSize / 2)
        {
            InsertTextLeft(block, text, insertCount);
        }
        else
        {
            InsertTextRight(block, text, insertCount);
        }
    }
}

void TextTreeText::RemoveText(TextTreeRootTextBlock* rootTextBlock, int offset, int count)
{
    int firstBlockLocalOffset = 0;
    int lastBlockLocalOffset = 0;
    int firstCount;

    if (count == 0)
    {
        return;
    }

    TextTreeTextBlock* firstBlock = FindBlock(rootTextBlock, offset, firstBlockLocalOffset);

    if (firstBlock->Count() == firstBlockLocalOffset)
    {
        firstBlock = dynamic_cast<TextTreeTextBlock*>(firstBlock->GetNextNode());
        firstBlockLocalOffset = 0;
    }

    TextTreeTextBlock* lastBlock = FindBlock(rootTextBlock, offset + count, lastBlockLocalOffset);

    SplayTreeNode* firstRemoveBlock;
    if (firstBlockLocalOffset > 0 || count < firstBlock->Count())
    {
        firstCount = std::min(count, firstBlock->Count() - firstBlockLocalOffset);
        firstBlock->RemoveText(firstBlockLocalOffset, firstCount);
        firstRemoveBlock = firstBlock->GetNextNode();
    }
    else
    {
        firstCount = 0;
        firstRemoveBlock = firstBlock;
    }

    if (count > firstCount)
    {
        int lastCount;
        SplayTreeNode* lastRemoveBlock;

        if (lastBlockLocalOffset < lastBlock->Count())
        {
            lastCount = lastBlockLocalOffset;
            lastBlock->RemoveText(0, lastBlockLocalOffset);
            lastRemoveBlock = lastBlock->GetPreviousNode();
        }
        else
        {
            lastCount = 0;
            lastRemoveBlock = lastBlock;
        }

        if (firstCount + lastCount < count)
        {
            Remove(dynamic_cast<TextTreeTextBlock*>(firstRemoveBlock),
                   dynamic_cast<TextTreeTextBlock*>(lastRemoveBlock));
        }
    }
}

std::u16string TextTreeText::CutText(TextTreeRootTextBlock* rootTextBlock, int offset, int count)
{
    std::u16string text(static_cast<std::size_t>(count), char16_t{0});
    ReadText(rootTextBlock, offset, count, text.data(), 0);
    RemoveText(rootTextBlock, offset, count);
    return text;
}

void TextTreeText::ReadText(TextTreeRootTextBlock* rootTextBlock, int offset, int count, char16_t* chars, int startIndex)
{
    if (count > 0)
    {
        int localOffset = 0;
        TextTreeTextBlock* block = FindBlock(rootTextBlock, offset, localOffset);

        while (true)
        {
            const int blockCount = block->ReadText(localOffset, count, chars, startIndex);
            localOffset = 0;
            count -= blockCount;
            if (count == 0)
            {
                break;
            }

            startIndex += blockCount;
            block = dynamic_cast<TextTreeTextBlock*>(block->GetNextNode());
        }
    }
}

void TextTreeText::InsertObject(TextTreeRootTextBlock* rootTextBlock, int offset)
{
    const std::u16string placeholder(1, static_cast<char16_t>(0xffff));
    InsertText(rootTextBlock, offset, placeholder);
}

void TextTreeText::InsertElementEdges(TextTreeRootTextBlock* rootTextBlock, int offset, int childSymbolCount)
{
    if (childSymbolCount == 0)
    {
        const std::u16string edges(2, static_cast<char16_t>(0xbeef));
        InsertText(rootTextBlock, offset, edges);
    }
    else
    {
        const std::u16string openEdge(1, static_cast<char16_t>(0xbeef));
        const std::u16string closeEdge(1, char16_t{0});
        InsertText(rootTextBlock, offset, openEdge);
        InsertText(rootTextBlock, offset + childSymbolCount + 1, closeEdge);
    }
}

void TextTreeText::RemoveElementEdges(TextTreeRootTextBlock* rootTextBlock, int offset, int symbolCount)
{
    if (symbolCount == 2)
    {
        RemoveText(rootTextBlock, offset, 2);
    }
    else
    {
        RemoveText(rootTextBlock, offset + symbolCount - 1, 1);
        RemoveText(rootTextBlock, offset, 1);
    }
}

TextTreeTextBlock* TextTreeText::FindBlock(TextTreeRootTextBlock* rootTextBlock, int offset, int& localOffset)
{
    int nodeOffset = 0;
    TextTreeTextBlock* node = dynamic_cast<TextTreeTextBlock*>(
        rootTextBlock->ContainedNode()->GetSiblingAtOffset(offset, nodeOffset));

    if (node->LeftSymbolCount() == offset)
    {
        TextTreeTextBlock* previousBlock = dynamic_cast<TextTreeTextBlock*>(node->GetPreviousNode());
        if (previousBlock != nullptr)
        {
            node = previousBlock;
            nodeOffset -= node->SymbolCount();
        }
    }

    localOffset = offset - nodeOffset;
    return node;
}

void TextTreeText::InsertTextLeft(TextTreeTextBlock* rightBlock, std::u16string_view text, int textOffset)
{
    const int length = static_cast<int>(text.size());
    int newBlockCount;

    if (rightBlock->GapOffset() == 0)
    {
        TextTreeTextBlock* neighborBlock = dynamic_cast<TextTreeTextBlock*>(rightBlock->GetPreviousNode());
        if (neighborBlock != nullptr)
        {
            textOffset += neighborBlock->InsertText(neighborBlock->Count(), text, textOffset, length);
        }
    }

    if (textOffset < length)
    {
        newBlockCount = 1;

        TextTreeTextBlock* leftBlock = rightBlock->SplitBlock();
        textOffset += leftBlock->InsertText(leftBlock->Count(), text, textOffset, length);

        int textEndOffset = -1;
        if (textOffset < length)
        {
            const int count = std::min(rightBlock->FreeCapacity(), length - textOffset);
            textEndOffset = length - count;
            rightBlock->InsertText(0, text, textEndOffset, length);

            if (textOffset < textEndOffset)
            {
                newBlockCount += (textEndOffset - textOffset + TextTreeTextBlock::MaxBlockSize - 1) / TextTreeTextBlock::MaxBlockSize;
            }
        }

        for (int i = 1; i < newBlockCount; ++i)
        {
            TextTreeTextBlock* newBlock = new TextTreeTextBlock(TextTreeTextBlock::MaxBlockSize);
            textOffset += newBlock->InsertText(0, text, textOffset, textEndOffset);
            newBlock->InsertAtNode(leftBlock, false /* insertBefore */);
            leftBlock = newBlock;
        }
    }
}

void TextTreeText::InsertTextRight(TextTreeTextBlock* leftBlock, std::u16string_view text, int textOffset)
{
    int newBlockCount;
    int textEndOffset = static_cast<int>(text.size());

    if (leftBlock->GapOffset() == leftBlock->Count())
    {
        TextTreeTextBlock* neighborBlock = dynamic_cast<TextTreeTextBlock*>(leftBlock->GetNextNode());
        if (neighborBlock != nullptr)
        {
            const int count = std::min(neighborBlock->FreeCapacity(), textEndOffset - textOffset);
            neighborBlock->InsertText(0, text, textEndOffset - count, textEndOffset);
            textEndOffset -= count;
        }
    }

    if (textOffset < textEndOffset)
    {
        newBlockCount = 1;

        TextTreeTextBlock* rightBlock = leftBlock->SplitBlock();

        const int count = std::min(rightBlock->FreeCapacity(), textEndOffset - textOffset);
        rightBlock->InsertText(0, text, textEndOffset - count, textEndOffset);
        textEndOffset -= count;

        if (textOffset < textEndOffset)
        {
            textOffset += leftBlock->InsertText(leftBlock->Count(), text, textOffset, textEndOffset);

            if (textOffset < textEndOffset)
            {
                newBlockCount += (textEndOffset - textOffset + TextTreeTextBlock::MaxBlockSize - 1) / TextTreeTextBlock::MaxBlockSize;
            }
        }

        for (int i = 0; i < newBlockCount - 1; ++i)
        {
            TextTreeTextBlock* newBlock = new TextTreeTextBlock(TextTreeTextBlock::MaxBlockSize);
            textOffset += newBlock->InsertText(0, text, textOffset, textEndOffset);
            newBlock->InsertAtNode(leftBlock, false /* insertBefore */);
            leftBlock = newBlock;
        }
    }
}

void TextTreeText::Remove(TextTreeTextBlock* firstNode, TextTreeTextBlock* lastNode)
{
    SplayTreeNode* leftTree;
    SplayTreeNode* containerNode;

    leftTree = firstNode->GetPreviousNode();
    if (leftTree != nullptr)
    {
        leftTree->Split();
        containerNode = leftTree->ParentNode();
        leftTree->SetParentNode(nullptr);
    }
    else
    {
        containerNode = firstNode->GetContainingNode();
    }

    SplayTreeNode* rightTree = lastNode->Split();

    SplayTreeNode* rootNode = SplayTreeNode::Join(leftTree, rightTree);

    if (containerNode != nullptr)
    {
        containerNode->SetContainedNode(rootNode);
    }
    if (rootNode != nullptr)
    {
        rootNode->SetParentNode(containerNode);
    }
}

} // namespace vaml
