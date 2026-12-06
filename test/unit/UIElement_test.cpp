// S120 — UIElement base (dep:S097): visibility, opacity, transform owner
// slot, layout slot.
//
// Proves the four concern areas end-to-end against live UIElements:
//   1. Visibility — real DP, default Visible, NOT inherited; typed accessors
//      round-trip all three states; the standard Set/Get(PropertyId) path
//      works; a wrong-tag write throws ValueTypeMismatch.
//   2. Opacity — real DP, default 1.0, NOT inherited, accepts ANY double
//      (no [0,1] ValidateFunc — WPF contract, S822 dep:S821): 1.5 / -2 / NaN
//      all resolve; the S810_1 throw-on-invalid does NOT apply. opacity()
//      reads ONLY its own local — it does NOT cascade to a child (no DP
//      inheritance); the subtREE alpha is the S208 encoder's ancestor-chain
//      PRODUCT. The parent's synchronous metadata PropChanged fires on the
//      real change (S811 — WPF PropertyChangedCallback, not a fabricated
//      descendant-push postbox). NOT gated on any Inherits flag.
//   3. Transform owner slot — sentinel-only (verified by the searchable
//      sentinel comment in UIElement.h, resolved by S208); no fabricated
//      member/type now.
//   4. Layout slot — sentinel-only (verified by the searchable sentinel
//      comment in UIElement.h, resolved by S122).
//
// Also proves UIElement derives DependencyObject (dynamic_cast) and that BOTH
// Visibility AND Opacity are NOT inherited (each element's own effective
// value; Opacity's subtREE alpha is the S208 encoder ancestor product, not a
// DP cascade).
//
// Uses the Shouldly-for-doctest vocabulary (S036_5 standing convention).

// doctest's main comes from smoke_test.cpp.
#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "vaml/core/DependencyObject.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/UIElement.h"
#include "vaml/core/Value.h"
#include "vaml/core/VectorDrawing.h"   // S1591: RectangleGeometry (Clip DP payload)

#include <cmath>
#include <type_traits>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using vaml::DependencyObject;
using vaml::PropertyId;
using vaml::SetResult;
using vaml::InvalidPropertyValueException;
using vaml::UIElement;
using vaml::Value;
using vaml::ValueTypeMismatch;
using vaml::Visibility;
using vaml::test::ShouldThrow;

namespace {
} // namespace

TEST_CASE("S120: UIElement derives DependencyObject and reveals itself at runtime")
{
    UIElement el;
    DependencyObject& base = el;                 // UIElement IS-A DependencyObject (compile-time)
    SHOULD(ShouldlyString(dynamic_cast<UIElement*>(&base) != nullptr).ShouldBe(true));
    SHOULD(ShouldlyString(dynamic_cast<DependencyObject*>(&el) != nullptr).ShouldBe(true));
}

TEST_CASE("S120: Visibility — default Visible; typed round-trip of all three states")
{
    UIElement el;

    // Default effective value is Visible (0) — the DP resolves to its default.
    SHOULD(ShouldlyString(static_cast<std::int32_t>(el.visibility())).ShouldBe(0));

    // Typed round-trip for each state through set_visibility/visibility.
    SHOULD(ShouldlyString(el.set_visibility(Visibility::Hidden)).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(static_cast<std::int32_t>(el.visibility())).ShouldBe(1));

    SHOULD(ShouldlyString(el.set_visibility(Visibility::Collapsed)).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(static_cast<std::int32_t>(el.visibility())).ShouldBe(2));

    SHOULD(ShouldlyString(el.set_visibility(Visibility::Visible)).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(static_cast<std::int32_t>(el.visibility())).ShouldBe(0));
}

TEST_CASE("S120: Visibility — standard Set/Get(PropertyId) path reads the same value")
{
    UIElement el;
    const PropertyId id = ::vaml::ids::UIElement::Visibility; // string literal -> static lifetime

    // The generic Set/Get path and the typed accessor agree.
    SHOULD(ShouldlyString(el.Set(id, Value::Int32(1))).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(el.Get(id).get<std::int32_t>()).ShouldBe(1));
    SHOULD(ShouldlyString(static_cast<std::int32_t>(el.visibility())).ShouldBe(1));
}

TEST_CASE("S821: Visibility — WPF ValidateVisibility boundary gate (0/1/2 resolve, 3/-1 throw, store unchanged)")
{
    UIElement el;
    const PropertyId id = ::vaml::ids::UIElement::Visibility;

    // Start from a non-default state so every in-domain Set below is a REAL
    // change (Set to the already-effective default value returns NO_CHANGE, the
    // no-op optimization — not a boundary signal).
    SHOULD(ShouldlyString(el.Set(id, Value::Int32(2))).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(static_cast<std::int32_t>(el.visibility())).ShouldBe(2));

    // The three in-domain values resolve — Visible(0)/Hidden(1)/Collapsed(2).
    SHOULD(ShouldlyString(el.Set(id, Value::Int32(0))).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(static_cast<std::int32_t>(el.visibility())).ShouldBe(0));
    SHOULD(ShouldlyString(el.Set(id, Value::Int32(1))).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(static_cast<std::int32_t>(el.visibility())).ShouldBe(1));
    SHOULD(ShouldlyString(el.Set(id, Value::Int32(2))).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(static_cast<std::int32_t>(el.visibility())).ShouldBe(2));

    // Out-of-domain values are REJECTED at the boundary (WPF ValidateVisibility,
    // UIElement.cs:2960): the ValidateFunc is false -> InvalidPropertyValueException
    // (S810_1 disposition; WPF ArgumentException(InvalidPropertyValue)), and the
    // store stays UNCHANGED (still Collapsed from the last in-domain Set).
    SHOULD(ShouldThrow<InvalidPropertyValueException>([&] {
        (void)el.Set(id, Value::Int32(3));
    }));
    SHOULD(ShouldThrow<InvalidPropertyValueException>([&] {
        (void)el.Set(id, Value::Int32(-1));
    }));
    SHOULD(ShouldlyString(static_cast<std::int32_t>(el.visibility())).ShouldBe(2));

    // The typed accessor path flows through the same gate: an enum value always
    // maps into 0/1/2, so it keeps resolving; a synthetic out-of-range enum is
    // impossible, but the generic path above already proves the boundary.
    SHOULD(ShouldlyString(el.set_visibility(Visibility::Visible)).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(static_cast<std::int32_t>(el.visibility())).ShouldBe(0));
}

TEST_CASE("S821: Visibility — exception names the property + the offending value")
{
    UIElement el;
    const PropertyId id = ::vaml::ids::UIElement::Visibility;

    // The thrown InvalidPropertyValueException names the offending property
    // (canonical dotted owner.name form) and carries the offending value in its
    // argument (WPF ArgumentException(InvalidPropertyValue) at DO.cs:653).
    std::string rendered;
    SHOULD(ShouldThrow<InvalidPropertyValueException>([&] {
        try {
            (void)el.Set(id, Value::Int32(3));
        } catch (const InvalidPropertyValueException& e) {
            rendered = e.property_name() + "=" + e.value();
            throw;
        }
    }));
    SHOULD(ShouldlyString(rendered).ShouldBe("UIElement.Visibility=3"));
}

TEST_CASE("S824a: alignment DPs — WPF boundary gate (0/1/2/3 resolve; 4/-1 throw; store unchanged)")
{
    UIElement el;
    const PropertyId hId = ::vaml::ids::FrameworkElement::HorizontalAlignment;
    const PropertyId vId = ::vaml::ids::FrameworkElement::VerticalAlignment;

    // Start from a non-default state so every in-domain Set is a REAL change.
    SHOULD(ShouldlyString(el.Set(hId, Value::Int32(1))).ShouldBe(SetResult::APPLIED)); // Center
    SHOULD(ShouldlyString(el.Set(vId, Value::Int32(2))).ShouldBe(SetResult::APPLIED)); // Bottom

    // The four in-domain values resolve — WPF-true ordinals (FE.cs:28/57).
    SHOULD(ShouldlyString(el.Set(hId, Value::Int32(0))).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(el.Set(hId, Value::Int32(2))).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(el.Set(hId, Value::Int32(3))).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(el.Set(vId, Value::Int32(0))).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(el.Set(vId, Value::Int32(1))).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(el.Set(vId, Value::Int32(3))).ShouldBe(SetResult::APPLIED));

    // Out-of-domain values are REJECTED at the boundary (WPF
    // ValidateHorizontalAlignmentValue FE.cs:3751 / ValidateVerticalAlignmentValue
    // FE.cs:3783): ValidateFunc false -> InvalidPropertyValueException (S810_1),
    // store unchanged (still Stretch=3 from the last in-domain Set).
    SHOULD(ShouldThrow<InvalidPropertyValueException>([&] {
        (void)el.Set(hId, Value::Int32(4));
    }));
    SHOULD(ShouldThrow<InvalidPropertyValueException>([&] {
        (void)el.Set(hId, Value::Int32(-1));
    }));
    SHOULD(ShouldThrow<InvalidPropertyValueException>([&] {
        (void)el.Set(vId, Value::Int32(4));
    }));
    SHOULD(ShouldThrow<InvalidPropertyValueException>([&] {
        (void)el.Set(vId, Value::Int32(-1));
    }));
    SHOULD(ShouldlyString(static_cast<std::int32_t>(el.horizontal_alignment())).ShouldBe(3));
    SHOULD(ShouldlyString(static_cast<std::int32_t>(el.vertical_alignment())).ShouldBe(3));
}

TEST_CASE("S824a: alignment DP exception names the property + the offending value")
{
    UIElement el;
    const PropertyId hId = ::vaml::ids::FrameworkElement::HorizontalAlignment;

    // Mirrors the S821 Visibility naming contract: the thrown
    // InvalidPropertyValueException names the canonical dotted owner.name form
    // (WPF ArgumentException(InvalidPropertyValue) at DO.cs:653).
    std::string rendered;
    SHOULD(ShouldThrow<InvalidPropertyValueException>([&] {
        try {
            (void)el.Set(hId, Value::Int32(4));
        } catch (const InvalidPropertyValueException& e) {
            rendered = e.property_name() + "=" + e.value();
            throw;
        }
    }));
    SHOULD(ShouldlyString(rendered).ShouldBe("FrameworkElement.HorizontalAlignment=4"));
}

TEST_CASE("S120: Visibility — wrong-tag write throws ValueTypeMismatch")
{
    UIElement el;
    const PropertyId id = ::vaml::ids::UIElement::Visibility;

    // Opacity is a Double; writing its payload value to an Int32-typed DP is
    // a wrong-tag write -> ValueTypeMismatch (S030/S037 contract), store
    // unchanged (still Visible).
    SHOULD(ShouldThrow<ValueTypeMismatch>([&] {
        (void)el.Set(id, Value::Double(1.0));
    }));
    SHOULD(ShouldlyString(static_cast<std::int32_t>(el.visibility())).ShouldBe(0));
}

TEST_CASE("S120: Visibility — NOT inherited (each element's own effective value)")
{
    UIElement parent;
    UIElement child;
    child.set_parent(&parent);

    // Parent collapses; because Visibility is NOT inherited, the child's own
    // effective value stays its default (Visible) — it does NOT follow.
    (void)parent.set_visibility(Visibility::Collapsed);
    SHOULD(ShouldlyString(static_cast<std::int32_t>(parent.visibility())).ShouldBe(2));
    SHOULD(ShouldlyString(static_cast<std::int32_t>(child.visibility())).ShouldBe(0));
}

TEST_CASE("S120: Opacity — default 1.0; set/get round-trip")
{
    UIElement el;
    SHOULD(ShouldlyString(el.opacity()).ShouldBe(1.0));

    SHOULD(ShouldlyString(el.set_opacity(0.5)).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(el.opacity()).ShouldBe(0.5));
}

TEST_CASE("S822: Opacity — accepts ANY double (no [0,1] validation, WPF contract)")
{
    UIElement el;

    // Above 1.0 -> ACCEPTED (no ValidateFunc; WPF has none — S822 dep:S821.
    // The S810_1 throw-on-invalid does NOT apply; accept is the WPF contract).
    SHOULD(ShouldlyString(el.set_opacity(1.5)).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(el.opacity()).ShouldBe(1.5));

    // Below 0.0 -> ACCEPTED.
    SHOULD(ShouldlyString(el.set_opacity(-0.5)).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(el.opacity()).ShouldBe(-0.5));

    // NaN -> ACCEPTED (WPF stores it; no throw). Assert via isnan.
    SHOULD(ShouldlyString(el.set_opacity(std::numeric_limits<double>::quiet_NaN()))
                .ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(std::isnan(el.opacity())).ShouldBe(true));
}

TEST_CASE("S120: Opacity — standard Set/Get(PropertyId) path agrees with typed accessor")
{
    UIElement el;
    const PropertyId id = UIElement::Opacity; // string literal

    SHOULD(ShouldlyString(el.Set(id, Value::Double(0.8))).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(el.Get(id).get<double>()).ShouldBe(0.8));
    SHOULD(ShouldlyString(el.opacity()).ShouldBe(0.8));

    // Out-of-range through the generic path is ALSO accepted (no ValidateFunc).
    SHOULD(ShouldlyString(el.Set(id, Value::Double(3.0))).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(el.opacity()).ShouldBe(3.0));
}

TEST_CASE("S822: Opacity — NOT inherited: a child reads its OWN default 1.0, never the parent")
{
    UIElement parent;
    UIElement child;
    child.set_parent(&parent);

    // Default both 1.0.
    SHOULD(ShouldlyString(child.opacity()).ShouldBe(1.0));

    // Parent sets 0.4 AFTER the child attached: because Opacity is NOT
    // inherited (PropertyFlags::None), the child's OWN opacity stays its own
    // default 1.0 — it never reads the parent's DP value (WPF: no Inherits arm
    // for Opacity). The subtREE alpha is the S208 encoder's ancestor product.
    (void)parent.set_opacity(0.4);
    SHOULD(ShouldlyString(parent.opacity()).ShouldBe(0.4));
    SHOULD(ShouldlyString(child.opacity()).ShouldBe(1.0));

    // A further parent change does NOT touch the child's own value.
    (void)parent.set_opacity(0.2);
    SHOULD(ShouldlyString(child.opacity()).ShouldBe(1.0));
}

TEST_CASE("S822: Opacity — a child's own local set is untouched by a parent change (no cascade)")
{
    UIElement parent;
    UIElement child;
    child.set_parent(&parent);

    // Child declares its OWN local opacity FIRST.
    (void)child.set_opacity(0.9);
    SHOULD(ShouldlyString(child.opacity()).ShouldBe(0.9));

    // Parent changes AFTER: no cascade exists for Opacity, so the child's own
    // value is untouched (no DP inheritance to respect or sweep).
    (void)parent.set_opacity(0.1);
    SHOULD(ShouldlyString(parent.opacity()).ShouldBe(0.1));
    SHOULD(ShouldlyString(child.opacity()).ShouldBe(0.9));
}

TEST_CASE("S822(S811): a passive child does NOT follow a parent's Opacity (no inheritance pull)")
{
    // S811: there is NO fabricated descendant-push postbox (DO.cs:1704/1732/
    // 2039). For Opacity there is ALSO no inheritance pull at all: a child with
    // no local keeps its OWN default 1.0, regardless of the parent's value —
    // NOT 0.6. (Opacity is PropertyFlags::None; the S208 encoder ancestor
    // product reaches the subtREE alpha, not the child's DP.)
    UIElement parent;
    UIElement child;
    child.set_parent(&parent);

    SHOULD(ShouldlyString(parent.set_opacity(0.6)).ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(parent.opacity()).ShouldBe(0.6));

    // The passive child's OWN opacity does NOT follow (no inheritance).
    SHOULD(ShouldlyString(child.opacity()).ShouldBe(1.0));

    // A child with its OWN local opacity is naturally unaffected too.
    UIElement child2;
    child2.set_parent(&parent);
    (void)child2.set_opacity(0.9);
    SHOULD(ShouldlyString(child2.opacity()).ShouldBe(0.9));
    (void)parent.set_opacity(0.2);
    SHOULD(ShouldlyString(child2.opacity()).ShouldBe(0.9));
    SHOULD(ShouldlyString(child.opacity()).ShouldBe(1.0)); // no follow
}

TEST_CASE("S120: Visibility + Opacity resolve globally against plain DependencyObjects too (S043)")
{
    // Both DPs are GLOBALLY registered (self-registration happened during the
    // first UIElement construction in this process), so even a plain
    // DependencyObject can read/write them via the S043 attached-aware global
    // resolution — no per-object registration required.
    DependencyObject plain;

    // Plain object writes Visibility through the global descriptor.
    (void)plain.Set(::vaml::ids::UIElement::Visibility, Value::Int32(1));
    SHOULD(ShouldlyString(plain.Get(::vaml::ids::UIElement::Visibility).get<std::int32_t>()).ShouldBe(1));

    // Plain object writes Opacity; ANY double is ACCEPTED globally (no
    // ValidateFunc — S822).
    (void)plain.Set(UIElement::Opacity, Value::Double(0.3));
    SHOULD(ShouldlyString(plain.Get(UIElement::Opacity).get<double>()).ShouldBe(0.3));
    SHOULD(ShouldlyString(plain.Set(UIElement::Opacity, Value::Double(5.0)))
                .ShouldBe(SetResult::APPLIED));
    SHOULD(ShouldlyString(plain.Get(UIElement::Opacity).get<double>()).ShouldBe(5.0));
}

// ---------------------------------------------------------------------------
// S1591 (D7) — the `UIElement : Visual` REBASE (S145 side-tabled register).
// WPF hierarchy: UIElement : Visual : DependencyObject. Visual carries ZERO
// data members (its register lives OUT-OF-LINE in a per-object side-table), so
// the object-pool slot budget is unchanged (ObjectPool_test static_asserts stay
// green). Proves: the hierarchy, the side-tabled register round-trip
// (opacity/offset + the coalesced composition-dirty bit, per-object isolation),
// and the `Visual` structural parent/child side-table on a live UIElement.
// ---------------------------------------------------------------------------
namespace {
// Publicizes the protected Visual register so the test can drive it directly.
struct VisualProbe : vaml::UIElement
{
    using vaml::Visual::GetVisualOpacity;
    using vaml::Visual::SetVisualOpacity;
    using vaml::Visual::GetVisualOffset;
    using vaml::Visual::SetVisualOffset;
};
} // namespace

TEST_CASE("S1591 D7: UIElement IS-A Visual (WPF hierarchy) + side-tabled register")
{
    static_assert(std::is_base_of<vaml::Visual, vaml::UIElement>::value,
                  "S1591: UIElement must derive Visual");
    static_assert(std::is_base_of<vaml::DependencyObject, vaml::Visual>::value,
                  "S1591: Visual must derive DependencyObject");

    VisualProbe e;

    // WPF default VisualOpacity == 1.0 with no side-table entry yet.
    CHECK(e.GetVisualOpacity() == doctest::Approx(1.0));

    // Set drives the register through the side-table. Composition is PULL-based
    // (the encoder reads composition_values() each frame); Stage 5.1 retired the
    // write-only `composition_dirty` phantom — the change is observable through
    // the register AND the coalesced composition_values() (the real contract).
    e.SetVisualOpacity(0.25);
    CHECK(e.GetVisualOpacity() == doctest::Approx(0.25));
    CHECK(e.composition_values().opacity == doctest::Approx(0.25));

    // A second independent element has its own register (per-object side-table).
    VisualProbe other;
    CHECK(other.GetVisualOpacity() == doctest::Approx(1.0));
    CHECK(e.GetVisualOpacity() == doctest::Approx(0.25));

    // Offset (Vector) round-trips through the same side-table.
    e.SetVisualOffset(vaml::Vector{3.0, 4.0});
    CHECK(e.GetVisualOffset().x == doctest::Approx(3.0));
    CHECK(e.GetVisualOffset().y == doctest::Approx(4.0));

    // Structural: the Visual parent/child side-table links two elements, and
    // removing unwinds the parent pointer.
    VisualProbe child;
    e.add_visual_child(&child);
    CHECK(e.get_visual_children_count() == 1);
    CHECK(child.get_visual_parent() == static_cast<vaml::Visual*>(&e));
    e.remove_visual_child(&child);
    CHECK(e.get_visual_children_count() == 0);
    CHECK(child.get_visual_parent() == nullptr);
}

// ---------------------------------------------------------------------------
// S1591 (D7) — the `Clip` DP (Geometry, owner UIElement, default null).
// Source: UIElement.cs:3379-3406. Proves default null, the typed round-trip,
// the standard Set/Get path agreement, and the WPF Clip_Changed invalidation
// gate (only after the first measure/arrange — UIElement.cs:3390-3400).
// ---------------------------------------------------------------------------
TEST_CASE("S1591 D7: Clip DP — owner UIElement, Geometry default null, round-trip")
{
    UIElement el;

    // Default is null (WPF `(Geometry) null`).
    CHECK(el.clip() == nullptr);

    auto geom = std::make_shared<vaml::RectangleGeometry>();
    CHECK(el.set_clip(geom) == SetResult::APPLIED);
    CHECK(el.clip() == geom);

    // The generic Set/Get path reads the SAME value (single authority).
    CHECK(el.Get(::vaml::ids::UIElement::Clip)
              .get<std::shared_ptr<vaml::Geometry>>() == geom);

    // Clearing back to null is a real change.
    CHECK(el.set_clip(nullptr) == SetResult::APPLIED);
    CHECK(el.clip() == nullptr);
}

TEST_CASE("S1591 D7: Clip_Changed invalidates arrange only after first Measure/Arrange")
{
    UIElement el;
    el.Measure(vaml::Size{ 100.0f, 100.0f });
    el.Arrange(vaml::Rect{ 0.0f, 0.0f, 100.0f, 100.0f });

    // After a completed Arrange the arrange axis is clean.
    REQUIRE_FALSE(el.is_arrange_dirty());

    // A Clip change now runs WPF Clip_Changed -> InvalidateArrange
    // (`!NeverMeasured || !NeverArranged` is true — UIElement.cs:3395).
    auto geom = std::make_shared<vaml::RectangleGeometry>();
    (void)el.set_clip(geom);
    CHECK(el.is_arrange_dirty());
}
