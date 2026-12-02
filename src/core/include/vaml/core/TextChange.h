#pragma once
// TextChange — 1:1 with PresentationFramework/System/Windows/Controls/TextChange.cs
//   public class TextChange
//     { public int Offset { get; internal set; }
//       public int AddedLength { get; internal set; }
//       public int RemovedLength { get; internal set; } }
// Specifies the changes applied to TextContainer content. The C# `internal set`
// accessors are not representable in C++; the setters are exposed (documented) so
// TextContainerChangedEventArgs (same assembly in WPF) can maintain the aggregate.
// TRACKING: S1505 (text engine) — change-notification types.

#include "vaml/core/export.h"

namespace vaml {

class VAML_CORE_EXPORT TextChange
{
public:
    TextChange() = default;

    /// <summary>0-based character offset for this change.</summary>
    [[nodiscard]] int Offset() const noexcept { return offset_; }
    void SetOffset(int value) noexcept { offset_ = value; }

    /// <summary>Number of characters added.</summary>
    [[nodiscard]] int AddedLength() const noexcept { return addedLength_; }
    void SetAddedLength(int value) noexcept { addedLength_ = value; }

    /// <summary>Number of characters removed.</summary>
    [[nodiscard]] int RemovedLength() const noexcept { return removedLength_; }
    void SetRemovedLength(int value) noexcept { removedLength_ = value; }

private:
    int offset_ = 0;
    int addedLength_ = 0;
    int removedLength_ = 0;
};

} // namespace vaml
