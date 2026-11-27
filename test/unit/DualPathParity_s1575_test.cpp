// S1575 (dep:S1574) — D3 REFACTOR GATE(11df): THE HOLDS-PIN (S2<->S7 parity half).
//
// This TU is the "asserted identically on S2 text + S7 compiled" half of the
// S1575 HOLDS-pin. It drives ONE doc that carries THREE same-name ("Width") /
// different-owner DPs — FrameworkElement::Width, Icon::Width, StickyNote::Width —
// through BOTH real readers and pins:
//
//   * STRUCTURAL PARITY — the S288 DualPathParity comparator
//     (vaml::tools::compare_dual_path) reports ALL axes green: the two readers
//     build behaviorally identical trees for the three-Width doc (root type,
//     retained count/order/types, parent chain, x:Name registry, deferred axes).
//   * COMPOSITE-IDENTITY RESOLUTION PARITY — on BOTH trees each OWNER-QUALIFIED
//     `Width` key resolves to its OWNER-SPECIFIC id
//     (FrameworkElement.Width -> FrameworkElement::Width, Icon.Width ->
//     Icon::Width, StickyNote.Width -> StickyNote::Width), each holding its
//     authored value under its OWN distinct numeric id, and never
//     cross-resolving. Both readers share the SINGLE (name, ownerType) numeric
//     identity authority, so the resolution is identical by construction — this
//     test proves it end-to-end.
//
// The reader-independent core identity/invariant pin lives in
// test/unit/PropertyIdHolds_s1575_test.cpp (vaml-core-tests).
//
// doctest's main comes from smoke_test.cpp.
#include "generated/TestPropertyIds.h"

#include "doctest/doctest.h"

#include "vaml_test_stringmakers.h"
#include <vaml/assert/Shouldly.h>

#include "vaml/core/DependencyObject.h"
#include "vaml/core/Element.h"      // register_builtin_elements + Button/Icon/StickyNote
#include "vaml/core/PropertyId.h"   // PropertyId + generated PropertyConstants
#include "vaml/core/Value.h"
#include "vaml/core/ValueConverter.h" // register_builtin_converters (the S7 path)
#include "vaml/core/VamlReader.h"     // S2 text path
#include "vaml/tools/VBamlReader.h"   // S7 compiled path
#include "vaml/tools/Vamlc.h"         // compile_to_bytes
#include "vaml/tools/parity/DualPathParity.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using vaml::DependencyObject;
using vaml::PropertyId;
using vaml::tools::ParityAxis;
using vaml::tools::ParityReport;

namespace {

// The three same-name/different-owner Width pairs under pin.
constexpr PropertyId kFeWidth = ::vaml::ids::FrameworkElement::Width; // owner 23
constexpr PropertyId kIconWidth = ::vaml::ids::Icon::Width;           // owner 32
constexpr PropertyId kNoteWidth = ::vaml::ids::StickyNote::Width;     // owner 65

// ONE doc, three same-name/different-owner Widths on three natural elements,
// authored with the OWNER-QUALIFIED composite form (the pair-keyed authority):
//   Button     -> FrameworkElement.Width = 120  (owner 23)
//   Icon       -> Icon.Width             = 50   (owner 32)
//   StickyNote -> StickyNote.Width       = 90   (owner 65)
// The owner-qualified key resolves EXACTLY the (name, owner) pair, so the SAME
// token "Width" lands on THREE distinct numeric ids — the composite identity live
// on BOTH readers, independent of each element's bare base-walk wiring.
const char* kHoldsDoc =
    R"(<StackPanel xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml" x:Name="root"><Button x:Name="feWidth" FrameworkElement.Width="120"/><Icon x:Name="iconWidth" Icon.Width="50"/><StickyNote x:Name="noteWidth" StickyNote.Width="90"/></StackPanel>)";

} // namespace

// ---------------------------------------------------------------------------
// STRUCTURAL PARITY — the S288 DualPathParity comparator, all axes green.
// ---------------------------------------------------------------------------
TEST_CASE("S1575 HOLDS: dual-path structural parity holds on the three-Width doc")
{
    vaml::register_builtin_elements();
    vaml::register_builtin_converters();

    const ParityReport report = vaml::tools::compare_dual_path(kHoldsDoc, {});
    SHOULD(ShouldlyIntegral(static_cast<int>(report.all_ok()))
               .ShouldBe(1, report.summary().c_str()));
    // Name the failing axis on regression.
    for (const ParityAxis& axis : report.axes)
    {
        SHOULD(ShouldlyIntegral(static_cast<int>(axis.ok))
                   .ShouldBe(1, ("axis '" + axis.name + "': " + axis.diff).c_str()));
    }
}

// ---------------------------------------------------------------------------
// COMPOSITE-IDENTITY RESOLUTION PARITY — identical on S2 text + S7 compiled.
// ---------------------------------------------------------------------------
TEST_CASE("S1575 HOLDS: the three Widths resolve to their OWN owner's distinct id on BOTH readers")
{
    vaml::register_builtin_elements();
    vaml::register_builtin_converters();

    // --- S2 text path. ---------------------------------------------------
    vaml::VamlReader s2;
    std::unique_ptr<DependencyObject> s2root = s2.Load(std::string(kHoldsDoc));

    // --- S7 compiled path (vamlcc -> .vbaml bytes -> VBamlReader). -------
    const std::vector<std::uint8_t> bytes =
        vaml::tools::compile_to_bytes(std::string(kHoldsDoc));
    vaml::tools::VBamlReader s7;
    std::unique_ptr<DependencyObject> s7root = s7.Load(bytes);

    // Both trees built.
    SHOULD(ShouldlyIntegral(s2root != nullptr ? 1 : 0).ShouldBe(1));
    SHOULD(ShouldlyIntegral(s7root != nullptr ? 1 : 0).ShouldBe(1));

    DependencyObject* s2Fe = s2.named("feWidth");
    DependencyObject* s2Ic = s2.named("iconWidth");
    DependencyObject* s2Sn = s2.named("noteWidth");
    DependencyObject* s7Fe = s7.named("feWidth");
    DependencyObject* s7Ic = s7.named("iconWidth");
    DependencyObject* s7Sn = s7.named("noteWidth");

    SHOULD(ShouldlyIntegral(s2Fe != nullptr && s2Ic != nullptr && s2Sn != nullptr ? 1 : 0)
               .ShouldBe(1));
    SHOULD(ShouldlyIntegral(s7Fe != nullptr && s7Ic != nullptr && s7Sn != nullptr ? 1 : 0)
               .ShouldBe(1));

    // Each element carries its OWN owner's Width = the authored value, on BOTH
    // readers (the composite identity survives both paths identically).
    SHOULD(ShouldlyString(s2Fe->Get(kFeWidth).get<double>()).ShouldBe(120.0));
    SHOULD(ShouldlyString(s2Ic->Get(kIconWidth).get<double>()).ShouldBe(50.0));
    SHOULD(ShouldlyString(s2Sn->Get(kNoteWidth).get<double>()).ShouldBe(90.0));

    SHOULD(ShouldlyString(s7Fe->Get(kFeWidth).get<double>()).ShouldBe(120.0));
    SHOULD(ShouldlyString(s7Ic->Get(kIconWidth).get<double>()).ShouldBe(50.0));
    SHOULD(ShouldlyString(s7Sn->Get(kNoteWidth).get<double>()).ShouldBe(90.0));

    // No cross-resolve: the OTHER owners' Width on each element is NOT the
    // authored value (the three ids are independent keys). Checked on both trees.
    SHOULD(ShouldlyString(s2Fe->Get(kIconWidth).get<double>()).ShouldNotBe(120.0));
    SHOULD(ShouldlyString(s2Ic->Get(kFeWidth).get<double>()).ShouldNotBe(50.0));
    SHOULD(ShouldlyString(s7Fe->Get(kIconWidth).get<double>()).ShouldNotBe(120.0));
    SHOULD(ShouldlyString(s7Ic->Get(kFeWidth).get<double>()).ShouldNotBe(50.0));
}
