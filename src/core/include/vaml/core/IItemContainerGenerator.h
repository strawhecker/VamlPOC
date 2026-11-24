#pragma once
// S1501-A — translated 1:1 from ONE WPF source file:
//   E:\GitRepos\wpf\src\Microsoft.DotNet.Wpf\src\PresentationFramework\System\
//   Windows\Controls\Primitives\IItemContainerGenerator.cs
//
// That file declares FOUR types, and this pair carries exactly those four, in
// the source's own declaration order (the 1-WPF-*.cs : 1-C++-pair rule is
// satisfied by keeping them together rather than splitting them across
// invented headers):
//   1. public enum GeneratorDirection              { Forward, Backward }
//   2. public enum GeneratorStatus                 { NotStarted, GeneratingContainers, ContainersGenerated, Error }
//   3. public struct GeneratorPosition             (2 fields + 9 members)
//   4. public interface IItemContainerGenerator    (10 members)
//   (IRecyclingItemContainerGenerator is its OWN *.cs file and therefore its
//    own pair: vaml/core/IRecyclingItemContainerGenerator.h)
//
// ORDINALS ARE SOURCE-EXACT. WPF declares these with implicit ordinals, so the
// declaration order IS the ordinal assignment and is reproduced verbatim:
//   GeneratorDirection.Forward = 0, .Backward = 1
//   GeneratorStatus.NotStarted = 0, .GeneratingContainers = 1,
//                  .ContainersGenerated = 2, .Error = 3
//
// GeneratorPosition.Index == -1 is the FICTITIOUS-ELEMENT sentinel
// (GeneratorPositionFromIndex returns (-1, itemIndex + 1) for an unrealized
// item); the fields are signed for exactly that reason.
//
// STRIPPED (threading rule): none — no dispatcher/async machinery in this file.
// GC PLUMBING: none in this file.
//
// OBSERVABLE CONTRACT PRESERVED: a container returned by GenerateNext is a
// UIElement owned by the generator until Remove/RemoveAll; StartAt positions a
// generation cursor; the two StartAt overloads differ ONLY by
// allowStartAtRealizedItem; PrepareItemContainer applies the item to an
// already-realized container.

#include "vaml/core/export.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace vaml {

class Panel;
class UIElement;
class Value;

// ---------------------------------------------------------------------------
// 1. GeneratorDirection (IItemContainerGenerator.cs)
// ---------------------------------------------------------------------------
enum class GeneratorDirection : std::uint8_t
{
    Forward  = 0,
    Backward = 1,
};

// ---------------------------------------------------------------------------
// 2. GeneratorStatus (IItemContainerGenerator.cs)
// ---------------------------------------------------------------------------
enum class GeneratorStatus : std::uint8_t
{
    NotStarted           = 0,
    GeneratingContainers = 1,
    ContainersGenerated  = 2,
    Error                = 3,
};

// ---------------------------------------------------------------------------
// 3. GeneratorPosition (IItemContainerGenerator.cs) — 2 fields + 9 members
// ---------------------------------------------------------------------------
struct VAML_CORE_EXPORT GeneratorPosition
{
    // --- the 2 source fields, layout-sequential (index, then offset) -------
    std::int32_t index_  = 0;
    std::int32_t offset_ = 0;

    // --- GeneratorPosition(int index, int offset) -------------------------
    constexpr GeneratorPosition(std::int32_t index, std::int32_t offset) noexcept
        : index_(index), offset_(offset)
    {
    }

    // --- public int Index   { get; } --------------------------------------
    [[nodiscard]] constexpr std::int32_t index() const noexcept { return index_; }

    // --- public int Offset  { get; } --------------------------------------
    [[nodiscard]] constexpr std::int32_t offset() const noexcept { return offset_; }

    // --- public override int GetHashCode() => _index + 29 * _offset -------
    [[nodiscard]] std::size_t get_hash_code() const noexcept;

    // --- public override string ToString() => "GeneratorPosition (i,o)" ---
    [[nodiscard]] std::string to_string() const;

    // --- public bool Equals(GeneratorPosition other) ----------------------
    [[nodiscard]] constexpr bool equals(const GeneratorPosition& other) const noexcept
    {
        return index_ == other.index_ && offset_ == other.offset_;
    }

    // --- public static bool operator == / operator != ---------------------
    [[nodiscard]] friend constexpr bool operator==(const GeneratorPosition& lhs,
                                                   const GeneratorPosition& rhs) noexcept
    {
        return lhs.equals(rhs);
    }
    [[nodiscard]] friend constexpr bool operator!=(const GeneratorPosition& lhs,
                                                   const GeneratorPosition& rhs) noexcept
    {
        return !lhs.equals(rhs);
    }
};

// ---------------------------------------------------------------------------
// 4. IItemContainerGenerator — the 10 source members, in source order
// ---------------------------------------------------------------------------
class VAML_CORE_EXPORT IItemContainerGenerator
{
public:
    virtual ~IItemContainerGenerator() = default;

    // (1) IItemContainerGenerator GetItemContainerGeneratorForPanel(Panel panel);
    [[nodiscard]] virtual IItemContainerGenerator*
    get_item_container_generator_for_panel(Panel& panel) = 0;

    // (2) void StartAt(GeneratorPosition position, GeneratorDirection direction);
    virtual void start_at(GeneratorPosition position, GeneratorDirection direction) = 0;

    // (3) void StartAt(GeneratorPosition position, GeneratorDirection direction,
    //                  bool allowStartAtRealizedItem);
    virtual void start_at(GeneratorPosition position,
                          GeneratorDirection direction,
                          bool allow_start_at_realized_item) = 0;

    // (4) DependencyObject GenerateNext(out bool isNewlyRealized);
    [[nodiscard]] virtual UIElement* generate_next(bool& is_newly_realized) = 0;

    // (5) DependencyObject GenerateNext(out bool isNewlyRealized,
    //                                   out GeneratorPosition usedGeneratorPosition);
    [[nodiscard]] virtual UIElement* generate_next(bool& is_newly_realized,
                                                   GeneratorPosition& used_generator_position) = 0;

    // (6) void PrepareItemContainer(DependencyObject container, object item);
    virtual void prepare_item_container(UIElement& container, const Value& item) = 0;

    // (7) void RemoveAll();
    virtual void remove_all() = 0;

    // (8) void Remove(GeneratorPosition position, int count);
    virtual void remove(GeneratorPosition position, std::int32_t count) = 0;

    // (9) GeneratorPosition GeneratorPositionFromIndex(int itemIndex);
    [[nodiscard]] virtual GeneratorPosition
    generator_position_from_index(std::int32_t item_index) const = 0;

    // (10) int IndexFromGeneratorPosition(GeneratorPosition position);
    [[nodiscard]] virtual std::int32_t
    index_from_generator_position(GeneratorPosition position) const = 0;
};

} // namespace vaml
