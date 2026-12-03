// S1575 (dep:S1574) — D3 REFACTOR GATE(11df): THE HOLDS-PIN (core half).
//
// This TU is the EXPLICIT PIN of the 11s composite identity that the S1574
// numeric rewire must never silently regress. It pins, against the LIVE
// emitted constants + the cold seam, the FOUR HOLDS the S1575 token names:
//
//   1. COMPOSITE IDENTITY — FrameworkElement::Width vs Icon::Width vs
//      StickyNote::Width are THREE DISTINCT raw ids (same name "Width", three
//      declaring owners). Proven compile-time (raw inequality) + runtime
//      (diagnostic_name / diagnostic_owner recover the exact (name, owner)).
//   2. THE (name, ownerType) PAIR-KEYED IDENTITY AUTHORITY — the cold seam
//      (`find` / `cold_of`) resolves the numeric id from the composite pair and
//      NEVER cross-resolves same-name/different-owner; each pair maps to its
//      own emitted constant.
//   3. THE OwnerIDS OPEN-SPACE INVARIANT — `OwnerIDS` is an OPEN 16-bit space:
//      a label above `Count` (in [TEST_BLOCK, DYNAMIC_BASE) or the dynamic band
//      [DYNAMIC_BASE, SENTINEL_OWNER)) is still a LEGAL owner id; there is no
//      exhaustive switch / no unbounded owner-indexed table that could reject a
//      future owner. `Count` is the sentinel; the static_asserts hold.
//   4. THE SENTINEL / ID RESERVATION — `kInvalid == 0xFFFFFFFF` is unique (the
//      sentinel owner 0xFFFF is never a live owner); a default PropertyId is the
//      invalid token; the live (slot 0, owner 0) pair is NOT kInvalid; the
//      dynamic-mint band sits strictly above DYNAMIC_BASE.
//
// The S2-text <-> S7-compiled parity half of the HOLDS-pin (the S288
// DualPathParity assertion that the three same-name/different-owner Widths
// resolve IDENTICALLY on both readers) lives in
// test/unit/DualPathParity_s1575_test.cpp (vaml-tools-tests, which links both
// readers). THIS file is the reader-independent identity authority pin.
//
// doctest's main comes from smoke_test.cpp.
#include "generated/TestPropertyIds.h"

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include "VamlTestDp.h" // S1582: vaml_test::make_key — the harness's numeric PropertyKey builder
#include <vaml/assert/Shouldly.h>

#include "vaml/core/DependencyObject.h"
#include "vaml/core/PropertyId.h"
#include "vaml/core/PropertyCodec.h"
#include "vaml/core/PropertyKey.h"
#include "vaml/core/Value.h"
#include "vaml/core/generated/OwnerIds.h"

#include <cstdint>
#include <string>

using vaml::DependencyObject;
using vaml::ObjectID;
using vaml::OwnerID;
using vaml::OwnerIDS;
using vaml::PropertyFlags;
using vaml::PropertyId;
using vaml::PropertyKey;
using vaml::PropertyMetadata;
using vaml::Value;
using vaml::ValueType;

namespace {

// The three same-name ("Width") / different-owner ids under pin.
constexpr PropertyId kFeWidth = ::vaml::ids::FrameworkElement::Width; // owner 23
constexpr PropertyId kIconWidth = ::vaml::ids::Icon::Width;           // owner 32
constexpr PropertyId kNoteWidth = ::vaml::ids::StickyNote::Width;     // owner 65

} // namespace

// ---------------------------------------------------------------------------
// 1. COMPOSITE IDENTITY (compile-time): three distinct raw ids for "Width".
// ---------------------------------------------------------------------------
static_assert(kFeWidth != kIconWidth,
              "FrameworkElement::Width and Icon::Width are the SAME name under "
              "DIFFERENT owners and MUST be distinct ids");
static_assert(kIconWidth != kNoteWidth,
              "Icon::Width and StickyNote::Width are the SAME name under "
              "DIFFERENT owners and MUST be distinct ids");
static_assert(kFeWidth != kNoteWidth,
              "FrameworkElement::Width and StickyNote::Width are the SAME name "
              "under DIFFERENT owners and MUST be distinct ids");
static_assert(kFeWidth.owner().value() == 23, "FrameworkElement owner id is 23");
static_assert(kIconWidth.owner().value() == 32, "Icon owner id is 32");
static_assert(kNoteWidth.owner().value() == 65, "StickyNote owner id is 65");

// ---------------------------------------------------------------------------
// 3. OWNERIDS OPEN-SPACE INVARIANT (compile-time): the sentinel + bounds hold.
// ---------------------------------------------------------------------------
static_assert(static_cast<std::uint16_t>(OwnerIDS::Count) == vaml::VAML_LIMIT,
              "OwnerIDS::Count must equal VAML_LIMIT (dense product block)");
static_assert(vaml::TEST_BLOCK >= vaml::VAML_LIMIT,
              "the test band must not overlap the product block");
static_assert(vaml::DYNAMIC_BASE > vaml::MAX_MANIFEST_OWNER_ID,
              "the dynamic band must start above every manifest owner id");
static_assert(vaml::DYNAMIC_BASE >= vaml::TEST_BLOCK,
              "the dynamic band must not overlap the test band");
static_assert(vaml::SENTINEL_OWNER > vaml::DYNAMIC_BASE,
              "the sentinel must sit above the dynamic band");

// ---------------------------------------------------------------------------
// 4. SENTINEL / ID RESERVATION (compile-time).
// ---------------------------------------------------------------------------
static_assert(PropertyId::kInvalid == 0xFFFFFFFFu,
              "kInvalid is the reserved all-ones token");
static_assert((PropertyId::kInvalid >> 16) == vaml::SENTINEL_OWNER,
              "kInvalid is exactly the sentinel owner + slot 0xFFFF");
static_assert(PropertyId{}.raw() == PropertyId::kInvalid,
              "a default PropertyId is the invalid token");
static_assert(PropertyId::make(ObjectID{0}, OwnerID{0}).valid(),
              "the (slot 0, owner 0) pair is LIVE and therefore NOT kInvalid");

// ---------------------------------------------------------------------------
// 1 (runtime). diagnostic_name / diagnostic_owner recover the exact pair.
// ---------------------------------------------------------------------------
TEST_CASE("S1575 HOLDS: the three Width ids are distinct and name/owner recover the pair")
{
    // Distinctness (runtime mirror of the static_asserts above).
    SHOULD(ShouldlyString(kFeWidth).ShouldNotBe(kIconWidth));
    SHOULD(ShouldlyString(kIconWidth).ShouldNotBe(kNoteWidth));
    SHOULD(ShouldlyString(kFeWidth).ShouldNotBe(kNoteWidth));

    // Each id carries the SAME diagnostic name "Width" ...
    SHOULD(ShouldlyString(::vaml::codec::diagnostic_name(kFeWidth))
               .ShouldBe(std::string("Width")));
    SHOULD(ShouldlyString(::vaml::codec::diagnostic_name(kIconWidth))
               .ShouldBe(std::string("Width")));
    SHOULD(ShouldlyString(::vaml::codec::diagnostic_name(kNoteWidth))
               .ShouldBe(std::string("Width")));

    // ... but a DIFFERENT declaring owner (the composite identity).
    SHOULD(ShouldlyString(::vaml::codec::diagnostic_owner(kFeWidth))
               .ShouldBe(std::string("FrameworkElement")));
    SHOULD(ShouldlyString(::vaml::codec::diagnostic_owner(kIconWidth))
               .ShouldBe(std::string("Icon")));
    SHOULD(ShouldlyString(::vaml::codec::diagnostic_owner(kNoteWidth))
               .ShouldBe(std::string("StickyNote")));
}

// ---------------------------------------------------------------------------
// 2. The (name, ownerType) pair-keyed authority: find resolves the pair.
// ---------------------------------------------------------------------------
TEST_CASE("S1575 HOLDS: find(name, owner) resolves each Width to its OWN owner's id")
{
    const PropertyId fe = ::vaml::codec::find("Width", ::vaml::owner_id_of("FrameworkElement"));
    const PropertyId ic = ::vaml::codec::find("Width", ::vaml::owner_id_of("Icon"));
    const PropertyId sn = ::vaml::codec::find("Width", ::vaml::owner_id_of("StickyNote"));

    SHOULD(ShouldlyString(fe).ShouldBe(kFeWidth));
    SHOULD(ShouldlyString(ic).ShouldBe(kIconWidth));
    SHOULD(ShouldlyString(sn).ShouldBe(kNoteWidth));

    // Pair-keyed: the SAME name under three owners yields three distinct ids
    // (no cross-resolve, no name-flatten).
    SHOULD(ShouldlyString(fe).ShouldNotBe(ic));
    SHOULD(ShouldlyString(ic).ShouldNotBe(sn));
    SHOULD(ShouldlyString(fe).ShouldNotBe(sn));

    // cold_of (the registration/parse seam) resolves the SAME assigned ids.
    SHOULD(ShouldlyString(::vaml::codec::cold_of("Width", ::vaml::owner_id_of("FrameworkElement")))
               .ShouldBe(kFeWidth));
    SHOULD(ShouldlyString(::vaml::codec::cold_of("Width", ::vaml::owner_id_of("Icon"))).ShouldBe(kIconWidth));
    SHOULD(ShouldlyString(::vaml::codec::cold_of("Width", ::vaml::owner_id_of("StickyNote")))
               .ShouldBe(kNoteWidth));
}

// ---------------------------------------------------------------------------
// 3. OwnerIDS is an OPEN 16-bit space (a label above Count is a legal id).
// ---------------------------------------------------------------------------
TEST_CASE("S1575 HOLDS: an owner id above Count is legal (open space, no exhaustive switch)")
{
    // A future 11h owner (in the open band) is still a well-formed OwnerIDS — the
    // enum is NOT closed at Count. This compiles + reads back; no table gates it.
    const OwnerIDS future = static_cast<OwnerIDS>(vaml::DYNAMIC_BASE + 3);
    SHOULD(ShouldlyString(static_cast<std::uint16_t>(future))
               .ShouldBe(static_cast<std::uint16_t>(vaml::DYNAMIC_BASE + 3)));
    // The product block is dense [0, Count): the first + last product owners.
    SHOULD(ShouldlyString(static_cast<std::uint16_t>(OwnerIDS::Adorner)).ShouldBe(std::uint16_t{0}));
    // S1582: do not pin density to a specific owner NAME (an opaque-key append,
    // not a renumber). S1586: the product block now CLOSES at the top of the
    // owner-only element-type block (FlowDocument is the last appended owner id),
    // so `Count` IS the band base and the last product owner sits at Count - 1.
    SHOULD(ShouldlyString(static_cast<std::uint16_t>(OwnerIDS::Count))
               .ShouldBe(static_cast<std::uint16_t>(vaml::VAML_LIMIT)));
    SHOULD(ShouldlyString(static_cast<std::uint16_t>(OwnerIDS::FlowDocument))
               .ShouldBe(static_cast<std::uint16_t>(vaml::VAML_LIMIT - 1)));
}

// ---------------------------------------------------------------------------
// 4. Sentinel / id reservation (runtime mirror).
// ---------------------------------------------------------------------------
TEST_CASE("S1575 HOLDS: the sentinel owner / invalid id reservation holds")
{
    SHOULD(ShouldlyString(PropertyId::kInvalid).ShouldBe(std::uint32_t{0xFFFFFFFFu}));
    SHOULD(ShouldlyString(PropertyId{}.valid()).ShouldBe(false));
    SHOULD(ShouldlyString(PropertyId::make(ObjectID{0}, OwnerID{0}).valid()).ShouldBe(true));
    // The sentinel owner is unreachable as a live pair: any raw with owner
    // 0xFFFF is kInvalid (only slot 0xFFFF can reach it, by construction).
    SHOULD(ShouldlyString(PropertyId::make(ObjectID{0}, OwnerID{vaml::SENTINEL_OWNER}).raw())
               .ShouldNotBe(PropertyId::kInvalid));
}

// ---------------------------------------------------------------------------
// Coexistence: the three real Width ids are three independent store keys.
// ---------------------------------------------------------------------------
TEST_CASE("S1575 HOLDS: the three Width ids coexist as distinct per-object store entries")
{
    // A plain DependencyObject registers the THREE same-name/different-owner
    // "Width" DPs (the S802 per-object idiom, now on the REAL product owners) and
    // holds them as three distinct store entries keyed by the three distinct ids
    // (the numeric analogue of WPF's (name, ownerType) per-object identity).
    // register_property resolves each id through the cold seam, so the store key
    // is exactly the emitted constant.
    DependencyObject obj;
    const auto widthMd = []
    {
        return PropertyMetadata::WithDefault(Value::Double(0.0), PropertyFlags::None);
    };
    (void)obj.register_property(
        ::vaml_test::make_key("Width", ValueType::Double, "FrameworkElement", PropertyFlags::None), widthMd());
    (void)obj.register_property(
        ::vaml_test::make_key("Width", ValueType::Double, "Icon", PropertyFlags::None), widthMd());
    (void)obj.register_property(
        ::vaml_test::make_key("Width", ValueType::Double, "StickyNote", PropertyFlags::None), widthMd());

    // Set each; read each back independently.
    SHOULD(ShouldlyString(obj.Set(kFeWidth, Value::Double(120.0))).ShouldBe(vaml::SetResult::APPLIED));
    SHOULD(ShouldlyString(obj.Set(kIconWidth, Value::Double(50.0))).ShouldBe(vaml::SetResult::APPLIED));
    SHOULD(ShouldlyString(obj.Set(kNoteWidth, Value::Double(90.0))).ShouldBe(vaml::SetResult::APPLIED));

    SHOULD(ShouldlyString(obj.Get(kFeWidth).get<double>()).ShouldBe(120.0));
    SHOULD(ShouldlyString(obj.Get(kIconWidth).get<double>()).ShouldBe(50.0));
    SHOULD(ShouldlyString(obj.Get(kNoteWidth).get<double>()).ShouldBe(90.0));
    // Writing one never aliases another.
    (void)obj.Set(kIconWidth, Value::Double(51.0));
    SHOULD(ShouldlyString(obj.Get(kFeWidth).get<double>()).ShouldBe(120.0));
    SHOULD(ShouldlyString(obj.Get(kNoteWidth).get<double>()).ShouldBe(90.0));
    SHOULD(ShouldlyString(obj.Get(kIconWidth).get<double>()).ShouldBe(51.0));
}
