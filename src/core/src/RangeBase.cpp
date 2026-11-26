// S1504 (dep:S1503) — the REAL `RangeBase` base implementation
// (WPF Primitives\RangeBase.cs). See RangeBase.h for the full contract.
//
// S1504-A: real class + type-tree edge + base DP registration + canonical
// typed accessors reading the `"RangeBase"` composite pair. The derived
// controls keep their own owner pair until S1504-C re-homes the range axis.

#include "vaml/core/RangeBase.h"
#include "vaml/core/detail/ElementDetail.h"
#include "vaml/core/PropertyId.h"

#include <algorithm>

namespace vaml {

using namespace vaml::detail;

VAML_CORE_EXPORT
RangeBase::RangeBase()
{
    // Register the shared RangeBase DP surface once (guarded/idempotent).
    ensure_rangebase_properties_registered();
}

VAML_CORE_EXPORT
RangeBase::~RangeBase() = default;

VAML_CORE_EXPORT
SetResult RangeBase::set_value(double v)
{
    // Clamp to [Minimum, Maximum] then place (the observable
    // RangeBase.ConstrainToRange invariant; the full coerce pipeline lands at
    // S1504-C).
    const double lo = std::min(minimum(), maximum());
    const double hi = std::max(minimum(), maximum());
    const double clamped = std::clamp(v, lo, hi);
    return Set(::vaml::ids::RangeBase::Value, Value::Double(clamped));
}

VAML_CORE_EXPORT
double RangeBase::value() const
{
    return Get(::vaml::ids::RangeBase::Value).get<double>();
}

VAML_CORE_EXPORT
SetResult RangeBase::set_minimum(double v)
{
    return Set(::vaml::ids::RangeBase::Minimum, Value::Double(v));
}

VAML_CORE_EXPORT
double RangeBase::minimum() const
{
    return Get(::vaml::ids::RangeBase::Minimum).get<double>();
}

VAML_CORE_EXPORT
SetResult RangeBase::set_maximum(double v)
{
    return Set(::vaml::ids::RangeBase::Maximum, Value::Double(v));
}

VAML_CORE_EXPORT
double RangeBase::maximum() const
{
    return Get(::vaml::ids::RangeBase::Maximum).get<double>();
}

VAML_CORE_EXPORT
SetResult RangeBase::set_small_change(double v)
{
    return Set(::vaml::ids::RangeBase::SmallChange, Value::Double(v));
}

VAML_CORE_EXPORT
double RangeBase::small_change() const
{
    return Get(::vaml::ids::RangeBase::SmallChange).get<double>();
}

VAML_CORE_EXPORT
SetResult RangeBase::set_large_change(double v)
{
    return Set(::vaml::ids::RangeBase::LargeChange, Value::Double(v));
}

VAML_CORE_EXPORT
double RangeBase::large_change() const
{
    return Get(::vaml::ids::RangeBase::LargeChange).get<double>();
}

} // namespace vaml
