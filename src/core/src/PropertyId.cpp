// VAML PropertyId — the COLD seam implementation (S1574, dep:S1573_1).
//
// S1578_1 (D1b-1, dep:S1578_0) — the OWNER AXIS IS NOW NUMERIC. A dependency
// property's DECLARING OWNER is an `OwnerID` everywhere on the identity path
// (`cold_of` / `find` / the mint registry / the name table). The property NAME
// stays a `std::string` — it is the label axis, and WPF's
// `DependencyProperty.Name` is genuinely a string. This mirrors WPF's
// `FromNameKey(string name, Type ownerType)` shape: a string name + a type
// identity (OwnerID).
//
// The ONLY string->OwnerID entry is `owner_id_of` (FAILS CLOSED: an unknown
// owner throws — never mints). `find_owner_id` is the non-throwing companion for
// "not found reads as no such DP" call sites. `owner_name_of` is the ONLY
// OwnerID->name projection, for DIAGNOSTICS ONLY. Every owner name / id the
// build can reference comes from the emitted, single-authority owner map
// (PropertyIdOwnerMap.inc); there is no runtime owner-id minting and no reverse
// owner-name scan in the identity path.
//
// Every definition here is COLD: the build-time `name <-> id` table lookup at
// the registration / parse seam, the process-stable dynamic SLOT mint for a pair
// the manifest does not carry, and the `id -> info` diagnostics lookup. The hot
// store path (DependencyObject::Store) never reaches this translation unit.
//
// ADR-018: ZERO locks. The table is read-only after static init; the mint
// registry is single-threaded by the same affinity contract every other
// registration surface obeys (PropertyRegistry::global, DependencyProperty).

#include "vaml/core/PropertyId.h"

#include "vaml/core/PropertyCodec.h"    // S1578_7: the ONE name<->number source
#include "vaml/core/PropertyRegistry.h" // PropertyNotFound (the fail-closed throw type)
#include "vaml/core/generated/OwnerIds.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace vaml {
namespace {

// S1578_1: the reserved OwnerID for the EMPTY owner string ("no explicit
// owner"). Distinct from every manifest/test owner and from SENTINEL_OWNER, so
// `cold_of(name, "")` has a stable numeric identity without any runtime owner
// minting.
constexpr std::uint16_t kEmptyOwnerId = 0xFFFEu;

// ---------------------------------------------------------------------------
// The build-time static tables (generated from the committed manifest).
// ---------------------------------------------------------------------------
struct NameRow
{
    const char*   name;
    std::uint16_t owner; // S1578_1: NUMERIC owner (the identity axis)
    std::uint32_t raw;
};

// Sorted by (name, numeric owner) — see PropertyIdNameTable.inc's emitter.
constexpr NameRow kNameTable[] = {
#include "vaml/core/generated/PropertyIdNameTable.inc"
};
constexpr std::size_t kNameTableSize = sizeof(kNameTable) / sizeof(kNameTable[0]);

struct InfoRow
{
    std::uint32_t raw;
    const char*   owner;
    const char*   name;
};

// Sorted by raw — see PropertyIdInfo.inc's emitter.
constexpr InfoRow kInfoTable[] = {
#include "vaml/core/generated/PropertyIdInfo.inc"
};
constexpr std::size_t kInfoTableSize = sizeof(kInfoTable) / sizeof(kInfoTable[0]);

// The SINGLE-AUTHORITY owner map (product + test owners, + any owner literal the
// build references). S1578_1 replaces the old reverse owner-STRING scan with
// these generated tables — there is no runtime owner-name derivation.
struct OwnerNameRow
{
    const char*   name;
    std::uint16_t id;
};
constexpr OwnerNameRow kOwnerByName[] = {
#include "vaml/core/generated/PropertyIdOwnerMap.inc"
};
constexpr std::size_t kOwnerByNameSize = sizeof(kOwnerByName) / sizeof(kOwnerByName[0]);

struct OwnerIdRow
{
    std::uint16_t id;
    const char*   name;
};
constexpr OwnerIdRow kOwnerById[] = {
#include "vaml/core/generated/PropertyIdOwnerIdMap.inc"
};
constexpr std::size_t kOwnerByIdSize = sizeof(kOwnerById) / sizeof(kOwnerById[0]);

std::uint16_t first_free_slot(std::uint16_t ownerId) noexcept
{
    std::uint16_t maxSlot = 0;
    bool any = false;
    for (std::size_t i = 0; i < kInfoTableSize; ++i)
    {
        if (static_cast<std::uint16_t>(kInfoTable[i].raw >> 16) != ownerId)
        {
            continue;
        }
        const std::uint16_t slot = static_cast<std::uint16_t>(kInfoTable[i].raw & 0xFFFFu);
        if (!any || slot > maxSlot)
        {
            maxSlot = slot;
            any = true;
        }
    }
    return any ? static_cast<std::uint16_t>(maxSlot + 1) : static_cast<std::uint16_t>(0);
}

// ---------------------------------------------------------------------------
// The dynamic mint (a pair the manifest does not carry).
//
// S1578_1: the mint NEVER fabricates an OWNER id. The owner is always a known
// `OwnerID` passed in by the caller (resolved through the generated owner map at
// the parse/registration boundary). Only the per-owner SLOT is allocated (in the
// open band), so repeated `cold_of(name, owner)` calls with the same pair return
// the SAME id for the whole process. The runtime owner-id allocator (and the
// owner-string maps) are DELETED — no second authority.
class MintRegistry
{
private:
    struct DynInfo
    {
        std::uint32_t raw;
        std::uint16_t owner; // S1578_1: NUMERIC owner (never a string)
        std::string   name;
    };

    // The pair key folds (owner id, name) with a NUL separator that cannot
    // appear in a C++ identifier / property name — the (name, owner) identity,
    // preserved in the mint WITHOUT storing an owner string.
    static std::string pair_key(std::uint16_t ownerId, std::string_view name)
    {
        std::string k = std::to_string(ownerId);
        k.push_back('\0');
        k.append(name);
        return k;
    }

public:
    [[nodiscard]] std::uint32_t mint(std::string_view name, std::uint16_t ownerId)
    {
        const std::string key = pair_key(ownerId, name);

        const auto it = ids_.find(key);
        if (it != ids_.end())
        {
            return it->second;
        }

        // The OWNER id is KNOWN (passed in); only the SLOT is allocated.
        std::uint16_t slot = 0;
        const auto slotIt = nextSlots_.find(ownerId);
        if (slotIt != nextSlots_.end())
        {
            slot = slotIt->second;
            slotIt->second = static_cast<std::uint16_t>(slot + 1);
        }
        else
        {
            // Start after the owner's last MANIFEST slot so a minted pair can
            // never alias an assigned one.
            slot = first_free_slot(ownerId);
            nextSlots_.emplace(ownerId, static_cast<std::uint16_t>(slot + 1));
        }

        const std::uint32_t raw =
            (static_cast<std::uint32_t>(ownerId) << 16) | static_cast<std::uint32_t>(slot);
        ids_.emplace(key, raw);
        info_.push_back(DynInfo{raw, ownerId, std::string(name)});
        return raw;
    }

    // S1577 (A1/A2) — the ALIAS bind: pre-populate the pair->raw reverse lookup
    // ONLY (no DynInfo, no slot allocation). A later `cold_of(name, owner)` then
    // short-circuits on `ids_` in `mint()` (above) and returns this raw instead
    // of minting a second id. Idempotent for a repeat (same raw).
    void bind(std::string_view name, std::uint16_t ownerId, std::uint32_t raw)
    {
        const std::string key = pair_key(ownerId, name);
        const auto it = ids_.find(key);
        if (it != ids_.end())
        {
            if (it->second != raw)
            {
                throw std::logic_error(
                    "PropertyId alias bind conflict: (name, owner) already bound to a "
                    "different id (a cold_of preceded register_alias)");
            }
            return;
        }
        ids_.emplace(key, raw);
    }

    [[nodiscard]] bool conflicts(std::string_view name, std::uint16_t ownerId,
                                 std::uint32_t raw) const
    {
        const std::string key = pair_key(ownerId, name);
        const auto it = ids_.find(key);
        return it != ids_.end() && it->second != raw;
    }

    [[nodiscard]] const std::string* name_of(std::uint32_t raw) const
    {
        for (const DynInfo& d : info_)
        {
            if (d.raw == raw)
            {
                return &d.name;
            }
        }
        return nullptr;
    }

private:
    std::unordered_map<std::string, std::uint32_t> ids_;
    std::unordered_map<std::uint16_t, std::uint16_t> nextSlots_;
    std::vector<DynInfo>                           info_;
};

MintRegistry& mint_registry() noexcept
{
    static MintRegistry registry;
    return registry;
}

// ---------------------------------------------------------------------------
// Owner-map lookups (cold, generated single authority).
// ---------------------------------------------------------------------------
const OwnerNameRow* owner_by_name(std::string_view owner) noexcept
{
    std::size_t lo = 0;
    std::size_t hi = kOwnerByNameSize;
    while (lo < hi)
    {
        const std::size_t mid = lo + (hi - lo) / 2;
        const int cmp = owner.compare(kOwnerByName[mid].name);
        if (cmp == 0)
        {
            return &kOwnerByName[mid];
        }
        if (cmp < 0)
        {
            hi = mid;
        }
        else
        {
            lo = mid + 1;
        }
    }
    return nullptr;
}

const OwnerIdRow* owner_by_id(std::uint16_t id) noexcept
{
    std::size_t lo = 0;
    std::size_t hi = kOwnerByIdSize;
    while (lo < hi)
    {
        const std::size_t mid = lo + (hi - lo) / 2;
        if (kOwnerById[mid].id == id)
        {
            return &kOwnerById[mid];
        }
        if (id < kOwnerById[mid].id)
        {
            hi = mid;
        }
        else
        {
            lo = mid + 1;
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// Table lookup helpers.
// ---------------------------------------------------------------------------
std::uint32_t lookup_name(std::string_view name, std::uint16_t owner) noexcept
{
    std::size_t lo = 0;
    std::size_t hi = kNameTableSize;
    while (lo < hi)
    {
        const std::size_t mid = lo + (hi - lo) / 2;
        const NameRow& row = kNameTable[mid];
        int cmp = name.compare(row.name);
        if (cmp == 0)
        {
            cmp = (owner < row.owner) ? -1 : (owner > row.owner ? 1 : 0);
        }
        if (cmp == 0)
        {
            return row.raw;
        }
        if (cmp < 0)
        {
            hi = mid;
        }
        else
        {
            lo = mid + 1;
        }
    }
    return PropertyId::kInvalid;
}

const InfoRow* lookup_raw(std::uint32_t raw) noexcept
{
    std::size_t lo = 0;
    std::size_t hi = kInfoTableSize;
    while (lo < hi)
    {
        const std::size_t mid = lo + (hi - lo) / 2;
        if (kInfoTable[mid].raw == raw)
        {
            return &kInfoTable[mid];
        }
        if (raw < kInfoTable[mid].raw)
        {
            hi = mid;
        }
        else
        {
            lo = mid + 1;
        }
    }
    return nullptr;
}

std::string raw_placeholder(std::uint32_t raw)
{
    static const char* kHex = "0123456789ABCDEF";
    std::string out = "<unknown:0x";
    for (int shift = 28; shift >= 0; shift -= 4)
    {
        out.push_back(kHex[(raw >> shift) & 0xFu]);
    }
    out += ">";
    return out;
}

} // namespace

// ---------------------------------------------------------------------------
// THE OWNER-AXIS BOUNDARY.
// ---------------------------------------------------------------------------
OwnerID owner_id_of(std::string_view owner)
{
    // S1578_1: FAIL CLOSED. S1578_7: the encode itself is the CODEC's (one
    // binary search, one authority) -- this function only adds the policy that an
    // unknown owner THROWS here rather than reading as "not found". The EMPTY
    // owner stays a real, stable key ("no explicit owner") mapping to the
    // reserved `kEmptyOwnerId`; the codec owns that rule too.
    if (const std::optional<OwnerID> id = codec::owner_id(owner))
    {
        return *id;
    }
    std::string msg = "owner_id_of: unknown owner '";
    msg.append(owner);
    msg += "' (not in the owner manifest — fail closed, never mint)";
    throw PropertyNotFound(msg.c_str());
}

std::optional<OwnerID> find_owner_id(std::string_view owner) noexcept
{
    // S1578_7: non-throwing policy over the SAME codec encode.
    return codec::owner_id(owner);
}

std::string_view owner_name_of(OwnerID owner) noexcept
{
    // S1578_7: the codec's decode (the ONLY OwnerID -> name table).
    return codec::owner_name(owner);
}

// ---------------------------------------------------------------------------
// S1577 (A1/A2) — the runtime ALIAS seam (declared in PropertyId.h's
// vaml::detail). The ONLY writer is PropertyRegistry::register_alias; the reads
// are the atomicity pre-check.
// ---------------------------------------------------------------------------
void detail::bind_alias_id(std::string_view name, OwnerID owner, PropertyId id)
{
    mint_registry().bind(name, owner.value(), id.raw());
}

bool detail::alias_bind_conflicts(std::string_view name, OwnerID owner,
                                  PropertyId id) noexcept
{
    return mint_registry().conflicts(name, owner.value(), id.raw());
}

// ---------------------------------------------------------------------------
// The COLD seam.
// ---------------------------------------------------------------------------
PropertyId PropertyId::cold_of(std::string_view name, OwnerID owner)
{
    // S1578_7: the ENCODE is the codec's (the manifest table). A miss falls
    // through to the process-stable runtime SLOT mint -- which is deliberately
    // NOT the codec's business: the codec is a pure build-time table that never
    // mints and never mutates.
    if (const std::optional<PropertyId> found = codec::property_id(name, owner))
    {
        return *found;
    }
    return PropertyId(mint_registry().mint(name, owner.value()));
}

PropertyId PropertyId::find(std::string_view name, OwnerID owner) noexcept
{
    // S1578_7: table lookup only (the codec's encode); `kInvalid` on a miss.
    return codec::property_id(name, owner).value_or(PropertyId{});
}

std::string PropertyId::diagnostic_name(PropertyId id)
{
    if (!id.valid())
    {
        return std::string("<invalid>");
    }
    // S1578_7: the DECODE is the codec's (a manifest row, or the minted pair's
    // numeric owner + stored name). The std::string here is the diagnostics
    // allocation, nothing more.
    if (const std::optional<codec::PropertyNames> names = codec::property_names(id))
    {
        return std::string(names->name);
    }
    return raw_placeholder(id.raw());
}

std::string PropertyId::diagnostic_owner(PropertyId id)
{
    if (!id.valid())
    {
        return std::string("<invalid>");
    }
    // S1578_7: same single decode. A MINTED pair stores its owner NUMERICALLY, so
    // the codec projects `owner_name(id.owner())`; an id that is neither manifest
    // nor minted keeps the raw placeholder (never a throw).
    if (const std::optional<codec::PropertyNames> names = codec::property_names(id))
    {
        return std::string(names->owner);
    }
    return raw_placeholder(id.raw());
}

// ---------------------------------------------------------------------------
// S1578_7 (D1b-7) — THE CODEC: the ONE name <-> number source.
//
// Every function here is a pure read of the SAME emitted tables the identity
// seam above uses (`kNameTable` / `kInfoTable` / `kOwnerByName` / `kOwnerById`).
// There is exactly ONE binary search per domain — the seams above now CALL this
// codec rather than searching again, so the decode/encode cannot drift from the
// identity path (a gate proves agreement, a test proves round-trip).
//
// COLD + ZERO-ALLOC: no `std::string`, no allocation, no lock, no mutable state.
// The codec NEVER mints: a pair the manifest does not carry is `std::nullopt`
// (the encoder/decoder treats that as "not a known property", which is the load
// path's error, not the codec's decision).
// ---------------------------------------------------------------------------
namespace codec {

std::optional<OwnerID> owner_id(std::string_view owner) noexcept
{
    // The EMPTY owner is a live ordered key (S1578_1): "no explicit owner" has a
    // stable numeric identity, so it ENCODES successfully.
    if (owner.empty())
    {
        return OwnerID{kEmptyOwnerId};
    }
    if (const OwnerNameRow* row = owner_by_name(owner))
    {
        return OwnerID{row->id};
    }
    return std::nullopt; // never minted: a minted owner is a phantom
}

std::string_view owner_name(OwnerID owner) noexcept
{
    if (owner.value() == kEmptyOwnerId)
    {
        return std::string_view();
    }
    if (const OwnerIdRow* row = owner_by_id(owner.value()))
    {
        return row->name;
    }
    return std::string_view("<unknown-owner>");
}

std::optional<OwnerID> type_id(std::string_view type) noexcept
{
    // Domain 3 IS domain 1: a VAML object type is a declaring owner (WPF
    // `Type`), modelled as `OwnerID`. One table, no second authority.
    return owner_id(type);
}

std::string_view type_name(OwnerID type) noexcept
{
    return owner_name(type);
}

std::optional<PropertyId> property_id(std::string_view name, OwnerID owner) noexcept
{
    const std::uint32_t raw = lookup_name(name, owner.value());
    if (raw == PropertyId::kInvalid)
    {
        return std::nullopt;
    }
    // Recompose through the public composer: the emitted raw IS
    // `make(ObjectID{slot}, OwnerID{owner})` by construction.
    return PropertyId::make(ObjectID{static_cast<std::uint16_t>(raw & 0xFFFFu)},
                            OwnerID{static_cast<std::uint16_t>(raw >> 16)});
}

std::optional<PropertyId> property_id_dotted(std::string_view dotted) noexcept
{
    // The canonical VAML text form is `Owner.Name` (exactly what
    // `DependencyProperty::describe()` emits). Property names are identifiers and
    // owner names carry no '.', so the FIRST '.' is THE separator.
    const std::size_t dot = dotted.find('.');
    if (dot == std::string_view::npos || dot == 0 || dot + 1 >= dotted.size())
    {
        return std::nullopt;
    }
    const std::optional<OwnerID> owner = owner_id(dotted.substr(0, dot));
    if (!owner)
    {
        return std::nullopt;
    }
    return property_id(dotted.substr(dot + 1), *owner);
}

std::optional<PropertyNames> property_names(PropertyId id) noexcept
{
    if (!id.valid())
    {
        return std::nullopt;
    }
    if (const InfoRow* row = lookup_raw(id.raw()))
    {
        return PropertyNames{row->owner, row->name};
    }
    // A MINTED pair: its name is stored (cold, by the mint), its owner is numeric
    // and projects through the same owner table. Decoding reports the pair the id
    // was minted for -- which is the DECLARER's pair for an alias (one id, many
    // owners; WPF `OwnerType`/`Name` belong to the declarer).
    if (const std::string* minted = mint_registry().name_of(id.raw()))
    {
        return PropertyNames{owner_name(id.owner()), std::string_view(*minted)};
    }
    return std::nullopt;
}

std::size_t owner_pair_count() noexcept
{
    return kOwnerByNameSize;
}

std::size_t property_pair_count() noexcept
{
    return kNameTableSize;
}

OwnerPair owner_pair_at(std::size_t index) noexcept
{
    const OwnerNameRow& row = kOwnerByName[index];
    return OwnerPair{row.name, OwnerID{row.id}};
}

PropertyPair property_pair_at(std::size_t index) noexcept
{
    const NameRow& row = kNameTable[index];
    return PropertyPair{row.name, OwnerID{row.owner},
                        PropertyId::make(ObjectID{static_cast<std::uint16_t>(row.raw & 0xFFFFu)},
                                         OwnerID{static_cast<std::uint16_t>(row.raw >> 16)})};
}

} // namespace codec

} // namespace vaml
