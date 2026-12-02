#pragma once
// ITextContainer — 1:1 with PresentationFramework/System/Windows/Documents/ITextContainer.cs
// (internal interface, 180 lines). Abstract linear-text-document contract.
// Dependencies forward-declared; concrete TextContainer lands with the engine.
// TRACKING: S1505.

#include <cstdint>
#include <functional>

#include "vaml/core/export.h"
#include "vaml/core/Value.h"
#include "vaml/core/LogicalDirection.h"
#include "vaml/core/TextPointerContext.h"

namespace vaml {

class ITextPointer;
struct StaticTextPointer;
class DependencyObject;
class Highlights;
class ITextSelection;
class UndoManager;
class ITextView;
class DependencyProperty;

class VAML_CORE_EXPORT ITextContainer
{
public:
    virtual ~ITextContainer() = default;

    // ---- Change notifications ----
    virtual void BeginChange() = 0;
    virtual void BeginChangeNoUndo() = 0;
    virtual void EndChange() = 0;
    virtual void EndChange(bool skipEvents) = 0;

    // ---- Pointer creation / navigation ----
    virtual ITextPointer* CreatePointerAtOffset(int offset, LogicalDirection direction) = 0;
    virtual ITextPointer* CreatePointerAtCharOffset(int charOffset, LogicalDirection direction) = 0;
    virtual ITextPointer* CreateDynamicTextPointer(StaticTextPointer position, LogicalDirection direction) = 0;
    virtual StaticTextPointer CreateStaticPointerAtOffset(int offset) = 0;
    virtual TextPointerContext GetPointerContext(StaticTextPointer pointer, LogicalDirection direction) = 0;
    virtual int GetOffsetToPosition(StaticTextPointer position1, StaticTextPointer position2) = 0;
    virtual int GetTextInRun(StaticTextPointer position, LogicalDirection direction,
                             char16_t* textBuffer, int startIndex, int count) = 0;
    virtual Value GetAdjacentElement(StaticTextPointer position, LogicalDirection direction) = 0;
    virtual DependencyObject* GetParent(StaticTextPointer position) = 0;
    virtual StaticTextPointer CreatePointer(StaticTextPointer position, int offset) = 0;
    virtual StaticTextPointer GetNextContextPosition(StaticTextPointer position, LogicalDirection direction) = 0;
    virtual int CompareTo(StaticTextPointer position1, StaticTextPointer position2) = 0;
    virtual int CompareTo(StaticTextPointer position1, ITextPointer* position2) = 0;
    virtual Value GetValue(StaticTextPointer position, DependencyProperty* formattingProperty) = 0;

    // ---- Properties ----
    virtual bool IsReadOnly() const = 0;
    virtual ITextPointer* Start() = 0;
    virtual ITextPointer* End() = 0;
    virtual DependencyObject* Parent() = 0;
    virtual Highlights* Highlights() = 0;
    virtual ITextSelection* TextSelection() = 0;
    virtual void set_TextSelection(ITextSelection* value) = 0;
    virtual UndoManager* UndoManager() = 0;
    virtual ITextView* TextView() = 0;
    virtual void set_TextView(ITextView* value) = 0;
    virtual int SymbolCount() const = 0;
    virtual int IMECharCount() const = 0;
    virtual std::uint32_t Generation() const = 0;

    // ---- Events ----
    std::function<void()> Changing;
    std::function<void()> Change;
    std::function<void()> Changed;
};

} // namespace vaml
