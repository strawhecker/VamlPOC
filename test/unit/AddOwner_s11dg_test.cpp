// AddOwner_s11dg_test.cpp -- S1581 (dep:S1580) D5.
//
// Proves the WPF AddOwner identity contract (DependencyProperty.cs AddOwner
// :745-770; GetUniqueGlobalIndex :1050-1064 -> ONE index per DP) against the
// REAL committed alias table: a property shared across a declarer and a
// secondary owner is ONE id / ONE raw / ONE store slot; the DECLARER owner()
// is preserved; a duplicate Register throws; the numeric identity axis
// (PropertyId/owner()) carries NO string.
//
// S1581-A retired TextBox distinct TextWrapping/TextAlignment/TextDecorations
// registrations and made (TextBlock,TextWrapping) a manifest pair, so
// FromName(TextWrapping, TextBox) now resolves to the TextBlock id.
// The RichTextBox shared-AcceptsReturn clause is gated by the text-family
// re-base (S1505a) + OverrideMetadata (S1505e), dep:S1582; carried below as a
// bound [token].
//
// doctest main comes from smoke_test.cpp. This TU only declares tests.
#include "doctest/doctest.h"

#include "vaml/core/DependencyObject.h"
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/Element.h"
#include "vaml/core/PropertyAddOwnerBindings.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/PropertyRegistry.h"
#include "vaml/core/TextBox.h"
#include "vaml/core/TextBlock.h"
#include "vaml/core/Value.h"

#include <cstdint>
#include <type_traits>
#include <utility>

using vaml::DependencyProperty;
using vaml::OwnerID;
using vaml::PropertyAlreadyRegistered;
using vaml::PropertyFlags;
using vaml::PropertyId;
using vaml::PropertyMetadata;
using vaml::PropertyRegistry;
using vaml::Value;
using vaml::ValueType;
using vaml::owner_id_of;

namespace {

PropertyMetadata int_meta(std::int32_t v)
{
    return PropertyMetadata::WithDefault(Value::Int32(v), PropertyFlags::None);
}

int as_int(const Value& v) { return static_cast<int>(v.get<std::int32_t>()); }

} // namespace
TEST_CASE("S1581 D5: value round-trips through declarer and secondary ids on ONE instance (same slot)")
{
    vaml::register_builtin_elements();
    (void)vaml::ensure_all_element_properties_registered();

    const DependencyProperty* decl = DependencyProperty::TryGet("TextWrapping", "TextBlock");
    const DependencyProperty* sec  = DependencyProperty::TryGet("TextWrapping", "TextBox");
    REQUIRE(decl != nullptr);
    REQUIRE(sec != nullptr);

    const PropertyId declId = decl->property_id();
    const PropertyId secId  = sec->property_id();

    // (shared slot) one raw: declarer and secondary ARE the same property.
    CHECK(secId == declId);
    CHECK(declId.valid());

    // (2) owner() stays the DECLARER (TextBlock), never the secondary (TextBox).
    CHECK(decl->owner_type_id() == owner_id_of("TextBlock"));
    CHECK(sec->owner_type_id() == owner_id_of("TextBlock"));
    CHECK(declId.owner() == owner_id_of("TextBlock"));

    // ONE instance, same store slot: write via the declarer id, read via the
    // secondary id, then the reverse. Values 2 and 3 round-trip.
    vaml::TextBox tb;
    (void)tb.Set(declId, Value::Int32(2));
    CHECK(as_int(tb.Get(secId)) == 2);
    (void)tb.Set(secId, Value::Int32(3));
    CHECK(as_int(tb.Get(declId)) == 3);
}

TEST_CASE("S1581 D5: FromName(TextWrapping, TextBox) == TextBlock id + owner()==declarer; no fragmentation")
{
    vaml::register_builtin_elements();
    (void)vaml::ensure_all_element_properties_registered();

    const DependencyProperty* decl = DependencyProperty::TryGet("TextWrapping", "TextBlock");
    const DependencyProperty* sec  = DependencyProperty::TryGet("TextWrapping", "TextBox");
    REQUIRE(decl != nullptr);
    REQUIRE(sec != nullptr);
    const PropertyId declId = decl->property_id();

    // FromName(TextWrapping, TextBox) IS the TextBlock id (same property).
    CHECK(sec->property_id() == declId);
    CHECK(sec->owner_type_id() == owner_id_of("TextBlock"));

    // No fragmentation: the cold numeric path yields the SAME one raw -- a shared
    // property is ONE id, never a second minted pair.
    CHECK(PropertyId::cold_of("TextWrapping", owner_id_of("TextBox")) == declId);
    CHECK(PropertyRegistry::global().try_id("TextWrapping", owner_id_of("TextBox")) == declId);
    CHECK(PropertyId::find("TextWrapping", owner_id_of("TextBlock")) == declId);
}
TEST_CASE("S1581 D5: Register dup throws; same-name/different-owner coexists as distinct ids")
{
    vaml::register_builtin_elements();
    (void)vaml::ensure_all_element_properties_registered();

    // A duplicate (name, owner) Register throws PropertyAlreadyRegistered,
    // leaving the already-registered pair intact (WPF pair-precheck :754-757).
    auto reg_dup = [] {
        (void)DependencyProperty::Register("TextWrapping", ValueType::Int32, "TextBlock", int_meta(0));
    };
    CHECK_THROWS_AS(reg_dup(), PropertyAlreadyRegistered);

    // Same NAME, different owner -> DISTINCT ids (composite (name, owner) identity):
    // FontSize is registered on BOTH TextBlock and Control, as two real DPs.
    // Constructing a TextBlock triggers the 11j-5 shared Control-base bundle
    // (FontSize/FontFamily/Padding), so both owners of FontSize are live.
    vaml::TextBlock tbtmp;
    (void)tbtmp;
    const DependencyProperty* fsTb   = DependencyProperty::TryGet("FontSize", "TextBlock");
    const DependencyProperty* fsCtrl = DependencyProperty::TryGet("FontSize", "Control");
    REQUIRE(fsTb != nullptr);
    REQUIRE(fsCtrl != nullptr);
    CHECK(fsTb->property_id() != fsCtrl->property_id());
    CHECK(fsTb->owner_type_id() != fsCtrl->owner_type_id());
}
TEST_CASE("S1581 D5: B3 metadata surfaces + PropertyId::find/try_id + invalid sentinel")
{
    vaml::register_builtin_elements();
    (void)vaml::ensure_all_element_properties_registered();

    // B3: PropertyMetadata surfaces on a real declarer (TextBlock.TextWrapping).
    const DependencyProperty* tw = DependencyProperty::TryGet("TextWrapping", "TextBlock");
    REQUIRE(tw != nullptr);
    const PropertyMetadata& md = tw->metadata();
    CHECK(md.boundType() == ValueType::Int32);
    CHECK(as_int(md.defaultValue()) == 0);     // TextWrapping.NoWrap default
    CHECK(md.validate(Value::Int32(0)));       // absent/supplied validate accepts

    // GetMetadata walks parent_of: the secondary owner still resolves metadata.
    const PropertyMetadata& gsec = tw->GetMetadata(owner_id_of("TextBox"));
    CHECK(gsec.boundType() == ValueType::Int32);

    // PropertyId::find is a pure manifest lookup (hit or kInvalid; never mints).
    CHECK(PropertyId::find("TextWrapping", owner_id_of("TextBlock")) == tw->property_id());
    CHECK(PropertyId::find("NoSuchPropertyZZZ", owner_id_of("TextBlock")).raw() == PropertyId::kInvalid);
    CHECK(PropertyRegistry::global().try_id("TextWrapping", owner_id_of("TextBlock")) == tw->property_id());

    // The invalid sentinel resolves to NO DP.
    CHECK(!PropertyId{}.valid());
    CHECK(PropertyId{}.raw() == PropertyId::kInvalid);
    CHECK(DependencyProperty::FromId(PropertyId{}) == nullptr);

    // (7) ZERO-DEBT: the owner axis is NUMERIC (OwnerID); no string on identity.
    static_assert(std::is_same_v<decltype(tw->owner_type_id()), OwnerID>, "owner_type_id must be numeric OwnerID");
    static_assert(std::is_same_v<decltype(std::declval<PropertyId>().owner()), OwnerID>, "PropertyId owner must be numeric OwnerID");
}

// [token S1505a + S1505e] -- RichTextBox.AcceptsReturn == TextBoxBase.AcceptsReturn
// (SAME id) with the RichTextBox override TRUE while the base default is FALSE.
// Gated by the text-family RE-BASE (S1505a: TextBox/RichTextBox : TextBoxBase) +
// OverrideMetadata (S1505e), dep:S1582. Pre-written; flips green at S1505e.
// TEST_CASE("S1581 D5: RichTextBox.AcceptsReturn shares TextBoxBase id, true via metadata")
// {
//     vaml::register_builtin_elements();
//     (void)vaml::ensure_all_element_properties_registered();
//     const DependencyProperty* base = DependencyProperty::TryGet("AcceptsReturn", "TextBoxBase");
//     const DependencyProperty* rtb  = DependencyProperty::TryGet("AcceptsReturn", "RichTextBox");
//     REQUIRE(base != nullptr);
//     REQUIRE(rtb != nullptr);
//     CHECK(rtb->property_id() == base->property_id());
//     CHECK(base->GetMetadata(owner_id_of("TextBoxBase")).defaultValue().get<bool>() == false);
//     CHECK(base->GetMetadata(owner_id_of("RichTextBox")).defaultValue().get<bool>() == true);
// }
