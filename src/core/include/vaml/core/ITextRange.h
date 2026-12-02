#pragma once
// ITextRange — 1:1 with PresentationFramework/System/Windows/Documents/ITextRange.cs
// (internal interface, 394 lines). Abstract TextOM range contract. Dependencies are
// forward-declared; concrete mapping (TextRange/TextRangeBase) lands with the engine.
// TRACKING: S1505.

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "vaml/core/export.h"
#include "vaml/core/Value.h"

namespace vaml {

class ITextPointer;
class DependencyProperty;
class UIElement;
class TextSegment;
class ChangeBlockUndoRecord;
class Stream;

class VAML_CORE_EXPORT ITextRange
{
public:
    virtual ~ITextRange() = default;

    // ---- Selection building ----
    virtual bool Contains(ITextPointer* position) = 0;
    virtual void Select(ITextPointer* position1, ITextPointer* position2) = 0;
    virtual void SelectWord(ITextPointer* position) = 0;
    virtual void SelectParagraph(ITextPointer* position) = 0;
    virtual void ApplyTypingHeuristics(bool overType) = 0;
    virtual Value GetPropertyValue(DependencyProperty* formattingProperty) = 0;
    virtual UIElement* GetUIElementSelected() = 0;

    // ---- Serialization ----
    virtual bool CanSave(const std::string& dataFormat) = 0;
    virtual void Save(Stream& stream, const std::string& dataFormat) = 0;
    virtual void Save(Stream& stream, const std::string& dataFormat, bool preserveTextElements) = 0;

    // ---- Change notifications ----
    virtual void BeginChange() = 0;
    virtual void BeginChangeNoUndo() = 0;
    virtual void EndChange() = 0;
    virtual void EndChange(bool disableScroll, bool skipEvents) = 0;
    virtual std::shared_ptr<void> DeclareChangeBlock() = 0;                 // IDisposable
    virtual std::shared_ptr<void> DeclareChangeBlock(bool disableScroll) = 0;
    virtual void NotifyChanged(bool disableScroll, bool skipEvents) = 0;

    // ---- Properties ----
    virtual bool IgnoreTextUnitBoundaries() const = 0;
    virtual ITextPointer* Start() = 0;
    virtual ITextPointer* End() = 0;
    virtual bool IsEmpty() const = 0;
    virtual std::vector<std::shared_ptr<TextSegment>> TextSegments() = 0;
    virtual bool HasConcreteTextContainer() const = 0;
    virtual std::string Text() = 0;
    virtual void set_Text(const std::string& value) = 0;
    virtual std::string Xml() = 0;
    virtual bool IsTableCellRange() const = 0;
    virtual int ChangeBlockLevel() const = 0;

    // ---- Events ----
    std::function<void()> Changed;
    virtual void FireChanged() = 0;

    // ---- Private-field contract members (storage provided by implementers) ----
    virtual std::uint32_t _ContentGeneration() const = 0;
    virtual void set__ContentGeneration(std::uint32_t v) = 0;
    virtual bool _IsTableCellRange() const = 0;
    virtual void set__IsTableCellRange(bool v) = 0;
    virtual std::vector<std::shared_ptr<TextSegment>> _TextSegments() = 0;
    virtual void set__TextSegments(const std::vector<std::shared_ptr<TextSegment>>& v) = 0;
    virtual int _ChangeBlockLevel() const = 0;
    virtual void set__ChangeBlockLevel(int v) = 0;
    virtual std::shared_ptr<ChangeBlockUndoRecord> _ChangeBlockUndoRecord() = 0;
    virtual void set__ChangeBlockUndoRecord(const std::shared_ptr<ChangeBlockUndoRecord>& v) = 0;
    virtual bool _IsChanged() const = 0;
    virtual void set__IsChanged(bool v) = 0;
};

} // namespace vaml
