// S032 + S1582 (S1582-4b) — PropertyKey out-of-line definitions. PropertyKey is
// NUMERIC-ONLY: one `PropertyId` (the identity) + the key's own numeric owner +
// value type + flags. It owns no string; the canonical text is a cold projection
// the codec decodes (`codec::property_names`, and the `codec::diagnostic_*`
// edge), which is the ONE name source for the whole property system.
//
// The S032/S1577/S1578_2 string constructors and the S032 `describe()` were
// REMOVED here: a registration path that took a `std::string` name had to route
// it through `cold_of` to obtain an id, i.e. the string was a second identity
// authority over the same decision the numeric id already encodes. Every
// registration site now supplies the id (a committed `::vaml::ids::...` constant,
// or `codec::cold_of` at an authoring/parse seam), so this type cannot mint, and
// cannot disagree with the codec about what a property is.

#include "vaml/core/PropertyKey.h"
#include "vaml/core/PropertyCodec.h" // S1582: codec name<->id (the cold seam)

namespace vaml {

VAML_CORE_EXPORT
PropertyKey::PropertyKey(PropertyId id, ValueType type, OwnerID ownerTypeId, PropertyFlags flags)
    : type_(type)
    , ownerTypeId_(ownerTypeId) // THIS key's owner (the secondary owner for an alias key)
    , flags_(flags)
    , id_(id) // S1582: the supplied numeric identity — never derived, never minted here
{
}

VAML_CORE_EXPORT
std::string_view PropertyKey::name() const noexcept
{
    // S1582: the codec's single string source — a diagnostics-only decode of the
    // id (manifest rows first, then the cold-seam arena for a minted pair).
    const std::optional<codec::PropertyNames> names = codec::property_names(id_);
    return names ? names->name : std::string_view{};
}

VAML_CORE_EXPORT
bool PropertyKey::operator==(const PropertyKey& other) const noexcept
{
    // S1582: identity is numeric — (type, owner, flags, id) uniquely determine
    // the (name, type, owner, flags) tuple (name is a projection of id_).
    return type_ == other.type_
        && ownerTypeId_ == other.ownerTypeId_
        && flags_ == other.flags_
        && id_ == other.id_;
}

} // namespace vaml
