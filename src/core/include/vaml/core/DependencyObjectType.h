#pragma once

// S1580_2 (D3/D4) — DependencyObjectType: WPF DependencyObjectType.cs ground truth
// (Id / Name / BaseType / IsAssignableFrom). VAML derives the ENTIRE type model from
// the generated owner graph — `parent_of(OwnerID)` (numeric base chain) and the cold
// `owner_name_of` projection (PropertyId.h). No second authority, no stored name table,
// no parallel type registry. A DependencyObjectType is a thin handle over an OwnerID.
//
// Consumed as:  DependencyObjectType::FromId(dp->owner_type_id())
//               .IsSubclassOf(DependencyObjectType::FromId(OwnerIDS::FrameworkElement))

#include <cstdint>
#include <string_view>

#include "vaml/core/PropertyId.h"  // OwnerID, parent_of(OwnerID), owner_name_of, PARENT_OF_ROOT

namespace vaml
{

class DependencyObjectType
{
public:
    // The owner-graph root (WPF: the DependencyObject base). parent_of(root) == root.
    constexpr DependencyObjectType() noexcept : id_(OwnerID{ PARENT_OF_ROOT }) {}

    [[nodiscard]] static constexpr DependencyObjectType FromId(OwnerID id) noexcept
    {
        return DependencyObjectType(id);
    }

    [[nodiscard]] constexpr OwnerID id() const noexcept { return id_; }

    // WPF DependencyObjectType.Name — the owner's canonical name (projection, no copy).
    [[nodiscard]] std::string_view Name() const noexcept { return owner_name_of(id_); }

    // WPF DependencyObjectType.BaseType — the declaring owner's base in the owner graph.
    [[nodiscard]] constexpr DependencyObjectType BaseType() const noexcept
    {
        return DependencyObjectType(parent_of(id_));
    }

    [[nodiscard]] constexpr bool operator==(const DependencyObjectType& o) const noexcept
    {
        return id_ == o.id_;
    }
    [[nodiscard]] constexpr bool operator!=(const DependencyObjectType& o) const noexcept
    {
        return id_ != o.id_;
    }

    // WPF DependencyObjectType.IsAssignableFrom: true when `other` is this type or a
    // subclass of it (walk the numeric owner base chain to the root).
    [[nodiscard]] constexpr bool IsAssignableFrom(DependencyObjectType other) const noexcept
    {
        for (int guard = 0; guard < 256; ++guard)
        {
            if (other.id_ == id_)
            {
                return true;
            }
            const OwnerID up = parent_of(other.id_);
            if (up == other.id_)  // root reached (parent_of(root) == root)
            {
                return false;
            }
            other.id_ = up;
        }
        return false;
    }

    // WPF DependencyObjectType.IsSubclassOf — strict derived-from (excludes self).
    [[nodiscard]] constexpr bool IsSubclassOf(DependencyObjectType other) const noexcept
    {
        return id_ != other.id_ && other.IsAssignableFrom(*this);
    }

private:
    constexpr explicit DependencyObjectType(OwnerID id) noexcept : id_(id) {}

    OwnerID id_;
};

}  // namespace vaml
