// S1504 (dep:S1503) — Segment `Element.h` RANGE family.
//
// Proves the range family now derives the REAL WPF base chain (source-cited):
//   Slider      : RangeBase : Control : FrameworkElement  (Slider.cs:31)
//   ProgressBar : RangeBase : Control : FrameworkElement  (ProgressBar.cs:29)
//   ScrollBar   : RangeBase : Control : FrameworkElement  (ScrollBar.cs:46)
// so `dynamic_cast` walks each chain 1:1 with the WPF source, and the
// `"RangeBase"` DP owner-string names a REAL class (no phantom). Also proves
// the WPF-faithful RangeBase DP defaults (Value 0.0, Minimum 0.0, Maximum 1.0,
// SmallChange 0.1, LargeChange 1.0 — RangeBase.cs) and the canonical typed
// accessors round-trip through the ("...", "RangeBase") composite pair.
//
// S1504-A increment: the range axis still lives under the per-control owners
// until S1504-C re-homes it; this base + its registration + type-tree edge is
// the spine proven here.
#include "doctest/doctest.h"

#include "vaml/core/Slider.h"
#include "vaml/core/ProgressBar.h"
#include "vaml/core/ScrollBar.h"
#include "vaml/core/RangeBase.h"
#include "vaml/core/Control.h"
#include "vaml/core/FrameworkElement.h"
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/DependencyObject.h"

#include <cmath>
#include <limits>

using namespace vaml;

TEST_CASE("S1504: Slider derives RangeBase : Control : FrameworkElement")
{
    Slider s;
    CHECK(dynamic_cast<RangeBase*>(&s) != nullptr);
    CHECK(dynamic_cast<Control*>(&s) != nullptr);
    CHECK(dynamic_cast<FrameworkElement*>(&s) != nullptr);
}

TEST_CASE("S1504: ProgressBar derives RangeBase : Control : FrameworkElement")
{
    ProgressBar p;
    CHECK(dynamic_cast<RangeBase*>(&p) != nullptr);
    CHECK(dynamic_cast<Control*>(&p) != nullptr);
    CHECK(dynamic_cast<FrameworkElement*>(&p) != nullptr);
}

TEST_CASE("S1504: ScrollBar derives RangeBase : Control : FrameworkElement")
{
    ScrollBar sb;
    CHECK(dynamic_cast<RangeBase*>(&sb) != nullptr);
    CHECK(dynamic_cast<Control*>(&sb) != nullptr);
    CHECK(dynamic_cast<FrameworkElement*>(&sb) != nullptr);
}

TEST_CASE("S1504: the 'RangeBase' owner names a REAL class — the 5 range DPs register under it")
{
    // Constructing a range control arms detail::ensure_rangebase_properties_registered().
    Slider s;
    CHECK(DependencyProperty::TryGet("Value", "RangeBase") != nullptr);
    CHECK(DependencyProperty::TryGet("Minimum", "RangeBase") != nullptr);
    CHECK(DependencyProperty::TryGet("Maximum", "RangeBase") != nullptr);
    CHECK(DependencyProperty::TryGet("SmallChange", "RangeBase") != nullptr);
    CHECK(DependencyProperty::TryGet("LargeChange", "RangeBase") != nullptr);
}

TEST_CASE("S1504: WPF-faithful RangeBase DP defaults (Value 0, Minimum 0, Maximum 1.0, Small 0.1, Large 1.0)")
{
    Slider s; // arms registration
    const DependencyProperty* value = DependencyProperty::TryGet("Value", "RangeBase");
    const DependencyProperty* min = DependencyProperty::TryGet("Minimum", "RangeBase");
    const DependencyProperty* max = DependencyProperty::TryGet("Maximum", "RangeBase");
    const DependencyProperty* small = DependencyProperty::TryGet("SmallChange", "RangeBase");
    const DependencyProperty* large = DependencyProperty::TryGet("LargeChange", "RangeBase");
    REQUIRE(value != nullptr);
    REQUIRE(min != nullptr);
    REQUIRE(max != nullptr);
    REQUIRE(small != nullptr);
    REQUIRE(large != nullptr);
    CHECK(value->metadata().defaultValue().get<double>() == doctest::Approx(0.0));
    CHECK(min->metadata().defaultValue().get<double>() == doctest::Approx(0.0));
    // RangeBase base default Maximum is 1.0 (NOT the per-control 100;
    // ProgressBar overrides to 100 at S1504-C, Slider to 10, ScrollBar inherits).
    CHECK(max->metadata().defaultValue().get<double>() == doctest::Approx(1.0));
    CHECK(small->metadata().defaultValue().get<double>() == doctest::Approx(0.1));
    CHECK(large->metadata().defaultValue().get<double>() == doctest::Approx(1.0));
}

TEST_CASE("S1504: RangeBase typed accessors round-trip through the ('...','RangeBase') pair")
{
    Slider s;
    RangeBase* rb = &s;

    // Slider carries the shared RangeBase owner with its WPF per-type Maximum
    // override (Slider.cs:56 — 10.0); Minimum keeps the RangeBase default 0.0.
    CHECK(rb->minimum() == doctest::Approx(0.0));
    CHECK(rb->maximum() == doctest::Approx(10.0));

    // Place a value across the range: the accessor clamps to [Min,Max].
    (void)rb->set_maximum(10.0);
    CHECK(rb->maximum() == doctest::Approx(10.0));
    (void)rb->set_value(42.0);
    CHECK(rb->value() == doctest::Approx(10.0)); // clamped to Maximum
    (void)rb->set_value(-5.0);
    CHECK(rb->value() == doctest::Approx(0.0)); // clamped to Minimum

    (void)rb->set_small_change(0.5);
    CHECK(rb->small_change() == doctest::Approx(0.5));
    (void)rb->set_large_change(2.5);
    CHECK(rb->large_change() == doctest::Approx(2.5));
}

// ---------------------------------------------------------------------------
// S1504-B — object-aware coerce/validate/changed seam + CoerceValue re-coercion
// (WPF RangeBase.CoerceMaximum / ConstrainToRange / IsValidDoubleValue /
// IsValidChange / OnMinimumChanged / OnMaximumChanged). All on the base pair.
// ---------------------------------------------------------------------------

TEST_CASE("S1504-B: Minimum/Maximum re-coerce (WPF CoerceMaximum + ConstrainToRange)")
{
    Slider s;
    RangeBase* rb = &s;

    (void)rb->set_maximum(10.0);   // max=10 (> default min 0)
    (void)rb->set_value(3.0);
    CHECK(rb->value() == doctest::Approx(3.0));

    // Raising Minimum re-clamps Value into the new [Min,Max] (ConstrainToRange).
    (void)rb->set_minimum(5.0);
    CHECK(rb->minimum() == doctest::Approx(5.0));
    CHECK(rb->maximum() == doctest::Approx(10.0)); // 10 stays >= 5
    CHECK(rb->value() == doctest::Approx(5.0));    // 3 clamped up to Min 5

    // Raising Minimum ABOVE Maximum re-coerces Maximum up to Minimum
    // (CoerceMaximum), then Value into [20,20].
    (void)rb->set_minimum(20.0);
    CHECK(rb->maximum() == doctest::Approx(20.0));
    CHECK(rb->value() == doctest::Approx(20.0));
}

TEST_CASE("S1504-B: lowering Maximum re-coerces Value (OnMaximumChanged -> CoerceValue)")
{
    Slider s;
    RangeBase* rb = &s;

    (void)rb->set_maximum(100.0);
    (void)rb->set_value(80.0);
    CHECK(rb->value() == doctest::Approx(80.0));

    (void)rb->set_maximum(50.0);
    CHECK(rb->maximum() == doctest::Approx(50.0));
    CHECK(rb->value() == doctest::Approx(50.0)); // 80 clamped down to new Maximum
}

TEST_CASE("S1504-B: DependencyObject::CoerceValue is callable + idempotent")
{
    Slider s;
    RangeBase* rb = &s;
    (void)rb->set_maximum(10.0);
    (void)rb->set_value(10.0);
    // Direct re-coercion against the current effective value is a no-op (already
    // in range) and never throws.
    CHECK_NOTHROW(rb->CoerceValue(PropertyId::of("Value", "RangeBase")));
    CHECK(rb->value() == doctest::Approx(10.0));
}

TEST_CASE("S1504-B: IsValidDoubleValue / IsValidChange reject non-finite and negative")
{
    Slider s;
    RangeBase* rb = &s;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();

    CHECK_THROWS_AS((void)rb->set_value(nan), InvalidPropertyValueException);
    CHECK_THROWS_AS((void)rb->set_minimum(inf), InvalidPropertyValueException);
    CHECK_THROWS_AS((void)rb->set_maximum(-inf), InvalidPropertyValueException);
    // IsValidChange rejects a negative SmallChange / LargeChange.
    CHECK_THROWS_AS((void)rb->set_small_change(-1.0), InvalidPropertyValueException);
    CHECK_THROWS_AS((void)rb->set_large_change(-2.0), InvalidPropertyValueException);
    // Zero is a legal (non-negative) change increment.
    CHECK_NOTHROW((void)rb->set_small_change(0.0));
}
