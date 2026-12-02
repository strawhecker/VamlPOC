#pragma once
// ITextPointer — 1:1 with PresentationFramework/System/Windows/Documents/ITextPointer.cs
// (internal interface): 36 methods + 9 properties, mirrored member-for-member.
//
// C++ mappings (match the conventions already used by StaticTextPointer / ITextContainer):
//   C# object             -> ::vaml::Value
//   C# Type               -> ::vaml::Type
//   C# DependencyProperty -> ::vaml::DependencyProperty*
//   C# string             -> std::string
//   C# char[]             -> char*
//   C# Rect               -> ::vaml::Rect
// By-value return types are forward-declared here (legal in pure-virtual declarations);
// implementers/consumers include the concrete headers.
// TRACKING: S1505.

#include <string>

#include "vaml/core/export.h"
#include "vaml/core/ElementEdge.h"
#include "vaml/core/LogicalDirection.h"
#include "vaml/core/TextPointerContext.h"

namespace vaml {

struct Rect;
struct StaticTextPointer;
class ITextContainer;
class DependencyObject;
class DependencyProperty;
class LocalValueEnumerator;
class Type;
class Value;

class VAML_CORE_EXPORT ITextPointer
{
public:
    virtual ~ITextPointer() = default;

    // ---- Constructors ----
    virtual ITextPointer* CreatePointer() = 0;
    virtual StaticTextPointer CreateStaticPointer() = 0;
    virtual ITextPointer* CreatePointer(int offset) = 0;
    virtual ITextPointer* CreatePointer(LogicalDirection gravity) = 0;
    virtual ITextPointer* CreatePointer(int offset, LogicalDirection gravity) = 0;

    // ---- Methods ----
    virtual void SetLogicalDirection(LogicalDirection direction) = 0;
    virtual int CompareTo(ITextPointer* position) = 0;
    virtual int CompareTo(StaticTextPointer position) = 0;
    virtual bool HasEqualScope(ITextPointer* position) = 0;
    virtual TextPointerContext GetPointerContext(LogicalDirection direction) = 0;
    virtual int GetOffsetToPosition(ITextPointer* position) = 0;
    virtual int GetTextRunLength(LogicalDirection direction) = 0;
    virtual std::string GetTextInRun(LogicalDirection direction) = 0;
    virtual int GetTextInRun(LogicalDirection direction, char* textBuffer, int startIndex, int count) = 0;
    virtual Value GetAdjacentElement(LogicalDirection direction) = 0;
    virtual void MoveToPosition(ITextPointer* position) = 0;
    virtual int MoveByOffset(int offset) = 0;
    virtual bool MoveToNextContextPosition(LogicalDirection direction) = 0;
    virtual ITextPointer* GetNextContextPosition(LogicalDirection direction) = 0;
    virtual bool MoveToInsertionPosition(LogicalDirection direction) = 0;
    virtual ITextPointer* GetInsertionPosition(LogicalDirection direction) = 0;
    virtual ITextPointer* GetFormatNormalizedPosition(LogicalDirection direction) = 0;
    virtual bool MoveToNextInsertionPosition(LogicalDirection direction) = 0;
    virtual ITextPointer* GetNextInsertionPosition(LogicalDirection direction) = 0;
    virtual void MoveToElementEdge(ElementEdge edge) = 0;
    virtual int MoveToLineBoundary(int count) = 0;
    virtual Rect GetCharacterRect(LogicalDirection direction) = 0;
    virtual void Freeze() = 0;
    virtual ITextPointer* GetFrozenPointer(LogicalDirection logicalDirection) = 0;
    virtual void InsertTextInRun(std::string textData) = 0;
    virtual void DeleteContentToPosition(ITextPointer* limit) = 0;
    virtual Type GetElementType(LogicalDirection direction) = 0;
    virtual Value GetValue(DependencyProperty* formattingProperty) = 0;
    virtual Value ReadLocalValue(DependencyProperty* formattingProperty) = 0;
    virtual LocalValueEnumerator GetLocalValueEnumerator() = 0;
    virtual bool ValidateLayout() = 0;

    // ---- Properties ----
    virtual ITextContainer* get_TextContainer() const = 0;
    virtual bool get_HasValidLayout() const = 0;
    virtual bool get_IsAtCaretUnitBoundary() const = 0;
    virtual LogicalDirection get_LogicalDirection() const = 0;
    virtual Type get_ParentType() const = 0;
    virtual bool get_IsAtInsertionPosition() const = 0;
    virtual bool get_IsFrozen() const = 0;
    virtual int get_Offset() const = 0;
    virtual int get_CharOffset() const = 0;
};

} // namespace vaml
