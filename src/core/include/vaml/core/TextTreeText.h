#pragma once
// TextTreeText — 1:1 with TextTreeText.cs (PresentationFramework, MIT).
// Static manipulators over a TextTreeRootTextBlock's gap-buffer text blocks.
// object(text:string|char[]) -> std::u16string_view; char[] -> std::u16string.
// TRACKING: S1505 (text engine) — raw text store.

#include <string>
#include <string_view>

#include "vaml/core/export.h"

namespace vaml {

class TextTreeRootTextBlock;
class TextTreeTextBlock;

class VAML_CORE_EXPORT TextTreeText
{
public:
    static void InsertText(TextTreeRootTextBlock* rootTextBlock, int offset, std::u16string_view text);
    static void RemoveText(TextTreeRootTextBlock* rootTextBlock, int offset, int count);
    static std::u16string CutText(TextTreeRootTextBlock* rootTextBlock, int offset, int count);
    static void ReadText(TextTreeRootTextBlock* rootTextBlock, int offset, int count, char16_t* chars, int startIndex);

    static void InsertObject(TextTreeRootTextBlock* rootTextBlock, int offset);
    static void InsertElementEdges(TextTreeRootTextBlock* rootTextBlock, int offset, int childSymbolCount);
    static void RemoveElementEdges(TextTreeRootTextBlock* rootTextBlock, int offset, int symbolCount);

    static void Remove(TextTreeTextBlock* firstNode, TextTreeTextBlock* lastNode);

private:
    static TextTreeTextBlock* FindBlock(TextTreeRootTextBlock* rootTextBlock, int offset, int& localOffset);
    static void InsertTextLeft(TextTreeTextBlock* rightBlock, std::u16string_view text, int textOffset);
    static void InsertTextRight(TextTreeTextBlock* leftBlock, std::u16string_view text, int textOffset);
};

} // namespace vaml
