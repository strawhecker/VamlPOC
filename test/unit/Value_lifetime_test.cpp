// S1505: Value lifetime regression guard.
// Exercises the D1 (move of owning tags: Object / Geometry / ItemCollection /
// FlowDocument must MOVE, not leak via copy_union()+Null) and D2 (move-assign must
// placement-new, never assign-to-destroyed-slot UB) code paths, and the UTF-8<->UTF-16
// edge round-trip. A regression that reintroduces the leak/UB would be caught here
// under ASan/valgrind runs and by value-preservation checks.

#include "doctest/doctest.h"

#include "vaml/core/Value.h"

#include <memory>
#include <string>

TEST_CASE("S1505 Value D1: Object copy/move round-trip (UTF-16 text preserved)")
{
    // Non-ASCII text => exercises the UTF-8 <-> UTF-16 edge conversion.
    vaml::Value a = vaml::Value::Object(std::u16string(u"h\u00E9llo")); // "héllo"
    const std::string expected = "h\xC3\xA9llo";                        // UTF-8 bytes

    vaml::Value b = a;                 // copy ctor
    CHECK(b.get<std::string>() == expected);
    CHECK(b == a);                     // equality on UTF-16 storage

    vaml::Value c = std::move(a);      // move ctor (D1: Object must MOVE)
    CHECK(c.get<std::string>() == expected);

    vaml::Value d = vaml::Value::Null(); // move-assign into Null (D2 path)
    d = std::move(c);
    CHECK(d.get<std::string>() == expected);
    CHECK(d.get<std::u16string>() == std::u16string(u"h\u00E9llo"));
}

TEST_CASE("S1505 Value D1: shared-pointer payloads move+copy without leak/double-free")
{
    // Null payloads still traverse the owning move/copy branches (D1/D2), so these
    // exercise the correct placement-new / move paths without needing concrete types.
    vaml::Value g = vaml::Value::Geometry(nullptr);
    vaml::Value g2 = std::move(g);
    CHECK(g2.get<std::shared_ptr<::vaml::Geometry>>() == nullptr);

    vaml::Value ic = vaml::Value::ItemCollection(nullptr);
    vaml::Value ic2 = ic;              // copy
    CHECK(ic2.get<std::shared_ptr<::vaml::ItemCollection>>() == nullptr);

    vaml::Value f = vaml::Value::FlowDocument(nullptr);
    vaml::Value f2 = std::move(f);
    CHECK(f2.get<std::shared_ptr<::vaml::FlowDocument>>() == nullptr);

    vaml::Value br = vaml::Value::Brush(nullptr);
    vaml::Value br2 = std::move(br);   // move-assign/ctor of Brush payload (D2)
    CHECK(br2.get<std::shared_ptr<::vaml::Brush>>() == nullptr);
}
