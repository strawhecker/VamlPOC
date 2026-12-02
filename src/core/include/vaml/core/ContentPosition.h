#pragma once
// ContentPosition — 1:1 with PresentationFramework/System/Windows/Documents/ContentPosition.cs
// Base type of TextPointer; identifies a position as (TextPointer, offset, direction).

#include "vaml/core/FlowDirection.h"
#include "vaml/core/export.h"

namespace vaml {

class TextPointer;

class VAML_CORE_EXPORT ContentPosition
{
public:
    ContentPosition() = default;

    ContentPosition(TextPointer* basePosition, int offset, FlowDirection direction);

    [[nodiscard]] int Offset() const noexcept { return offset_; }
    [[nodiscard]] FlowDirection Direction() const noexcept { return direction_; }

    [[nodiscard]] int GetOffsetToPosition(const ContentPosition& position) const;
    [[nodiscard]] int CompareTo(const ContentPosition& position) const;
    [[nodiscard]] bool Equals(const ContentPosition& other) const;

    static ContentPosition FromForwardDirectionPosition(TextPointer* position);
    static ContentPosition FromBackwardDirectionPosition(TextPointer* position);

protected:
    void SetBasePosition(TextPointer* basePosition, int offset, FlowDirection direction);
    [[nodiscard]] TextPointer* GetBasePosition() const noexcept { return basePosition_; }

private:
    TextPointer* basePosition_ = nullptr;
    int offset_ = 0;
    FlowDirection direction_ = FlowDirection::LeftToRight;
};

} // namespace vaml
