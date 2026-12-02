// TextTreeTextElementNode — WPF TextTreeTextElementNode (internal class
// TextTreeTextElementNode : TextTreeNode). A node wrapping a TextElement, with
// BeforeStart/AfterStart/BeforeEnd/AfterEnd edge reference counts. 1:1 with
// PresentationFramework/.../Documents/TextTreeTextElementNode.cs (MIT).

#pragma once

#include <cassert>
#include <cstdint>

#include "vaml/core/TextTreeNode.h"
#include "vaml/core/export.h"

namespace vaml {

class TextElement;

class VAML_CORE_EXPORT TextTreeTextElementNode : public TextTreeNode
{
public:
    // TextTreeTextElementNode.cs ctor: parameterless; only _symbolOffsetCache = -1.
    // (_symbolCount / _imeCharCount default to 0; TextElement is assigned by the
    //  owner via the TextElement property. SymbolCount becomes 2 once inserted.)
    TextTreeTextElementNode();

    // WPF: TextElement property (get/set).
    [[nodiscard]] TextElement* GetTextElement() const noexcept { return _textElement; }
    void SetTextElement(TextElement* value) noexcept { _textElement = value; }

    // WPF: IMELeftEdgeCharCount => TextElement.IMELeftEdgeCharCount (-1 if none).
    [[nodiscard]] int IMELeftEdgeCharCount() const noexcept;

    // SplayTreeNode.cs GetIMECharOffset reads a TextTreeTextElementNode's
    // IMELeftEdgeCharCount via a runtime type test (`node as TextTreeTextElementNode`).
    // The concrete node supplies the value through this base hook.
    [[nodiscard]] int get_IMELeftEdgeCharCount() const override { return IMELeftEdgeCharCount(); }

    // --- SplayTreeNode accessors ---
    SplayTreeNode* ParentNode() const override { return _parentNode; }
    void SetParentNode(SplayTreeNode* n) override { _parentNode = static_cast<TextTreeNode*>(n); }
    SplayTreeNode* ContainedNode() const override { return _containedNode; }
    void SetContainedNode(SplayTreeNode* n) override { _containedNode = static_cast<TextTreeNode*>(n); }
    SplayTreeNode* LeftChildNode() const override { return _leftChildNode; }
    void SetLeftChildNode(SplayTreeNode* n) override { _leftChildNode = static_cast<TextTreeNode*>(n); }
    SplayTreeNode* RightChildNode() const override { return _rightChildNode; }
    void SetRightChildNode(SplayTreeNode* n) override { _rightChildNode = static_cast<TextTreeNode*>(n); }
    int LeftSymbolCount() const override { return _leftSymbolCount; }
    void SetLeftSymbolCount(int v) override { _leftSymbolCount = v; }
    int LeftCharCount() const override { return _leftCharCount; }
    void SetLeftCharCount(int v) override { _leftCharCount = v; }
    std::uint32_t Generation() const override { return _generation; }
    void SetGeneration(std::uint32_t v) override { _generation = v; }
    int SymbolOffsetCache() const override { return _symbolOffsetCache; }
    void SetSymbolOffsetCache(int v) override { _symbolOffsetCache = v; }
    int SymbolCount() const override { return _symbolCount; }
    void SetSymbolCount(int v) override { _symbolCount = v; }
    int IMECharCount() const override { return _imeCharCount; }
    void SetIMECharCount(int v) override { _imeCharCount = v; }

    // Returns true if this node is the leftmost sibling of its parent.
    bool IsFirstSibling()
    {
        Splay();
        return _leftChildNode == nullptr;
    }

    // --- TextTreeNode abstract ---
    TextTreeNode* Clone() override;
    TextPointerContext GetPointerContext(LogicalDirection direction) override
    {
        return direction == LogicalDirection::Forward
                   ? TextPointerContext::ElementStart
                   : TextPointerContext::ElementEnd;
    }
    // WPF: elements track all four edges; setters assert(value) then OR.
    bool BeforeStartReferenceCount() const override { return (_edgeReferenceCounts & static_cast<unsigned>(ElementEdge::BeforeStart)) != 0; }
    void SetBeforeStartReferenceCount(bool v) override { assert(v); (void)v; _edgeReferenceCounts |= static_cast<unsigned>(ElementEdge::BeforeStart); }
    bool AfterStartReferenceCount() const override { return (_edgeReferenceCounts & static_cast<unsigned>(ElementEdge::AfterStart)) != 0; }
    void SetAfterStartReferenceCount(bool v) override { assert(v); (void)v; _edgeReferenceCounts |= static_cast<unsigned>(ElementEdge::AfterStart); }
    bool BeforeEndReferenceCount() const override { return (_edgeReferenceCounts & static_cast<unsigned>(ElementEdge::BeforeEnd)) != 0; }
    void SetBeforeEndReferenceCount(bool v) override { assert(v); (void)v; _edgeReferenceCounts |= static_cast<unsigned>(ElementEdge::BeforeEnd); }
    bool AfterEndReferenceCount() const override { return (_edgeReferenceCounts & static_cast<unsigned>(ElementEdge::AfterEnd)) != 0; }
    void SetAfterEndReferenceCount(bool v) override { assert(v); (void)v; _edgeReferenceCounts |= static_cast<unsigned>(ElementEdge::AfterEnd); }

private:
    int _leftSymbolCount = 0;
    int _leftCharCount = 0;
    TextTreeNode* _parentNode = nullptr;
    TextTreeNode* _containedNode = nullptr;
    TextTreeNode* _leftChildNode = nullptr;
    TextTreeNode* _rightChildNode = nullptr;
    int _symbolOffsetCache = -1;
    std::uint32_t _generation = 0;
    int _symbolCount = 0;
    int _imeCharCount = 0;
    unsigned _edgeReferenceCounts = 0;
    TextElement* _textElement = nullptr;
};

} // namespace vaml
