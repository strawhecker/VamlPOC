#pragma once

#include <typeinfo>

// VAML :: core :: Type
// Reflection-light analog of WPF System.Type: a stable, RTTI-backed type-identity
// handle. Required by the text engine (ITextPointer.GetElementType / ParentType and
// DependencyObject type checks) where WPF exposes System.Type.
//
// [MINIMAL REAL] Type — RESOLVED BY S1505. Do NOT extend silently; do NOT backfill.

namespace vaml {

class Type
{
public:
    Type() noexcept : info_(&typeid(void)) {}
    explicit Type(const std::type_info& info) noexcept : info_(&info) {}

    template <class T>
    static Type Of() noexcept
    {
        return Type(typeid(T));
    }

    [[nodiscard]] const std::type_info& info() const noexcept { return *info_; }
    [[nodiscard]] const char* name() const noexcept { return info_->name(); }

    bool operator==(const Type& other) const noexcept { return *info_ == *other.info_; }
    bool operator!=(const Type& other) const noexcept { return !(*this == other); }

private:
    const std::type_info* info_;
};

} // namespace vaml
