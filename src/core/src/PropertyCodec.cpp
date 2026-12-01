#include "vaml/core/PropertyId.h"

#include "vaml/core/PropertyCodec.h"    // S1578_7: the ONE name<->number source
#include "vaml/core/PropertyRegistry.h" // PropertyNotFound (the fail-closed throw type)
#include "vaml/core/DependencyProperty.h" // S1582: resolve_for_element -> FromId
#include "vaml/core/generated/OwnerIds.h"

#include <algorithm>
#include <array>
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

// ---------------------------------------------------------------------------
// THE COLD-SEAM MINT (the identity allocator for a pair the build-time tables
// do not carry).
//
// WPF ground truth: a DependencyProperty's identity number is allocated ONCE, in
// its constructor, by `GetUniqueGlobalIndex(dependencyObjectType, name)`
// (DependencyProperty.cs:1050-1064) — the pair `(name, ownerType)` is registered
// into `PropertyFromName` and receives the next free index. WPF has no build-time
// pair table at all; every index is allocated by that one runtime arena.
//
// VAML's authority is the opposite order (the committed manifest is the PRIMARY
// table, S1574), so the arena only handles the RESIDUAL cases WPF handles
// natively:
//   * a pair a TEST or an APP registers at run time on a real owner (fixture
//     properties — `S143_Dp_ThemeColor@S143Owner`, `S1578_6MintedName@S1578_2Declarer`),
//   * a dynamic owner's property in the open band (OwnerIds.h:
//     `[DYNAMIC_BASE, SENTINEL_OWNER)`, S520 11h).
//
// ONE arena, ONE allocator, referenced by BOTH directions of the seam
// (`cold_of` allocates/returns, `property_names` decodes) — never a second
// authority, and never a stored name on the DependencyProperty/PropertyKey.
//
// Slots are allocated from `kMintedObjBase` upward: the committed manifest's
// per-owner slots are small ordinals (the generator's `TEST_BLOCK`/`DYNAMIC_BASE`
// spacing is proven separately), so a minted slot can never collide with a
// committed pair on the SAME owner. Allocation is process-stable: the row is
// append-only for the process lifetime, so the same pair always reads back the
// same id (WPF's `PropertyFromName` is likewise write-once per pair).
// ---------------------------------------------------------------------------
struct MintRow
{
    std::string   name;
    std::uint16_t owner;
    std::uint32_t raw;
};

constexpr std::uint16_t kMintedObjBase = 0x4000u;

std::vector<MintRow>& mint_rows()
{
    // Function-local static: no static-init-order fiasco, process lifetime.
    // Single-threaded registration (ADR-018: no lock added).
    static std::vector<MintRow> rows;
    return rows;
}

const MintRow* mint_lookup_pair(std::string_view name, std::uint16_t owner) noexcept
{
    for (const MintRow& row : mint_rows())
    {
        if (row.owner == owner && row.name == name)
        {
            return &row;
        }
    }
    return nullptr;
}

const MintRow* mint_lookup_raw(std::uint32_t raw) noexcept
{
    for (const MintRow& row : mint_rows())
    {
        if (row.raw == raw)
        {
            return &row;
        }
    }
    return nullptr;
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
    // S1582_1'(d): the EXACT owner-identity seam. `codec::owner_id` resolves the
    // merged forward map, which now ALSO carries the 134 owner-LESS class roots
    // (S1582_1'(a)) FORWARDED to their nearest DP-owner ancestor. That forward is
    // the RESOLVER's geometry (`codec::resolve_attribute` walks `parent_of`), NOT
    // an exact identity: `owner_name` of a class-root id is its ANCESTOR, so an
    // exact lookup must reject it. WPF keeps these two operations distinct --
    // `PropertyFromName[(name, ownerType)]` is an EXACT composite key that only a
    // real DECLARING owner populates (it never collapses a type to its BaseType);
    // the BaseType collapse is `FromName`'s walk alone. Requiring the id to
    // canonically name the queried owner keeps `TryGet(name, owner)` exact (a
    // concrete-owner duplicate stays absent) and keeps registration fail-closed on
    // a non-owner, while leaving the permissive `codec::owner_id` for the resolver.
    if (const std::optional<OwnerID> id = codec::owner_id(owner))
    {
        if (codec::owner_name(*id) == owner)
        {
            return *id;
        }
    }
    std::string msg = "owner_id_of: unknown owner '";
    msg.append(owner);
    msg += "' (not in the owner manifest — fail closed, never mint)";
    throw PropertyNotFound(msg.c_str());
}

std::optional<OwnerID> find_owner_id(std::string_view owner) noexcept
{
    // S1582_1'(d): EXACT identity over the codec encode -- a class-root alias (a
    // name whose id canonically names its ancestor) is NOT an exact owner, so it
    // reads as "no such owner" (TryGet then returns nullptr) instead of a silent
    // BaseType collapse. Pre-S1582_1'(a) these names were absent from the map
    // entirely, so this documents and preserves that exact-lookup contract now
    // that the class roots live in the (resolution) forward map.
    const std::optional<OwnerID> id = codec::owner_id(owner);
    if (id && codec::owner_name(*id) == owner)
    {
        return id;
    }
    return std::nullopt;
}

std::string_view owner_name_of(OwnerID owner) noexcept
{
    // S1578_7: the codec's decode (the ONLY OwnerID -> name table).
    return codec::owner_name(owner);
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

namespace {

// A chain step count no real hierarchy reaches (the deepest generated chain is
// `RichTextBox -> TextBoxBase -> Control -> FrameworkElement -> UIElement`).
// `parent_of` is proven terminating, so this is a defensive bound only — it makes
// a future hand-mangled table loop-free instead of a hang.
constexpr int kMaxOwnerChainSteps = 64;

} // namespace

std::optional<PropertyId> resolve_attribute(std::string_view name,
                                            OwnerID elementType) noexcept
{
    OwnerID owner = elementType;
    for (int step = 0; step < kMaxOwnerChainSteps; ++step)
    {
        // WPF `FromName` step: the pair on THIS owner type (declarer or alias).
        if (const std::optional<PropertyId> hit = alias_property_id(name, owner))
        {
            return hit;
        }
        // S1582: runtime-registered DPs (AddOwner at runtime / test fixtures) live
        // in the PropertyRegistry, not the committed table - consult it too so the
        // numeric walk sees them (WPF FromName is a runtime map).
        if (const PropertyKey* key = PropertyRegistry::global().try_find(name, owner))
        {
            return key->id();
        }
        // ... then the BaseType step. PARENT_OF_ROOT is DependencyObject, which
        // is not a live OwnerID (no DP is registered on it — every `Register`
        // names a real declaring type), so the walk ends here.
        const std::uint16_t parent = parent_of(owner.value());
        if (parent == PARENT_OF_ROOT)
        {
            return std::nullopt;
        }
        owner = OwnerID{parent};
    }
    return std::nullopt;
}

std::optional<PropertyId> resolve_dotted(std::string_view dotted) noexcept
{
    // The AUTHORED `Owner.Name` form. Split at the LAST '.': a property name is an
    // identifier (never contains '.'), while an owner LABEL may legitimately
    // carry dots at the text edge (`S363_Owner.S363DataMatch`, `Other.Owner` are
    // real owners in the emitted forward map), so the first '.' would mis-split
    // such a key into an unknown owner.
    const std::size_t dot = dotted.rfind('.');
    if (dot == std::string_view::npos || dot == 0 || dot + 1 >= dotted.size())
    {
        return std::nullopt;
    }
    // The stated owner is a TYPE label: `owner_id` covers every graph class,
    // including the owner-less class roots (which forward to their nearest
    // DP-owner ancestor). An unknown label is not a type — never minted.
    const std::optional<OwnerID> owner = owner_id(dotted.substr(0, dot));
    if (!owner)
    {
        return std::nullopt;
    }
    // The stated owner's own pair first, then its BaseType chain — the same WPF
    // `FromName` walk a bare key gets, which is what makes `RadioButton.IsChecked`
    // resolve the ToggleButton-declared `IsChecked` (the honest base-owner
    // registration) instead of demanding a per-control duplicate.
    return resolve_attribute(dotted.substr(dot + 1), *owner);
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
    // S1582: a pair that was ALLOCATED at the cold seam (not a committed manifest
    // row) decodes through the SAME arena that allocated it, so the name axis has
    // exactly one source whether the pair is committed or minted.
    if (const MintRow* minted = mint_lookup_raw(id.raw()))
    {
        return PropertyNames{owner_name(OwnerID{minted->owner}), minted->name};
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

std::string diagnostic_owner(PropertyId id)
{
    // An invalid id carries NO owner: the cold text edge says so explicitly
    // rather than decoding id 0 to whatever owner that happens to be.
    if (!id.valid())
    {
        return std::string("<invalid>");
    }
    return std::string(owner_name(id.owner()));
}
std::string diagnostic_name(PropertyId id)
{
    if (!id.valid())
    {
        return std::string("<invalid>");
    }
    // A VALID id that no name table can decode (a raw composed outside the
    // manifest and outside the mint arena) must not yield an EMPTY segment: every
    // caller renders `diagnostic_owner(id) + "." + diagnostic_name(id)`, so ""
    // produced the lying text `Owner.` -- a fabricated trailing dot. WPF always
    // has `_name` (DependencyProperty.cs:1122) so this state cannot exist there;
    // here it is an explicit placeholder, never a silent empty half.
    const std::optional<PropertyNames> names = property_names(id);
    return names ? std::string(names->name) : std::string("<unmapped>");
}
} // namespace codec

} // namespace vaml

namespace vaml {
namespace {

struct AliasRow
{
    const char*   name;
    std::uint16_t secondary;
    std::uint32_t declarerRaw;
};

#include "vaml/core/generated/PropertyIdAliasTable.inc"

constexpr std::size_t kAliasCount = kAliasPairs.size();

const AliasRow* lookup_alias(std::string_view name, std::uint16_t owner) noexcept
{
    std::size_t lo = 0;
    std::size_t hi = kAliasCount;
    while (lo < hi)
    {
        const std::size_t mid = lo + (hi - lo) / 2;
        const AliasRow& row = kAliasPairs[mid];
        int cmp = name.compare(row.name);
        if (cmp == 0)
        {
            cmp = (owner < row.secondary) ? -1 : (owner > row.secondary ? 1 : 0);
        }
        if (cmp == 0)
        {
            return &row;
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

} // namespace

namespace codec {

std::optional<PropertyId> alias_property_id(std::string_view name,
                                            OwnerID secondary) noexcept
{
    // (1) the COMMITTED MANIFEST first: a declarer's own pair is not an alias.
    if (const std::optional<PropertyId> direct = property_id(name, secondary))
    {
        return direct;
    }
    // (2) the COMMITTED ADDOWNER TABLE: the alias pair shares its declarer's id.
    if (const AliasRow* row = lookup_alias(name, secondary.value()))
    {
        return PropertyId::make(
            ObjectID{static_cast<std::uint16_t>(row->declarerRaw & 0xFFFFu)},
            OwnerID{static_cast<std::uint16_t>(row->declarerRaw >> 16)});
    }
    return std::nullopt;
}

std::size_t alias_pair_count() noexcept
{
    return kAliasCount;
}

AliasPair alias_pair_at(std::size_t index) noexcept
{
    const AliasRow& row = kAliasPairs[index];
    return AliasPair{row.name, OwnerID{row.secondary},
                     PropertyId::make(ObjectID{static_cast<std::uint16_t>(row.declarerRaw & 0xFFFFu)},
                                      OwnerID{static_cast<std::uint16_t>(row.declarerRaw >> 16)})};
}

// S1582: the relocated WPF `DependencyProperty.FromName` cold resolver. Dotted
// `Owner.Name` -> resolve_dotted; bare -> resolve_attribute over the element
// type's real ancestry. Returns the numeric identity's DP (or nullptr), never
// mints, never invents an owner.
const DependencyProperty* resolve_for_element(std::string_view name,
                                             std::string_view elementTypeName) noexcept
{
    std::optional<PropertyId> nid;
    if (name.find('.') != std::string_view::npos)
    {
        nid = resolve_dotted(name);
    }
    else if (const std::optional<OwnerID> oid = owner_id(elementTypeName))
    {
        nid = resolve_attribute(name, *oid);
    }
    if (nid)
    {
        return DependencyProperty::FromId(*nid);
    }
    return nullptr;
}

PropertyId cold_of(std::string_view name, OwnerID owner)
{
    // (1) the COMMITTED tables: the manifest pair, else a committed AddOwner
    //     alias row (which resolves to its DECLARER's id).
    if (const std::optional<PropertyId> id = alias_property_id(name, owner))
    {
        return *id;
    }
    // (2) the RUNTIME registry: WPF's `PropertyFromName` is itself a runtime map
    //     (DependencyProperty.cs:1169) that AddOwner/Register populate, so a pair
    //     registered at run time (a fixture, an app DP, a runtime AddOwner alias)
    //     resolves here and NEVER mints a second id.
    if (const PropertyKey* key = PropertyRegistry::global().try_find(name, owner))
    {
        return key->id();
    }
    // (3) the COLD-SEAM MINT: the residual case WPF handles natively in the DP
    //     constructor (`GetUniqueGlobalIndex`, :1050-1064) — a pair no table
    //     carries yet. Process-stable + idempotent (`mint_lookup_pair` above).
    if (const MintRow* existing = mint_lookup_pair(name, owner.value()))
    {
        return PropertyId::make(ObjectID{static_cast<std::uint16_t>(existing->raw & 0xFFFFu)},
                                OwnerID{static_cast<std::uint16_t>(existing->raw >> 16)});
    }
    std::vector<MintRow>& rows = mint_rows();
    // The next free slot for this owner: walk the arena backwards for the last
    // slot handed out to THIS owner and take the next ordinal.
    std::uint32_t slot = kMintedObjBase;
    for (const MintRow& row : rows)
    {
        if ((row.raw >> 16) == owner.value())
        {
            const std::uint32_t used = (row.raw & 0xFFFFu) + 1u;
            if (used > slot)
            {
                slot = used;
            }
        }
    }
    // HARD OVERFLOW GATE -- WPF parity, not a defensive extra. WPF's id is a
    // monotonic counter bounded by the flag field and it THROWS when exhausted:
    //   DependencyProperty.cs:1099-1108
    //     if (GlobalIndexCount >= (int)Flags.GlobalIndexMask)  // 0xFFFF
    //         throw new InvalidOperationException(SR.TooManyDependencyProperties);
    // `minted_id` is the one place that bound is enforced (see its contract); it
    // runs BEFORE the arena row is appended so an exhausted space records nothing
    // (no phantom half-written pair).
    const PropertyId id = minted_id(owner, slot);
    rows.push_back(MintRow{std::string(name), owner.value(), id.raw()});
    return id;
}

PropertyId find(std::string_view name, OwnerID owner) noexcept
{
    // WPF `PropertyFromName[(name, ownerType)]` -- the manifest pair, else the
    // committed AddOwner alias row (a secondary resolves to its DECLARER's id).
    // No BaseType walk: that is `resolve_attribute`'s job.
    const std::optional<PropertyId> id = alias_property_id(name, owner);
    return id ? *id : PropertyId{};
}

// S1582 (D6): the minted-id COMPOSER + the one overflow bound.
// WPF ground truth: `GetUniqueGlobalIndex` (DependencyProperty.cs:1090-1110)
// mints a monotonic counter and THROWS at `Flags.GlobalIndexMask` (0xFFFF). The
// slot is this port's low-16-bit `GlobalIndexCount`; the owner occupies the high
// 16 bits, so pair uniqueness holds either way (WPF uses one global counter, we
// partition it per owner -- equivalent, given the composite raw id).
PropertyId minted_id(OwnerID owner, std::uint32_t slot)
{
    if (slot > 0xFFFFu)
    {
        throw std::overflow_error(
            "VamlPOC property id space exhausted: minted slot under owner " +
            std::to_string(owner.value()) +
            " exceeds 0xFFFF (WPF TooManyDependencyProperties, DependencyProperty.cs:1099)");
    }
    return PropertyId::make(ObjectID{static_cast<std::uint16_t>(slot)}, owner);
}

} // namespace codec
} // namespace vaml
