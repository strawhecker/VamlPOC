// S1588c (dep:S1588a) — the WPF DependencyProperty.cs register FAMILY +
// DependencyPropertyKey, translated onto the numeric identity axis.
//
// Proves, against the REAL global DependencyProperty table + a REAL
// DependencyObject:
//   * Register (auto-metadata) / Register(+validate) / RegisterAttached register a
//     settable global DP (default applied, Set works, validate refuses).
//   * RegisterReadOnly / RegisterAttachedReadOnly return a DependencyPropertyKey,
//     mark the property ReadOnly, and bind the key to THAT property.
//   * DependencyObject::Set(id, value) on a read-only DP THROWS
//     PropertyReadOnlyException; Set(id, value, key) with the property's OWN key
//     APPLIES; Set(id, value, wrongKey) THROWS ReadOnlyKeyNotAuthorized.
//   * DependencyProperty::VerifyReadOnlyKey accepts its own key and rejects
//     NoAccess; the key's get_DependencyProperty() is the property.

// doctest's main comes from smoke_test.cpp.
#include "doctest/doctest.h"

#include "vaml/core/DependencyObject.h"
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/DependencyPropertyKey.h"
#include "vaml/core/PropertyCodec.h"
#include "vaml/core/PropertyFlags.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/Value.h"

namespace {

using namespace vaml;

// Fresh numeric id for a (name, owner) pair through the ONE cold seam. "Button"
// is a real manifest owner (owner_id_of is fail-closed — unknown owners throw);
// the property NAME is fresh, so cold_of mints a process-stable slot for the
// previously-uncommitted pair (WPF GetUniqueGlobalIndex).
PropertyId id_of(const char* name)
{
    return ::vaml::codec::cold_of(name, ::vaml::owner_id_of("Button"));
}

// A validator that accepts non-negative Int32.
bool non_negative(const Value& v) { return v.get<std::int32_t>() >= 0; }

// Returns true iff invoking f throws exactly Ex.
template <class Ex, class F>
bool throws(F f)
{
    try { f(); }
    catch (const Ex&) { return true; }
    catch (...) { return false; }
    return false;
}

} // namespace

TEST_CASE("S1588c: Register(PropertyId, type) auto-generates metadata and is settable")
{
    const PropertyId id = id_of("S1588c_Auto");
    DependencyProperty& dp = DependencyProperty::Register(id, ValueType::Int32);
    REQUIRE(dp.property_id() == id);
    REQUIRE(dp.ReadOnly() == false);
    REQUIRE(dp.metadata().defaultValue() == Value::Int32(0)); // auto default

    DependencyObject obj;
    REQUIRE(obj.Get(id) == Value::Int32(0));
    REQUIRE(obj.Set(id, Value::Int32(9)) == SetResult::APPLIED);
    REQUIRE(obj.Get(id) == Value::Int32(9));
}

TEST_CASE("S1588c: Register(+validate) installs the validator (refuses bad Set)")
{
    const PropertyId id = id_of("S1588c_Validate");
    DependencyProperty& dp = DependencyProperty::Register(
        id, ValueType::Int32,
        PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None),
        PropertyMetadata::ValidateFunc(&non_negative));
    REQUIRE(dp.property_id() == id);

    DependencyObject obj;
    REQUIRE(obj.Set(id, Value::Int32(4)) == SetResult::APPLIED);
    CHECK(throws<InvalidPropertyValueException>([&] { (void)obj.Set(id, Value::Int32(-1)); }));
    REQUIRE(obj.Get(id) == Value::Int32(4)); // store unchanged after refusal
}

TEST_CASE("S1588c: RegisterAttached == Register (settable, not read-only)")
{
    const PropertyId id = id_of("S1588c_Attached");
    DependencyProperty& dp = DependencyProperty::RegisterAttached(
        id, ValueType::Int32,
        PropertyMetadata::WithDefault(Value::Int32(1), PropertyFlags::None));
    REQUIRE(dp.ReadOnly() == false);
    DependencyObject obj;
    REQUIRE(obj.Get(id) == Value::Int32(1));
    REQUIRE(obj.Set(id, Value::Int32(2)) == SetResult::APPLIED);
    REQUIRE(obj.Get(id) == Value::Int32(2));
}

TEST_CASE("S1588c: RegisterReadOnly returns a key, marks ReadOnly, gates Set")
{
    const PropertyId id = id_of("S1588c_ReadOnly");
    DependencyPropertyKey& key = DependencyProperty::RegisterReadOnly(
        id, ValueType::Int32,
        PropertyMetadata::WithDefault(Value::Int32(5), PropertyFlags::None));

    const DependencyProperty& dp = DependencyProperty::Get(id);
    REQUIRE(dp.ReadOnly() == true);
    REQUIRE(key.get_DependencyProperty() == &dp);         // key binds THIS property
    REQUIRE_NOTHROW(dp.VerifyReadOnlyKey(key));           // own key accepted
    CHECK(throws<ReadOnlyKeyNotAuthorized>(               // NoAccess rejected
        [&] { dp.VerifyReadOnlyKey(DependencyPropertyKey::NoAccess); }));

    DependencyObject obj;
    REQUIRE(obj.Get(id) == Value::Int32(5));              // default applied
    CHECK(throws<PropertyReadOnlyException>(              // keyless Set refuses
        [&] { (void)obj.Set(id, Value::Int32(8)); }));
    REQUIRE(obj.Get(id) == Value::Int32(5));              // unchanged after refusal
    REQUIRE(obj.Set(id, Value::Int32(8), key) == SetResult::APPLIED); // keyed Set applies
    REQUIRE(obj.Get(id) == Value::Int32(8));
}

TEST_CASE("S1588c: RegisterReadOnly rejects a wrong key on Set")
{
    const PropertyId id = id_of("S1588c_ReadOnlyWrongKey");
    (void)DependencyProperty::RegisterReadOnly(
        id, ValueType::Int32,
        PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));

    DependencyObject obj;
    DependencyPropertyKey bogus; // null placeholder unlocks nothing
    CHECK(throws<ReadOnlyKeyNotAuthorized>(
        [&] { (void)obj.Set(id, Value::Int32(1), bogus); }));
}

TEST_CASE("S1588c: RegisterAttachedReadOnly folds to RegisterReadOnly")
{
    const PropertyId id = id_of("S1588c_AttachedRO");
    DependencyPropertyKey& key = DependencyProperty::RegisterAttachedReadOnly(
        id, ValueType::Int32,
        PropertyMetadata::WithDefault(Value::Int32(3), PropertyFlags::None));
    const DependencyProperty& dp = DependencyProperty::Get(id);
    REQUIRE(dp.ReadOnly() == true);
    REQUIRE(key.get_DependencyProperty() == &dp);

    DependencyObject obj;
    REQUIRE(obj.Set(id, Value::Int32(4), key) == SetResult::APPLIED);
    REQUIRE(obj.Get(id) == Value::Int32(4));
}

TEST_CASE("S1588c: DependencyPropertyKey::OverrideMetadata forwards to the keyed path")
{
    const PropertyId id = id_of("S1588c_KeyOverride");
    DependencyPropertyKey& key = DependencyProperty::RegisterReadOnly(
        id, ValueType::Int32,
        PropertyMetadata::WithDefault(Value::Int32(0), PropertyFlags::None));

    // A key-authorized metadata override on a derived owner succeeds.
    const OwnerID derived = ::vaml::find_owner_id("Button").value_or(OwnerID{});
    REQUIRE_NOTHROW(key.OverrideMetadata(
        derived,
        PropertyMetadata::WithDefault(Value::Int32(7), PropertyFlags::None)));
    // The override is observable through GetMetadata on that owner.
    REQUIRE(DependencyProperty::Get(id).GetMetadata(derived).defaultValue()
            == Value::Int32(7));
}
