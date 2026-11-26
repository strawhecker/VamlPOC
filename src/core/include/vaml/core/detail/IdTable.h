#pragma once
// S1574 (dep:S1573_1) — vaml::detail::IdTable<T>: the NUMERIC-ID-keyed
// associative store that replaces the (name, owner) content-keyed probe on the
// GLOBAL dependency-property table (`DependencyProperty::GlobalTable`).
//
// WHY: after the D2 rewire a property's identity IS a `PropertyId` (one
// assigned u32). Resolving the global descriptor by its numeric id turns the
// hot read path (`DependencyObject::resolve_global` -> effective-value
// resolution -> every `Get`) into a sorted-vector binary search over uint32s —
// no `string_view`, no content fold, no probe walk, no transient key material.
//
// CONTRACT
//   - insert(id, T value): appends; returns a pointer to the STABLE stored value
//     (a `std::unique_ptr` node, so the address survives vector growth), or
//     nullptr when `id` is already present (the existing entry is unchanged —
//     the caller's duplicate signal).
//   - find(id): the stored value for `id`, or nullptr. noexcept.
//   - The row vector is kept SORTED BY ID at insert time (binary insertion), so
//     `find` is a lower-bound over the ids and the ordering is an invariant a
//     test asserts, not an incidental property.
//
// COST NOTE (honest): insertion is O(n) on the vector (one move of the row
// indices). Insertion happens ONLY at registration — cold, once per property per
// process — while every read is O(log n). That is the intended asymmetry: the
// table is the cold definitional authority, the per-object store is the hot one.
//
// S143/S146 lineage: like `NameTable`, the table OWNS its stable nodes and never
// moves a stored value. It is NOT thread-safe — the single-threaded registration
// contract is unchanged and NO lock is added (ADR-018).

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "vaml/core/PropertyId.h"

namespace vaml::detail {

template <class T>
class IdTable
{
public:
    IdTable() = default;
    ~IdTable() = default;
    IdTable(const IdTable&) = delete;
    IdTable& operator=(const IdTable&) = delete;
    IdTable(IdTable&&) noexcept = default;
    IdTable& operator=(IdTable&&) noexcept = default;

    // Appends `id -> value`. Returns the STABLE address of the stored value, or
    // nullptr when `id` is already present (the existing entry is left
    // unchanged — the dedupe signal).
    T* insert(PropertyId id, T value)
    {
        if (find(id) != nullptr)
        {
            return nullptr;
        }
        const std::uint32_t raw = id.raw();
        auto node = std::make_unique<Node>(raw, std::move(value));
        T* stored = &node->value;
        rows_.push_back(std::move(node));
        // keep rows_ sorted by id (binary insertion; cold path only)
        std::size_t lo = 0;
        std::size_t hi = rows_.size() - 1;
        while (lo < hi)
        {
            const std::size_t mid = lo + (hi - lo) / 2;
            if (rows_[mid]->id < raw)
            {
                lo = mid + 1;
            }
            else
            {
                hi = mid;
            }
        }
        if (lo != rows_.size() - 1)
        {
            auto moved = std::move(rows_.back());
            rows_.pop_back();
            rows_.insert(rows_.begin() + static_cast<std::ptrdiff_t>(lo), std::move(moved));
        }
        return stored;
    }

    [[nodiscard]] T* find(PropertyId id) noexcept
    {
        const Node* node = lower_bound(id.raw());
        return (node != nullptr) ? const_cast<T*>(&node->value) : nullptr;
    }

    [[nodiscard]] const T* find(PropertyId id) const noexcept
    {
        const Node* node = lower_bound(id.raw());
        return (node != nullptr) ? &node->value : nullptr;
    }

    [[nodiscard]] std::size_t size() const noexcept { return rows_.size(); }
    [[nodiscard]] bool empty() const noexcept { return rows_.empty(); }

    // The stored ids in ascending order (an invariant probe for the tests).
    [[nodiscard]] std::vector<std::uint32_t> ids() const
    {
        std::vector<std::uint32_t> out;
        out.reserve(rows_.size());
        for (const auto& node : rows_)
        {
            out.push_back(node->id);
        }
        return out;
    }

private:
    struct Node
    {
        std::uint32_t id;
        T             value;

        Node(std::uint32_t i, T v) : id(i), value(std::move(v)) {}
    };

    [[nodiscard]] const Node* lower_bound(std::uint32_t raw) const noexcept
    {
        std::size_t lo = 0;
        std::size_t hi = rows_.size();
        while (lo < hi)
        {
            const std::size_t mid = lo + (hi - lo) / 2;
            if (rows_[mid]->id < raw)
            {
                lo = mid + 1;
            }
            else
            {
                hi = mid;
            }
        }
        if (lo < rows_.size() && rows_[lo]->id == raw)
        {
            return rows_[lo].get();
        }
        return nullptr;
    }

    std::vector<std::unique_ptr<Node>> rows_; // sorted by id
};

} // namespace vaml::detail
