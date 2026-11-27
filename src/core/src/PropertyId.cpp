// VAML PropertyId — the COLD seam implementation (S1574, dep:S1573_1).
//
// Every definition here is COLD: the build-time `name <-> id` table lookup at
// the registration / parse seam, the process-stable dynamic mint for a pair the
// manifest does not carry, and the `id -> info` diagnostics lookup. The hot
// store path (DependencyObject::Store) never reaches this translation unit.
//
// ADR-018: ZERO locks. The table is read-only after static init; the mint
// registry is single-threaded by the same affinity contract every other
// registration surface obeys (PropertyRegistry::global, DependencyProperty)
// — a cross-thread registration is already out of contract.

#include "vaml/core/PropertyId.h"

#include "vaml/core/generated/OwnerIds.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace vaml {
namespace {

// ---------------------------------------------------------------------------
// The build-time static tables (generated from the committed manifest).
// ---------------------------------------------------------------------------
struct NameRow
{
    const char*   name;
    const char*   owner;
    std::uint32_t raw;
};

// Sorted by (name, owner) — see PropertyIdNameTable.inc's emitter.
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

// ---------------------------------------------------------------------------
// Manifest-owner lookups (cold): a minted pair must reuse its DECLARING owner's
// manifest id, never invent one. Inventing one would make a minted pair's owner
// field unrelated to `OwnerIDS` (the phantom-owner class), and would burn a fresh
// 16-bit owner id per unregistered pair.
// ---------------------------------------------------------------------------
bool known_owner_id(std::string_view owner, std::uint16_t* out) noexcept
{
    for (std::size_t i = 0; i < kInfoTableSize; ++i)
    {
        if (owner == kInfoTable[i].owner)
        {
            *out = static_cast<std::uint16_t>(kInfoTable[i].raw >> 16);
            return true;
        }
    }
    return false;
}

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
// Process-stable, not build-stable: an unregistered pair gets the next id in
// the open band [DYNAMIC_BASE, SENTINEL_OWNER), so repeated `cold_of` calls with
// the same (name, owner) return the SAME id for the whole process. Owner ids are
// allocated first-come in the same band. A manifest-bypassing 11h owner therefore
// lands in the SAME band by construction — which is exactly why the S520
// contract requires 11h owners to go through the manifest (a static id and a
// dynamic id would otherwise be able to collide).
class MintRegistry
{
private:
    struct DynInfo
    {
        std::uint32_t raw;
        std::string   owner;
        std::string   name;
    };

public:
    [[nodiscard]] std::uint32_t mint(std::string_view name, std::string_view owner)
    {
        // The map key folds the pair with a separator that cannot appear in
        // either field (a NUL), so `(owner, name)` stays distinct from any other
        // pair — the (name, ownerType) identity, preserved in the mint.
        const std::string key = std::string(owner) + '\0' + std::string(name);
        const std::string ownerKey = std::string(owner);

        const auto it = ids_.find(key);
        if (it != ids_.end())
        {
            return it->second;
        }

        std::uint16_t ownerId = 0;
        const auto ownerIt = ownerIds_.find(ownerKey);
        if (ownerIt != ownerIds_.end())
        {
            ownerId = ownerIt->second;
        }
        else if (known_owner_id(ownerKey, &ownerId))
        {
            // A KNOWN declaring owner keeps its manifest owner id — a minted pair
            // is owned by the real class, never by a fabricated one.
            ownerIds_.emplace(ownerKey, ownerId);
        }
        else
        {
            ownerId = nextOwnerId_;
            ++nextOwnerId_;
            ownerIds_.emplace(ownerKey, ownerId);
        }

        std::uint16_t slot = 0;
        const auto slotIt = nextSlots_.find(ownerKey);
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
            nextSlots_.emplace(ownerKey, static_cast<std::uint16_t>(slot + 1));
        }

        const std::uint32_t raw =
            (static_cast<std::uint32_t>(ownerId) << 16) | static_cast<std::uint32_t>(slot);
        ids_.emplace(key, raw);
        info_.push_back(DynInfo{raw, ownerKey, std::string(name)});
        return raw;
    }

    // S1577 (A1/A2) — the ALIAS bind: pre-populate the pair->raw reverse lookup
    // ONLY (no DynInfo, no owner/slot allocation). A later `cold_of(name, owner)`
    // then short-circuits on `ids_` in `mint()` (above) and returns this raw
    // instead of minting a second id. Idempotent for a repeat (same raw).
    void bind(std::string_view name, std::string_view owner, std::uint32_t raw)
    {
        const std::string key = std::string(owner) + '\0' + std::string(name);
        const auto it = ids_.find(key);
        if (it != ids_.end())
        {
            // Equal -> idempotent no-op; different -> caller violated the
            // atomicity pre-check (alias_bind_conflicts) — surface, never
            // silently overwrite.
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

    // S1577 (A1) — the read-only conflict probe for register_alias' phase-1
    // (validate-before-mutate). true when the pair is already bound to a
    // DIFFERENT raw than `raw`.
    [[nodiscard]] bool conflicts(std::string_view name, std::string_view owner,
                                 std::uint32_t raw) const
    {
        const std::string key = std::string(owner) + '\0' + std::string(name);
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

    [[nodiscard]] const std::string* owner_of(std::uint32_t raw) const
    {
        for (const DynInfo& d : info_)
        {
            if (d.raw == raw)
            {
                return &d.owner;
            }
        }
        return nullptr;
    }

private:
    std::unordered_map<std::string, std::uint32_t> ids_;
    std::unordered_map<std::string, std::uint16_t> ownerIds_;
    std::unordered_map<std::string, std::uint16_t> nextSlots_;
    std::vector<DynInfo>                          info_;
    std::uint16_t nextOwnerId_ = DYNAMIC_BASE;
};

MintRegistry& mint_registry() noexcept
{
    static MintRegistry registry;
    return registry;
}

} // namespace

// S1577 (A1/A2) — the runtime ALIAS seam (declared in PropertyId.h's
// vaml::detail). The ONLY writer is PropertyRegistry::register_alias; the reads
// are the atomicity pre-check. See the header block for the A1/A2 contracts.
void detail::bind_alias_id(std::string_view name, std::string_view owner, PropertyId id)
{
    mint_registry().bind(name, owner, id.raw());
}

bool detail::alias_bind_conflicts(std::string_view name, std::string_view owner,
                                  PropertyId id) noexcept
{
    return mint_registry().conflicts(name, owner, id.raw());
}

namespace {

// ---------------------------------------------------------------------------
// Table lookup helpers.
// ---------------------------------------------------------------------------
std::uint32_t lookup_name(std::string_view name, std::string_view owner) noexcept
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
            cmp = owner.compare(row.owner);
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

PropertyId PropertyId::cold_of(std::string_view name, std::string_view owner)
{
    const std::uint32_t found = lookup_name(name, owner);
    if (found != kInvalid)
    {
        return PropertyId(found);
    }
    return PropertyId(mint_registry().mint(name, owner));
}

PropertyId PropertyId::find(std::string_view name, std::string_view owner) noexcept
{
    return PropertyId(lookup_name(name, owner));
}

std::string PropertyId::diagnostic_name(PropertyId id)
{
    if (!id.valid())
    {
        return std::string("<invalid>");
    }
    if (const InfoRow* row = lookup_raw(id.raw()))
    {
        return std::string(row->name);
    }
    if (const std::string* minted = mint_registry().name_of(id.raw()))
    {
        return *minted;
    }
    return raw_placeholder(id.raw());
}

std::string PropertyId::diagnostic_owner(PropertyId id)
{
    if (!id.valid())
    {
        return std::string("<invalid>");
    }
    if (const InfoRow* row = lookup_raw(id.raw()))
    {
        return std::string(row->owner);
    }
    if (const std::string* minted = mint_registry().owner_of(id.raw()))
    {
        return *minted;
    }
    return raw_placeholder(id.raw());
}

} // namespace vaml
