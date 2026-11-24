#pragma once
// S1501 (dep:S1500) — the VirtualizingPanel policy VALUE types, translated from
// their own WPF files (one WPF *.cs file = one C++ declaration group; the four
// are tiny value types, grouped here with per-type source citations).
//
// ORDINALS ARE SOURCE-EXACT AND ARE NOT THE "NATURAL" ORDER — a lazy
// translation gets these wrong in both directions:
//
//   VirtualizationMode.cs:10-21
//     enum VirtualizationMode { Standard = 0, Recycling = 1 }
//
//   ScrollUnit.cs:10-16
//     enum ScrollUnit { Pixel = 0, Item = 1 }
//     and VirtualizingPanel.ScrollUnitProperty's DEFAULT is Item (== 1),
//     i.e. the DEFAULT is NOT the first declared member (VirtualizingPanel.cs:
//     151-154).
//
//   VirtualizationCacheLengthUnit.cs (declared inside VirtualizationCacheLength.cs
//     :22-34)
//     enum VirtualizationCacheLengthUnit { Pixel = 0, Item = 1, Page = 2 }
//     and VirtualizingPanel.CacheLengthUnitProperty's DEFAULT is Page (== 2)
//     (VirtualizingPanel.cs:219-222). Page-first or alphabetical ordering is a
//     divergence.
//
//   VirtualizationCacheLength.cs — a struct of (CacheBeforeViewport,
//     CacheAfterViewport) doubles with a Unit-independent value semantic.

#include <cstdint>

namespace vaml {

// VirtualizationMode.cs:10-21.
enum class VirtualizationMode : std::uint8_t
{
    Standard  = 0,
    Recycling = 1,
};

// ScrollUnit.cs:10-16.
enum class ScrollUnit : std::uint8_t
{
    Pixel = 0,
    Item  = 1,
};

// VirtualizationCacheLength.cs:22-34.
enum class VirtualizationCacheLengthUnit : std::uint8_t
{
    Pixel = 0,
    Item  = 1,
    Page  = 2,
};

// VirtualizationCacheLength.cs:40-205 — the two coalesced-double fields
// (CacheBeforeViewport / CacheAfterViewport). VAML stores the pair by value; the
// unit is carried by the SEPARATE CacheLengthUnit attached property, exactly as
// WPF (VirtualizingPanel.cs:184-187 owns length, :219-222 owns unit).
class VirtualizationCacheLength
{
public:
    constexpr VirtualizationCacheLength() noexcept = default;
    constexpr explicit VirtualizationCacheLength(double uniformLength) noexcept
        : before_(uniformLength), after_(uniformLength) {}
    constexpr VirtualizationCacheLength(double before, double after) noexcept
        : before_(before), after_(after) {}

    [[nodiscard]] constexpr double cache_before_viewport() const noexcept { return before_; }
    [[nodiscard]] constexpr double cache_after_viewport() const noexcept { return after_; }

private:
    double before_ = 0.0;
    double after_  = 0.0;
};

} // namespace vaml
