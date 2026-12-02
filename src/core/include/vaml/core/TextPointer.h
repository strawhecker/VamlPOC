#pragma once
// TextPointer — concrete content position (WPF System.Windows.Documents.TextPointer:
// `class TextPointer : ContentPosition, ITextPointer`). Navigation core; the
// visual hit-test/layout surface is behind a host seam (rendering stripped).
#include <cstdint>

#include "vaml/core/ContentPosition.h"
#include "vaml/core/ITextPointer.h"
#include "vaml/core/LogicalDirection.h"
#include "vaml/core/TextPointerContext.h"
#include "vaml/core/SplayTreeNode.h"  // ElementEdge
#include "vaml/core/Geometry.h"       // Rect
#include "vaml/core/Value.h"
#include "vaml/core/export.h"

namespace vaml {

class TextContainer;
class TextTreeNode;
class TextRange;
class StaticTextPointer;

class VAML_CORE_EXPORT TextPointer : public ContentPosition, public ITextPointer
{
public:
    TextPointer(TextContainer* tree, TextTreeNode* node, ElementEdge edge,
                LogicalDirection direction);
    TextPointer(const TextPointer& other);
    TextPointer& operator=(const TextPointer& other);
    ~TextPointer() override;

    // --- ITextPointer ---
    [[nodiscard]] LogicalDirection GetLogicalDirection() const override { return direction_; }
    [[nodiscard]] bool GetIsFrozen() const override { return false; }
    int GetOffsetToPosition(ITextPointer* position) override;
    TextPointerContext GetPointerContext(LogicalDirection direction) override;
    Rect GetCharacterRect(LogicalDirection direction) override;
    ITextPointer* GetNextInsertionPosition(LogicalDirection direction) override;
    ITextPointer* GetNextContextPosition(LogicalDirection direction) override;
    ITextPointer* GetPositionAtOffset(int offset) override;
    ITextPointer* GetPositionAtOffset(int offset, LogicalDirection direction) override;
    Value GetValue() override;
    Value GetValue(LogicalDirection direction) override;
    ITextPointer* CreatePointer() override;
    int CompareTo(ITextPointer* position) override;
    void Freeze() override;

    // --- navigation helpers ---
    [[nodiscard]] bool IsInSameDocument(const TextPointer& other) const;
    [[nodiscard]] int GetSymbolOffset() const;

    // WPF TextPointer internal Node / Edge properties (consumed by
    // TextTreeNode.InsertAtPosition -> InsertAtNode(position.Node, position.Edge)).
    [[nodiscard]] TextTreeNode* Node() const noexcept { return node_; }
    [[nodiscard]] ElementEdge Edge() const noexcept { return edge_; }

private:
    TextContainer* tree_;
    TextTreeNode* node_;
    ElementEdge edge_;
    LogicalDirection direction_;
    std::uint32_t generation_ = 0;
    int symbolOffset_ = 0;
    bool hasValidLayout_ = false;
    int cachedSymbolOffset_ = 0;
    std::uint32_t cachedSymbolOffsetGeneration_ = 0;
    Rect layoutBox_;
    int layoutBoxVersion_ = 0;
};

} // namespace vaml
