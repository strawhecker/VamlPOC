// VAML PropertyCodec -- the ALIAS domain (S1579, dep:S1578_6).
//
// WHY THIS TRANSLATION UNIT EXISTS AT ALL
//   The alias lookup must live in the CODEC layer, not in the `PropertyId` seam:
//   `PropertyId::cold_of -> codec::property_id` is a DOWNWARD call (the codec is
//   the lower layer), so the codec may never reach up into `PropertyId.cpp`.
//   Putting `lookup_alias` here keeps the direction downward and keeps the probe
//   file-local (no header declaration `->` exactly two textual references: the
//   definition and its one call inside `codec::alias_property_id`).
//
// WHAT IT IS
//   `(name, secondaryOwner)` -> the DECLARER's raw id, read from the committed
//   `PropertyIdAliasTable.inc` that `tools/property_id_gen.py --emit` produced
//   from `src/core/generated/property_id_addowner.tsv` by the SAME assignment
//   that emitted the ordered anchors and the runtime AddOwner binding table.
//
// WPF GROUND TRUTH (E:\GitRepos\wpf DependencyProperty.cs)
//   * `AddOwner(Type, PropertyMetadata)` :742-772 -- one DependencyProperty,
//     many (name, ownerType) pairs, ONE id.
//   * `FromNameKey(string name, Type ownerType)` :1022-1046 -- the identity is
//     the composite pair, so the alias pair resolves on its own terms.
//   * `GetUniqueGlobalIndex` :1050-1064 -- one index per DP, so an alias
//     contributes NO slot and NO second id (hence no `Slot` enum entry).
//
// COLD + ZERO-ALLOC: a `constexpr` sorted table + binary search, `std::optional`
// / `std::string_view` only, no owned string, no allocation, no mutable state,
// no lock (ADR-018). It NEVER mints: an unknown pair is `std::nullopt` and the
// caller (`PropertyId::cold_of`) decides whether to mint.

#include "vaml/core/PropertyCodec.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace vaml {
namespace {

// ONE emitted alias row: the pair's NAME + the SECONDARY owner's numeric id, and
// the DECLARER's raw id (which IS this pair's PropertyId -- one id, many pairs).
struct AliasRow
{
    const char*   name;
    std::uint16_t secondary;
    std::uint32_t declarerRaw;
};

// Emitted by `property_id_gen.py --emit`; sorted by (name, secondary owner id).
// A zero-row table is a legal zero-length `std::array` (no sentinel row, so the
// `census == input rows` gate stays exact).
#include "vaml/core/generated/PropertyIdAliasTable.inc"

constexpr std::size_t kAliasCount = kAliasPairs.size();

// FILE-LOCAL by design: no header declares it, so the only two textual
// references in the tree are this definition and its call below.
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
    //     Nothing is minted here -- `property_id` is a pure table lookup.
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

} // namespace codec
} // namespace vaml
