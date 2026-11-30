#pragma once
#include <string>
#include <string_view>
#include <utility>
#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyCodec.h"
#include "vaml/core/PropertyKey.h"
#include "vaml/core/PropertyRegistry.h"

namespace vaml_test {
// Test-support harness: mirrors the removed DP string API ON TOP OF the numeric
// authority + cold codec. Strings live ONLY here (tests); the DP stays numeric.
//
// S1582: the rebuilt DependencyProperty is NUMERIC ONLY
// (`Register(PropertyId, ValueType, PropertyMetadata)` / `FromId|TryGet(PropertyId)`
// / `Get(PropertyId)`). Every test authors its fixture properties by the
// (name, ownerType) STRING pair, so the string face is reconstructed here — the
// TEST HARNESS is the only place a property name is ever used as a lookup key.
// It delegates to the ONE cold codec (vaml/core/PropertyCodec.h); no second
// identity table, no second resolver.

// The REGISTRATION seam. `owner_id_of` is fail-closed (an unknown owner throws —
// never a minted phantom owner), and `codec::cold_of` is the one cold
// name->id seam (committed tables -> runtime registry -> the process-stable
// cold-seam allocator, exactly WPF's GetUniqueGlobalIndex at DP construction).
inline ::vaml::PropertyId id_of(std::string_view n, std::string_view o)
{ return ::vaml::codec::cold_of(n, ::vaml::owner_id_of(o)); }

inline ::vaml::DependencyProperty& Register(std::string_view n, ::vaml::ValueType t, std::string_view o, ::vaml::PropertyMetadata m)
{ return ::vaml::DependencyProperty::Register(id_of(n,o), t, std::move(m)); }

// The EXACT (name, ownerType) pair PROBE — WPF
// `PropertyFromName.TryGetValue(FromNameKey(name, ownerType))` with NO BaseType
// walk: an owner that owns no such pair reads as absent (`nullptr`), never as a
// collapsed ancestor's pair. `find_owner_id` is the EXACT owner decode (a
// class-root label that merely forwards to an ancestor is NOT an exact owner), so
// `TryGet("IsChecked", "CheckBox")` is nullptr while
// `TryGet("IsChecked", "ToggleButton")` is the declarer.
inline const ::vaml::DependencyProperty* TryGet(std::string_view n, std::string_view o)
{
    const std::optional<::vaml::OwnerID> owner = ::vaml::find_owner_id(o);
    if (!owner) { return nullptr; }
    ::vaml::PropertyId id = ::vaml::codec::find(n, *owner);      // committed pair / committed alias
    if (!id.valid())
    {
        if (const ::vaml::PropertyKey* k = ::vaml::PropertyRegistry::global().try_find(n, *owner))
        {
            id = k->id();                                        // runtime-registered / runtime alias
        }
    }
    return id.valid() ? ::vaml::DependencyProperty::FromId(id) : nullptr;
}

inline const ::vaml::DependencyProperty& Get(std::string_view n, std::string_view o)
{
    const ::vaml::DependencyProperty* d = TryGet(n, o);
    if (d == nullptr)
    {
        throw ::vaml::PropertyNotFound("vaml_test::Get: no property registered for this (name, owner) pair");
    }
    return *d;
}

// The KEY builder for a test-authored (name, ownerType) string pair. PropertyKey
// is NUMERIC-ONLY (S1582), so the pair is resolved through the ONE cold seam
// (`id_of` = committed tables -> runtime registry -> cold-seam allocator) and the
// key's owner is the EXACT decoded owner id (`owner_id_of`, fail-closed).
inline ::vaml::PropertyKey make_key(std::string_view n, ::vaml::ValueType t,
                                    std::string_view o, ::vaml::PropertyFlags f)
{
    return ::vaml::PropertyKey(id_of(n, o), t, ::vaml::owner_id_of(o), f);
}

inline std::string describe(const ::vaml::DependencyProperty& d)
{ const auto i=d.property_id(); return ::vaml::codec::diagnostic_owner(i)+"."+::vaml::codec::diagnostic_name(i); }
inline std::string owner_type_name(const ::vaml::DependencyProperty& d)
{ return std::string(::vaml::owner_name_of(d.owner_type_id())); }
inline std::string cold_name(const ::vaml::DependencyProperty& d)
{ return ::vaml::codec::diagnostic_name(d.property_id()); }
}
