#pragma once
// StaticTextPointer — 1:1 with PresentationFramework/System/Windows/Documents/StaticTextPointer.cs
// (internal struct, 217 lines). Stack-allocated minimal TextPointer.
// `object handle0` maps to an opaque std::shared_ptr<void> handle.
// TRACKING: S1505.

#include <cassert>
#include <cstdint>
#include <memory>

#include "vaml/core/export.h"
#include "vaml/core/Value.h"
#include "vaml/core/ITextContainer.h"
#include "vaml/core/LogicalDirection.h"
#include "vaml/core/TextPointerContext.h"

namespace vaml {

class ITextPointer;
class DependencyObject;
class DependencyProperty;

struct VAML_CORE_EXPORT StaticTextPointer
{
    StaticTextPointer() = default;
    StaticTextPointer(ITextContainer* textContainer, std::shared_ptr<void> handle0)
        : StaticTextPointer(textContainer, std::move(handle0), 0) {}
    StaticTextPointer(ITextContainer* textContainer, std::shared_ptr<void> handle0, int handle1)
        : text_container_(textContainer),
          generation_(textContainer ? textContainer->Generation() : 0),
          handle0_(std::move(handle0)),
          handle1_(handle1) {}

    ITextPointer* CreateDynamicTextPointer(LogicalDirection direction)
    { AssertGeneration(); return text_container_->CreateDynamicTextPointer(*this, direction); }
    TextPointerContext GetPointerContext(LogicalDirection direction)
    { AssertGeneration(); return text_container_->GetPointerContext(*this, direction); }
    int GetOffsetToPosition(const StaticTextPointer& position)
    { AssertGeneration(); return text_container_->GetOffsetToPosition(*this, position); }
    int GetTextInRun(LogicalDirection direction, char16_t* textBuffer, int startIndex, int count)
    { AssertGeneration(); return text_container_->GetTextInRun(*this, direction, textBuffer, startIndex, count); }
    Value GetAdjacentElement(LogicalDirection direction)
    { AssertGeneration(); return text_container_->GetAdjacentElement(*this, direction); }
    StaticTextPointer CreatePointer(int offset)
    { AssertGeneration(); return text_container_->CreatePointer(*this, offset); }
    StaticTextPointer GetNextContextPosition(LogicalDirection direction)
    { AssertGeneration(); return text_container_->GetNextContextPosition(*this, direction); }
    int CompareTo(const StaticTextPointer& position) const
    { AssertGeneration(); return text_container_->CompareTo(*this, position); }
    int CompareTo(ITextPointer* position) const
    { AssertGeneration(); return text_container_->CompareTo(*this, position); }
    Value GetValue(DependencyProperty* formattingProperty)
    { AssertGeneration(); return text_container_->GetValue(*this, formattingProperty); }

    static StaticTextPointer Min(const StaticTextPointer& position1, const StaticTextPointer& position2)
    { return position1.CompareTo(position2) <= 0 ? position1 : position2; }
    static StaticTextPointer Max(const StaticTextPointer& position1, const StaticTextPointer& position2)
    { return position1.CompareTo(position2) >= 0 ? position1 : position2; }

    void AssertGeneration() const { if (text_container_) assert(generation_ == text_container_->Generation()); }

    ITextContainer* TextContainer() const { return text_container_; }
    DependencyObject* Parent() const { return text_container_->GetParent(*this); }
    bool IsNull() const { return text_container_ == nullptr; }
    std::shared_ptr<void> Handle0() const { return handle0_; }
    int Handle1() const { return handle1_; }

    static StaticTextPointer Null;

private:
    ITextContainer* text_container_ = nullptr;
    std::uint32_t generation_ = 0;
    std::shared_ptr<void> handle0_;
    int handle1_ = 0;
};

inline StaticTextPointer StaticTextPointer::Null{nullptr, nullptr, 0};

} // namespace vaml
