#pragma once
// ITextSelection — 1:1 with PresentationFramework/System/Windows/Documents/ITextSelection.cs
// (internal interface, 182 lines) : ITextRange. Selection state for TextEditor.
// TRACKING: S1505.

#include "vaml/core/export.h"
#include "vaml/core/ITextRange.h"
#include "vaml/core/ITextPointer.h"
#include "vaml/core/LogicalDirection.h"
#include "vaml/core/Geometry.h"

namespace vaml {

class TextEditor;
class ITextView;
class CaretElement;

class VAML_CORE_EXPORT ITextSelection : public ITextRange
{
public:
    virtual ~ITextSelection() = default;

    // ---- Extending via movingEnd movements ----
    virtual void SetCaretToPosition(ITextPointer* caretPosition, LogicalDirection direction,
                                    bool allowStopAtLineEnd, bool allowStopNearSpace) = 0;
    virtual void ExtendToPosition(ITextPointer* textPosition) = 0;
    virtual bool ExtendToNextInsertionPosition(LogicalDirection direction) = 0;
    virtual bool Contains(Point point) = 0;

    // ---- Interaction with selection host ----
    virtual void OnDetach() = 0;
    virtual void UpdateCaretAndHighlight() = 0;
    virtual void OnTextViewUpdated() = 0;
    virtual void DetachFromVisualTree() = 0;
    virtual void RefreshCaret() = 0;
    virtual void OnInterimSelectionChanged(bool interimSelection) = 0;

    // ---- Selection heuristics ----
    virtual void SetSelectionByMouse(ITextPointer* cursorPosition, Point cursorMousePoint) = 0;
    virtual void ExtendSelectionByMouse(ITextPointer* cursorPosition, bool forceWordSelection,
                                        bool forceParagraphSelection) = 0;

    // ---- Table selection ----
    virtual bool ExtendToNextTableRow(LogicalDirection direction) = 0;
    virtual void OnCaretNavigation() = 0;
    virtual void ValidateLayout() = 0;

    // ---- Properties ----
    virtual TextEditor* TextEditor() = 0;
    virtual ITextView* TextView() = 0;
    virtual bool IsInterimSelection() const = 0;
    virtual ITextPointer* AnchorPosition() = 0;
    virtual ITextPointer* MovingPosition() = 0;
    virtual CaretElement* CaretElement() = 0;
    virtual bool CoversEntireContent() const = 0;
};

} // namespace vaml
