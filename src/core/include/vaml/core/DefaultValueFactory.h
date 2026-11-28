#pragma once
// S1580_2 (D4) - WPF DefaultValueFactory.cs + FreezableDefaultValueFactory.cs.
// WPF lets a DependencyProperty's default be produced by a factory (a fresh/mutable
// instance, e.g. a Freezable) instead of a shared constant. VAML keeps the factory in
// a pointer-keyed registry (DependencyProperty singletons are stable addresses) so the
// metadata header layout is untouched; GetDefaultValue dispatches through it first.
#include <memory>
#include <unordered_map>

#include "vaml/core/DependencyProperty.h"
#include "vaml/core/Value.h"

namespace vaml {

// WPF DefaultValueFactory (abstract): CreateDefaultValue(DependencyProperty, owner).
class DefaultValueFactory
{
public:
    virtual ~DefaultValueFactory() = default;
    [[nodiscard]] virtual Value CreateDefaultValue(const DependencyProperty& dp) = 0;
};

// WPF FreezableDefaultValueFactory: returns a per-call copy of a prototype value.
class FreezableDefaultValueFactory final : public DefaultValueFactory
{
public:
    explicit FreezableDefaultValueFactory(Value prototype) noexcept
        : prototype_(std::move(prototype)) {}
    [[nodiscard]] Value CreateDefaultValue(const DependencyProperty& /*dp*/) override
    {
        return prototype_;
    }

private:
    Value prototype_;
};

[[nodiscard]] inline std::unordered_map<const DependencyProperty*,
                                        std::unique_ptr<DefaultValueFactory>>&
default_value_factories() noexcept
{
    static std::unordered_map<const DependencyProperty*,
                              std::unique_ptr<DefaultValueFactory>>
        table;
    return table;
}

inline void RegisterDefaultValueFactory(const DependencyProperty& dp,
                                        std::unique_ptr<DefaultValueFactory> factory)
{
    default_value_factories()[&dp] = std::move(factory);
}

inline void ClearDefaultValueFactories() { default_value_factories().clear(); }

// The get_default_value seam (WPF DependencyProperty.GetDefaultValue): a registered
// factory wins; otherwise the property's stored metadata default (its cache).
[[nodiscard]] inline Value GetDefaultValue(const DependencyProperty& dp)
{
    auto& table = default_value_factories();
    auto it = table.find(&dp);
    if (it != table.end()) {
        return it->second->CreateDefaultValue(dp);
    }
    return dp.metadata().defaultValue();
}

[[nodiscard]] inline Value GetDefaultValue(const PropertyMetadata& md) { return md.defaultValue(); }
[[nodiscard]] inline Value GetDefaultValue(const DependencyProperty* dp)
{
    return dp != nullptr ? dp->metadata().defaultValue() : Value::Null();
}

} // namespace vaml
