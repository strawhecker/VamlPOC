#pragma once
// TextContainerChangeEventArgs — 1:1 with PresentationFramework/System/Windows/Documents/
//   TextContainerChangeEventArgs.cs
//   internal class TextContainerChangeEventArgs : EventArgs
// The arguments sent when a Change event is fired in a TextContainer.
// The C# ctor freezes the input position via ITextPointer.GetFrozenPointer(Forward);
// the resulting pointer is owned by this object (std::unique_ptr) so lifetime is
// explicit (the WPF version relies on GC of the frozen pointer).
// TRACKING: S1505 (text engine) — change-notification types.

#include <memory>

#include "vaml/core/ITextPointer.h"
#include "vaml/core/LogicalDirection.h"
#include "vaml/core/TextChangeType.h"
#include "vaml/core/export.h"

namespace vaml {

class DependencyProperty;

class VAML_CORE_EXPORT TextContainerChangeEventArgs
{
public:
    TextContainerChangeEventArgs(ITextPointer* textPosition, int count, int charCount,
                                 TextChangeType textChange);
    TextContainerChangeEventArgs(ITextPointer* textPosition, int count, int charCount,
                                 TextChangeType textChange, DependencyProperty* property,
                                 bool affectsRenderOnly);

    ~TextContainerChangeEventArgs();
    TextContainerChangeEventArgs(const TextContainerChangeEventArgs&) = delete;
    TextContainerChangeEventArgs& operator=(const TextContainerChangeEventArgs&) = delete;

    // Position of the segment start, expressed as an ITextPointer.
    [[nodiscard]] ITextPointer* ITextPosition() const noexcept { return textPosition_.get(); }

    // Number of chars covered by this segment.
    [[nodiscard]] int IMECharCount() const noexcept { return charCount_; }

    [[nodiscard]] bool AffectsRenderOnly() const noexcept { return affectsRenderOnly_; }

    [[nodiscard]] int Count() const noexcept { return count_; }

    [[nodiscard]] TextChangeType TextChange() const noexcept { return textChange_; }

    [[nodiscard]] DependencyProperty* Property() const noexcept { return property_; }

private:
    // Position of the segment start, expressed as a frozen ITextPointer.
    std::unique_ptr<ITextPointer> textPosition_;

    // Number of symbols covered by this segment.
    int count_;

    // Number of chars covered by this segment.
    int charCount_;

    // Type of change.
    TextChangeType textChange_;

    DependencyProperty* property_;

    bool affectsRenderOnly_;
};

} // namespace vaml
