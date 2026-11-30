// S1580_2 — DependencyObjectType parity proof. The type model is derived from the
// generated owner graph (parent_of / owner_name_of); this pins Name/BaseType/
// IsAssignableFrom/IsSubclassOf against a real, registered DP's declaring owner.
#include <doctest/doctest.h>
#include "VamlTestDp.h"

#include <string_view>

#include <vaml/core/DependencyObjectType.h>
#include <vaml/core/DependencyProperty.h>
#include <vaml/core/Viewbox.h>

using namespace vaml;

TEST_CASE("S1580_2 — DependencyObjectType derives Name/BaseType from the owner graph")
{
    Viewbox vb;  // ensures the Viewbox DP surface is registered

    const DependencyProperty* stretch = vaml_test::TryGet("Stretch", "Viewbox");
    REQUIRE(stretch != nullptr);

    const DependencyObjectType viewbox = DependencyObjectType::FromId(stretch->owner_type_id());
    CHECK(viewbox.Name() == std::string_view("Viewbox"));

    // Viewbox : FrameworkElement in the owner graph.
    const DependencyObjectType base = viewbox.BaseType();
    CHECK_FALSE(base.Name().empty());
    CHECK(viewbox.IsSubclassOf(base));      // Viewbox is a subclass of its base
    CHECK(base.IsAssignableFrom(viewbox));  // base is assignable from Viewbox
    CHECK(viewbox.IsAssignableFrom(viewbox));
    CHECK_FALSE(viewbox.IsSubclassOf(viewbox));  // strict

    // Root-terminating: walking up eventually reaches a self-parent (the root).
    DependencyObjectType t = viewbox;
    for (int i = 0; i < 64; ++i)
    {
        t = t.BaseType();
    }
    CHECK(t == t.BaseType());
    CHECK(t.IsAssignableFrom(viewbox));
}
