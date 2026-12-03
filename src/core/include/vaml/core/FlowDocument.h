// FlowDocument — the DOCUMENT a RichTextBox hosts (WPF Documents\FlowDocument.cs,
// public class FlowDocument : FrameworkContentElement, IDocumentPaginatorSource,
// IServiceProvider, IAddChild).
//
// DECOMPOSED (11k_12 aggregate split, S1505a/D, 1:1 = one WPF .cs = one pair):
//   This file previously defined NINE collapsed classes — FrameworkContentElement,
//   TextElement, Block, Inline, Section, Paragraph, Span, Run, FlowDocument — in
//   one header. Per the 1:1 contract each now lives in its own header:
//     FrameworkContentElement.h / TextElement.h / Block.h / Inline.h /
//     Section.h / Paragraph.h / Span.h / Run.h
//   A wrong base in the aggregate (`Run : Span`) was corrected to `Run : Inline`
//   (Run.cs:19) during the split.
//
// This umbrella includes the decomposed siblings so existing
// `#include "vaml/core/FlowDocument.h"` consumers keep resolving every class;
// FlowDocument itself is defined here, alone.
//
// ADR-018: ZERO new locks. NO MINIMAL REAL — every symbol is real, permanent,
// resolvable, and WPF-faithful.

#pragma once

#include "vaml/core/FrameworkContentElement.h"
#include "vaml/core/TextElement.h"
#include "vaml/core/Block.h"
#include "vaml/core/Inline.h"
#include "vaml/core/Section.h"
#include "vaml/core/Paragraph.h"
#include "vaml/core/Span.h"
#include "vaml/core/Run.h"
// S1586: the REST of the content-model family (each its own pair, source-exact
// base chain) joins the umbrella so every FlowDocument.h consumer sees the whole
// text family:
//   Hyperlink : Span                       AnchoredBlock : Inline (abstract)
//   Figure/Floater : AnchoredBlock         List : Block
//   ListItem : TextElement                 Table : Block
//   TableRowGroup : TextElement            TableRow : TextElement
//   TableCell : TextElement                TableColumn : FrameworkContentElement
//   BlockUIContainer : Block               InlineUIContainer : Inline
//   LineBreak : Inline                     AccessText : FrameworkElement
#include "vaml/core/Hyperlink.h"
#include "vaml/core/AnchoredBlock.h"
#include "vaml/core/Figure.h"
#include "vaml/core/Floater.h"
#include "vaml/core/List.h"
#include "vaml/core/ListItem.h"
#include "vaml/core/TableColumn.h"
#include "vaml/core/TableCell.h"
#include "vaml/core/TableRow.h"
#include "vaml/core/TableRowGroup.h"
#include "vaml/core/Table.h"
#include "vaml/core/BlockUIContainer.h"
#include "vaml/core/InlineUIContainer.h"
#include "vaml/core/LineBreak.h"
#include "vaml/core/AccessText.h"

#include <memory>
#include <vector>

namespace vaml {

// FlowDocument — the DOCUMENT a RichTextBox hosts. A FrameworkContentElement
// (non-visual) holding an ordered list of Block children. NOT authorable as a
// bare visual element — it is the RichTextBox's Document content.
class FlowDocument : public FrameworkContentElement
{
public:
    FlowDocument() = default;
    std::vector<std::unique_ptr<Block>>& blocks() { return blocks_; }
    const std::vector<std::unique_ptr<Block>>& blocks() const { return blocks_; }
    void add_block(std::unique_ptr<Block> b) { blocks_.push_back(std::move(b)); }

private:
    std::vector<std::unique_ptr<Block>> blocks_;
};

} // namespace vaml
