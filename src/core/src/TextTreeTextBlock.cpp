// TextTreeTextBlock.cpp - S1505 gap-buffer text block (WPF TextTreeTextBlock.cs).
// A block of raw UTF-16 text using the buffer-gap algorithm, as one SplayTreeNode
// in a TextContainer's block tree. std::vector<char16_t> is the char[] buffer
// (size == capacity; Count == size - gapSize). Depends only on the abstract
// SplayTreeNode accessors (+ its concrete Splay()/InsertAtNode), so it is
// unit-testable in isolation with no TextContainer/TextPointer.

#include "vaml/core/TextTreeTextBlock.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <vector>

namespace vaml {

TextTreeTextBlock::TextTreeTextBlock(int size)
{
    assert(size > 0);
    assert(size <= MaxBlockSize);
    text_.assign(static_cast<std::size_t>(size), char16_t{0});
    gapOffset_ = 0;
    gapSize_ = size;
}

int TextTreeTextBlock::InsertText(int logicalOffset, std::u16string_view text,
                                  int textStartIndex, int textEndIndex)
{
    assert(textStartIndex <= textEndIndex);

    // Splay this node so we don't invalidate any LeftSymbolCounts.
    Splay();

    int count = textEndIndex - textStartIndex;

    if (static_cast<int>(text_.size()) < MaxBlockSize && count > gapSize_)
    {
        // Grow this block - allocate no more than the caller asks for, up to MaxBlockSize.
        const int newLen = std::min(Count() + count, MaxBlockSize);
        std::vector<char16_t> newText(static_cast<std::size_t>(newLen));
        std::memcpy(newText.data(), text_.data(),
                    static_cast<std::size_t>(gapOffset_) * sizeof(char16_t));
        const int rightOfGapLength =
            static_cast<int>(text_.size()) - (gapOffset_ + gapSize_);
        std::memcpy(newText.data() + (newLen - rightOfGapLength),
                    text_.data() + (gapOffset_ + gapSize_),
                    static_cast<std::size_t>(rightOfGapLength) * sizeof(char16_t));
        gapSize_ += newLen - static_cast<int>(text_.size());
        text_ = std::move(newText);
    }

    // Move the gap to the insert point.
    if (logicalOffset != gapOffset_)
    {
        MoveGap(logicalOffset);
    }

    // Truncate the copy to the available gap.
    count = std::min(count, gapSize_);

    std::memcpy(text_.data() + gapOffset_,
                text.data() + textStartIndex,
                static_cast<std::size_t>(count) * sizeof(char16_t));

    // Update the gap.
    gapOffset_ += count;
    gapSize_ -= count;

    return count;
}

TextTreeTextBlock* TextTreeTextBlock::SplitBlock()
{
    assert(gapSize_ == 0);
    assert(static_cast<int>(text_.size()) == MaxBlockSize);

    TextTreeTextBlock* newBlock = new TextTreeTextBlock(MaxBlockSize);
    bool insertBefore;

    if (gapOffset_ < MaxBlockSize / 2)
    {
        // Copy the left text over to the new block.
        std::memcpy(newBlock->text_.data(), text_.data(),
                    static_cast<std::size_t>(gapOffset_) * sizeof(char16_t));
        newBlock->gapOffset_ = gapOffset_;
        newBlock->gapSize_ = MaxBlockSize - gapOffset_;

        // Remove the left text from this block.
        gapSize_ += gapOffset_;
        gapOffset_ = 0;

        insertBefore = true;
    }
    else
    {
        // Copy the right text over to the new block (at the same offset, left of it is gap).
        std::memcpy(newBlock->text_.data() + gapOffset_,
                    text_.data() + gapOffset_,
                    static_cast<std::size_t>(MaxBlockSize - gapOffset_) * sizeof(char16_t));
        assert(newBlock->gapOffset_ == 0);
        newBlock->gapSize_ = gapOffset_;

        // Remove the right text from this block.
        gapSize_ = MaxBlockSize - gapOffset_;

        insertBefore = false;
    }

    // Add the new node to the splay tree.
    newBlock->InsertAtNode(this, insertBefore);

    return newBlock;
}

void TextTreeTextBlock::RemoveText(int logicalOffset, int count)
{
    assert(logicalOffset >= 0);
    assert(count >= 0);
    assert(logicalOffset + count <= Count());

#ifndef NDEBUG
    const int originalCountToRemove = count;
    const int originalCount = Count();
#else
    (void)0;
#endif

    // Splay this node so we don't invalidate any LeftSymbolCounts.
    Splay();

    // Remove text before the gap.
    if (logicalOffset < gapOffset_)
    {
        if (logicalOffset + count < gapOffset_)
        {
            // Shift text over.
            MoveGap(logicalOffset + count);
        }

        // Extend the gap to "remove" the text.
        const int precedingTextToRemoveCount =
            (logicalOffset + count == gapOffset_) ? count : gapOffset_ - logicalOffset;
        gapOffset_ -= precedingTextToRemoveCount;
        gapSize_ += precedingTextToRemoveCount;

        // Adjust logicalOffset, count, so that they follow the gap below.
        logicalOffset = gapOffset_;
        count -= precedingTextToRemoveCount;
    }

    // Make offset relative to text after the gap.
    logicalOffset += gapSize_;

    // Remove text after the gap.
    if (logicalOffset > gapOffset_ + gapSize_)
    {
        // Shift text over.
        MoveGap(logicalOffset - gapSize_);
    }

    // Extend the gap to "remove" the text.
    gapSize_ += count;
    assert(gapOffset_ + gapSize_ <= static_cast<int>(text_.size()));
#ifndef NDEBUG
    assert(originalCount == Count() + originalCountToRemove);
#endif
}

int TextTreeTextBlock::ReadText(int logicalOffset, int count, char16_t* chars,
                                int charsStartIndex)
{
    const int originalCount = count;

    // Read text before the gap.
    if (logicalOffset < gapOffset_)
    {
        const int copyCount = std::min(count, gapOffset_ - logicalOffset);
        std::memcpy(chars + charsStartIndex, text_.data() + logicalOffset,
                    static_cast<std::size_t>(copyCount) * sizeof(char16_t));
        count -= copyCount;
        charsStartIndex += copyCount;

        // Adjust logicalOffset, so that it will follow the gap below.
        logicalOffset = gapOffset_;
    }

    if (count > 0)
    {
        // Make offset relative to text after the gap.
        logicalOffset += gapSize_;

        // Read the text following the gap.
        const int copyCount = std::min(count, static_cast<int>(text_.size()) - logicalOffset);
        std::memcpy(chars + charsStartIndex, text_.data() + logicalOffset,
                    static_cast<std::size_t>(copyCount) * sizeof(char16_t));
        count -= copyCount;
    }

    return originalCount - count;
}

void TextTreeTextBlock::MoveGap(int offset)
{
    int sourceOffset;
    int destinationOffset;
    int count;

    if (offset < gapOffset_)
    {
        sourceOffset = offset;
        destinationOffset = offset + gapSize_;
        count = gapOffset_ - offset;
    }
    else
    {
        sourceOffset = gapOffset_ + gapSize_;
        destinationOffset = gapOffset_;
        count = offset - gapOffset_;
    }

    std::memmove(text_.data() + destinationOffset, text_.data() + sourceOffset,
                 static_cast<std::size_t>(count) * sizeof(char16_t));
    gapOffset_ = offset;
}

} // namespace vaml
