// S1578_0 (dep:S1577) -- D1b-0 numeric owner-hierarchy codegen foundation.
//
// This TU pins `parent_of(OwnerID)` -- the NUMERIC WPF `DependencyProperty.
// GetMetadata` `ownerType.BaseType` walk (DependencyProperty.cs) emitted into
// vaml/core/generated/OwnerIds.h from the manifest `base` column + the C++ class
// graph. It proves:
//
//  1. SHAPE: representative owners resolve to their nearest registered-owner
//     ancestor (Button->ButtonBase->Control->FrameworkElement->UIElement), the
//     top of the hierarchy (UIElement) terminates at DependencyObject
//     (`PARENT_OF_ROOT`), and a value/DrawingObject owner (SolidColorBrush) is a
//     root of the property hierarchy (its Brush/Freezable intermediates have no
//     OwnerID -- collapsed, not invented).
//  2. ACYCLIC + ROOT-TERMINATING for EVERY product owner (compile-time through
//     the emitted static_asserts, and a bounded runtime walk here): each chain
//     reaches `PARENT_OF_ROOT` and never revisits a node.
//  3. ROOT SENTINEL SEMANTICS: `PARENT_OF_ROOT == SENTINEL_OWNER` (never a live
//     owner), and no owner is its own parent.
//
// ZERO new locks (ADR-018); the whole table is `constexpr` -- no runtime state.

#include "doctest/doctest.h"

#include "vaml/core/PropertyId.h"

#include <cstdint>

using vaml::OwnerID;
using vaml::OwnerIDS;
using vaml::parent_of;
using vaml::PARENT_OF_ROOT;
using vaml::SENTINEL_OWNER;

namespace {

constexpr std::uint16_t id_of(OwnerIDS o) noexcept
{
    return static_cast<std::uint16_t>(o);
}

constexpr OwnerID owner(OwnerIDS o) noexcept
{
    return OwnerID{id_of(o)};
}

constexpr OwnerID owner(std::uint16_t raw) noexcept
{
    return OwnerID{raw};
}

} // namespace

// ---------------------------------------------------------------------------
// Compile-time: the emitted parent_of switch is constexpr-usable in static_assert.
// ---------------------------------------------------------------------------
static_assert(parent_of(owner(OwnerIDS::Button)) == owner(OwnerIDS::ButtonBase),
              "Button must walk to ButtonBase");
static_assert(parent_of(owner(OwnerIDS::ButtonBase)) == owner(OwnerIDS::ContentControl),
              "ButtonBase must walk to ContentControl (ButtonBase:ContentControl:Control)");
static_assert(parent_of(owner(OwnerIDS::Control)) == owner(OwnerIDS::FrameworkElement),
              "Control must walk to FrameworkElement");
static_assert(parent_of(owner(OwnerIDS::FrameworkElement)) == owner(OwnerIDS::UIElement),
              "FrameworkElement must walk to UIElement");
static_assert(parent_of(owner(OwnerIDS::UIElement)) == owner(PARENT_OF_ROOT),
              "UIElement must terminate at the DependencyObject root");
static_assert(parent_of(owner(OwnerIDS::Grid)) == owner(OwnerIDS::Panel),
              "Grid must walk to Panel");
static_assert(parent_of(owner(OwnerIDS::PathGeometry)) == owner(OwnerIDS::Geometry),
              "PathGeometry must walk to Geometry");
static_assert(parent_of(owner(OwnerIDS::SolidColorBrush)) == owner(PARENT_OF_ROOT),
              "SolidColorBrush (Brush:Freezable:DependencyObject) is a hierarchy root");
static_assert(parent_of(owner(OwnerIDS::TabItem)) == owner(OwnerIDS::HeaderedContentControl),
              "TabItem must walk to HeaderedContentControl (TabItem:HeaderedContentControl:ContentControl:Control)");
static_assert(PARENT_OF_ROOT == SENTINEL_OWNER,
              "PARENT_OF_ROOT is the never-a-live-owner sentinel");

TEST_CASE("S1578_0: parent_of resolves the nearest registered-owner ancestor")
{
    using namespace vaml;
    CHECK(parent_of(owner(OwnerIDS::Button)) == owner(OwnerIDS::ButtonBase));
    CHECK(parent_of(owner(OwnerIDS::RepeatButton)) == owner(OwnerIDS::ButtonBase));
    CHECK(parent_of(owner(OwnerIDS::ToggleButton)) == owner(OwnerIDS::ButtonBase));
    CHECK(parent_of(owner(OwnerIDS::ButtonBase)) == owner(OwnerIDS::ContentControl));
    CHECK(parent_of(owner(OwnerIDS::ItemsControl)) == owner(OwnerIDS::Control));
    CHECK(parent_of(owner(OwnerIDS::Selector)) == owner(OwnerIDS::ItemsControl));
    CHECK(parent_of(owner(OwnerIDS::ComboBox)) == owner(OwnerIDS::Selector));
    CHECK(parent_of(owner(OwnerIDS::ComboBox)) != owner(OwnerIDS::ItemsControl)); // collapsed, not flattened
    CHECK(parent_of(owner(OwnerIDS::ScrollBar)) == owner(OwnerIDS::RangeBase));
    CHECK(parent_of(owner(OwnerIDS::Path)) == owner(OwnerIDS::Shape));
    CHECK(parent_of(owner(OwnerIDS::PathGeometry)) == owner(OwnerIDS::Geometry));
    CHECK(parent_of(owner(OwnerIDS::Canvas)) == owner(OwnerIDS::Panel));
    CHECK(parent_of(owner(OwnerIDS::StackPanel)) == owner(OwnerIDS::Panel));
    CHECK(parent_of(owner(OwnerIDS::SelectiveScrollingGrid)) == owner(OwnerIDS::Grid));
    CHECK(parent_of(owner(OwnerIDS::UIElement)) == owner(PARENT_OF_ROOT));
    CHECK(parent_of(owner(OwnerIDS::SolidColorBrush)) == owner(PARENT_OF_ROOT));
    CHECK(parent_of(owner(OwnerIDS::Application)) == owner(PARENT_OF_ROOT));
    // Test owners / unknown ids map to the root, never to a live owner.
    CHECK(parent_of(OwnerID{std::uint16_t{60000}}) == owner(PARENT_OF_ROOT));
}

TEST_CASE("S1578_0: parent_of is acyclic and root-terminating for EVERY owner")
{
    using namespace vaml;
    const std::uint16_t n = id_of(OwnerIDS::Count);
    REQUIRE(n > 0);

    for (std::uint16_t i = 0; i < n; ++i)
    {
        std::uint16_t cur = i;
        bool terminated = false;
        for (int step = 0; step <= static_cast<int>(n) + 2; ++step)
        {
            if (cur == PARENT_OF_ROOT)
            {
                terminated = true;
                break;
            }
            const std::uint16_t next = parent_of(OwnerID{cur}).value();
            REQUIRE(next != cur);                 // no self-parent
            cur = next;
        }
        REQUIRE(terminated);
    }
}
