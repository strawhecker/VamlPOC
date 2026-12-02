#pragma once

#include <cstddef>
#include <utility>
#include <vector>

#include "vaml/core/DependencyProperty.h"
#include "vaml/core/Value.h"

// VAML :: core :: LocalValueEnumerator / LocalValueEntry
// 1:1 mirror of WPF System.Windows.LocalValueEnumerator / LocalValueEntry.
//   LocalValueEntry { DependencyProperty Property; object Value; }
//     -> { const DependencyProperty* property; ::vaml::Value value; }
//   LocalValueEnumerator: MoveNext / Current / Reset over the local-value set of a
//   logical parent (returned by ITextPointer.GetLocalValueEnumerator).
//
// [MINIMAL REAL] LocalValueEnumerator — RESOLVED BY S1505. Do NOT extend silently.

namespace vaml {

struct LocalValueEntry
{
    const DependencyProperty* property = nullptr;
    Value value;
};

class LocalValueEnumerator
{
public:
    LocalValueEnumerator() = default;
    explicit LocalValueEnumerator(std::vector<LocalValueEntry> entries)
        : entries_(std::move(entries)) {}

    [[nodiscard]] bool MoveNext() noexcept
    {
        if (index_ + 1 >= entries_.size())
        {
            index_ = entries_.size();
            return false;
        }
        ++index_;
        return true;
    }

    [[nodiscard]] LocalValueEntry Current() const { return entries_[index_]; }

    void Reset() noexcept { index_ = static_cast<std::size_t>(-1); }

    [[nodiscard]] std::size_t Count() const noexcept { return entries_.size(); }

private:
    std::vector<LocalValueEntry> entries_;
    std::size_t index_ = static_cast<std::size_t>(-1);
};

} // namespace vaml
