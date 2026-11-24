#pragma once
// S1501-A — `GeneratorPosition`, translated 1:1 from
// E:\GitRepos\wpf\src\Microsoft.DotNet.Wpf\src\PresentationFramework\System\
// Windows\Controls\Primitives\IItemContainerGenerator.cs (the struct lives in
// the same file as the interface, so it is the same WPF source file; the pair
// pairing rule keeps it one-to-one instead of inventing a separate header).
//
// WPF (IItemContainerGenerator.cs):
//   [StructLayout(LayoutKind.Sequential)]
//   public struct GeneratorPosition
//   {
//       private int _index;
//       private int _offset;
//       public GeneratorPosition(int index, int offset) { ... }
//       public int Index   { get { return _index; } }
//       public int Offset  { get { return _offset; } }
//       public override int GetHashCode() { return _index + 29 * _offset; }
//       public override string ToString() { return "GeneratorPosition (" + _index + "," + _offset + ")"; }
//       public override bool Equals(object o) { return o is GeneratorPosition && Equals((GeneratorPosition)o); }
//       public bool Equals(GeneratorPosition other) { return _index == other._index && _offset == other._offset; }
//       public static bool operator ==(GeneratorPosition gp1, GeneratorPosition gp2) { return gp1.Equals(gp2); }
//       public static bool operator !=(GeneratorPosition gp1, GeneratorPosition gp2) { return !gp1.Equals(gp2); }
//   }
//
// SOURCE COUNT: 2 fields (_index, _offset) + 9 members (ctor, Index, Offset,
// GetHashCode, ToString, Equals(object), Equals(GeneratorPosition), operator==,
// operator!=) = 11 rows. No member is added, dropped, renamed or reordered.
//
// INDEX SENTINEL: `Index == -1` is the fictitious-element marker
// (`GeneratorPositionFromIndex` returns `(-1, itemIndex + 1)` for an unrealized
// item). The field is therefore SIGNED — an unsigned translation would silently
// change the contract.

#include "vaml/core/export.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace vaml {

struct VAML_CORE_EXPORT GeneratorPosition
{
    // --- the 2 source fields (layout-sequential, index then offset) --------
    std::int32_t index_  = 0;
    std::int32_t offset_ = 0;

    // --- ctor (IItemContainerGenerator.cs GeneratorPosition(int,int)) -----
    constexpr GeneratorPosition(std::int32_t index, std::int32_t offset) noexcept
        : index_(index), offset_(offset)
    {
    }

    // --- Index / Offset ---------------------------------------------------
    [[nodiscard]] constexpr std::int32_t index() const noexcept { return index_; }
    [[nodiscard]] constexpr std::int32_t offset() const noexcept { return offset_; }

    // --- GetHashCode: `_index + 29 * _offset` ----------------------------
    [[nodiscard]] std::size_t get_hash_code() const noexcept;

    // --- ToString: `"GeneratorPosition (i,o)"` ---------------------------
    [[nodiscard]] std::string to_string() const;

    // --- Equals(object) / Equals(GeneratorPosition) ----------------------
    [[nodiscard]] bool equals(const GeneratorPosition& other) const noexcept;

    // --- operator== / operator!= -----------------------------------------
    [[nodiscard]] friend constexpr bool operator==(const GeneratorPosition& lhs,
                                                   const GeneratorPosition& rhs) noexcept
    {
        return lhs.index_ == rhs.index_ && lhs.offset_ == rhs.offset_;
    }
    [[nodiscard]] friend constexpr bool operator!=(const GeneratorPosition& lhs,
                                                   const GeneratorPosition& rhs) noexcept
    {
        return !(lhs == rhs);
    }
};

} // namespace vaml
