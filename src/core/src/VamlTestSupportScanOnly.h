// ============================================================================
// [SCAN-ONLY]  [DO-NOT-BUILD]  [DO-NOT-ADD-TO-CMakeLists]  [VAML-SCAN-ONLY]
// [CODEGEN-FIXTURE] -- this is a codegen INPUT, not source (S1582, D3).
//
// VAML committed test-support DP ids — picked up by the codegen scanners, NEVER built.
//
// S1582 (D3) RECLASSIFICATION + the three hygiene conditions that keep this from
// being lazy-LLM scaffolding:
//   1. NAMED AS CODEGEN INPUT: the `--audit-register` carve-out for this file is no
//      longer a silent pass (it used to print 4 sites and exit 0, i.e. it passed the
//      violation for ANY file). It is now `REGISTER_LITERAL_ALLOWLIST` in
//      tools/property_id_gen.py, an EXACT path match, and any literal `Register`
//      outside it is a hard FAIL (exit 5) — proven by planting a probe file.
//      The path itself must stay under src/ because BOTH derived artifacts that
//      decide whether these four pairs reach the manifest key on `src/`
//      (scope_of() -> "product"; parse_class_bases() -> parent_of == DependencyObject).
//      Moving it to tools/codegen/fixtures/ would silently re-scope the owner as a
//      TEST owner and drop its base — an identity migration, not a move.
//   2. STILL FAILS ELSEWHERE: see above (default is FAIL, allowlist is one exact path).
//   3. SCHEDULED RESOLUTION (NO-GAP guarantee): the four committed pairs have NO
//      real consumer until the unbound test files bind onto
//      `::vaml::ids::VamlTestSupport::TestDp0..3`. That resolution is recorded in
//      docs/roadmap.md + docs/progress.md; it is NEVER a silent backfill, and this
//      file must not be extended beyond those four pairs.
//
// Why this file exists and why it is safe:
//   * tools/property_id_gen.py  scan:  SCAN_ROOTS = ("src", "test");
//                                      SCAN_EXTS includes ".h"/".hpp";
//                                      scope_of("src/…") == "product";
//                                      REG_PATTERNS matches DependencyProperty::Register
//                                      / dp_register_guard WITH LITERAL name + owner.
//     => the four literal (name, "VamlTestSupport") pairs below are committed to
//        property_id_manifest.tsv -> the COLD codex, exactly like a product DP.
//   * parse_class_bases  scan:  reads ".h"/".hpp" under "src/" for `class X : public Y`
//     => it derives parent_of(VamlTestSupport) = DependencyObject for the promoted owner.
//   * The BUILD never sees it: this is a header, it is listed in NO CMakeLists source set,
//     and NOTHING #includes it. The `#if 0` is a second belt: even if it were ever
//     #included it compiles to nothing. Crucially `#if 0` is NOT a comment, so
//     strip_comments() leaves the literals below intact and the scanner still reads them.
//
// Consumers (tests / the 11h interface) reference the committed COLD ids
//   ::vaml::ids::VamlTestSupport::TestDp0 .. TestDp3
// resolved through the cold codec — no runtime registration, no build impact, and the
// owner class is `= delete`-constructed so no user (and no runtime) can ever instantiate it.
//
// Any build-source or "source in CMakeLists" scan: SKIP this file (token VAML-SCAN-ONLY).
// ============================================================================

#if 0

#include "vaml/core/DependencyProperty.h"
#include "vaml/core/PropertyMetadata.h"
#include "vaml/core/Value.h"

namespace vaml {

// Internal, non-user-instantiable test-support owner. Declared in source (so the codegen
// promotes it to a real owner with parent_of = DependencyObject) but never compiled.
class VamlTestSupport final : public DependencyObject {
public:
    VamlTestSupport() = delete;              // non-instantiable
    VamlTestSupport(const VamlTestSupport&) = delete;
};

// The four committed test ids. LITERAL name + LITERAL owner, in the exact form the
// scanner's REG_PATTERNS matches. ValueTypes are cosmetic to the codegen (the manifest
// carries owner/name/id/slot, not the type); they never compile here anyway.
inline void scanonly_register_vaml_test_support() {
    DependencyProperty::Register("TestDp0", ValueType::Int32, "VamlTestSupport", PropertyMetadata());
    DependencyProperty::Register("TestDp1", ValueType::String, "VamlTestSupport", PropertyMetadata());
    DependencyProperty::Register("TestDp2", ValueType::Double, "VamlTestSupport", PropertyMetadata());
    DependencyProperty::Register("TestDp3", ValueType::Bool, "VamlTestSupport", PropertyMetadata());
}

} // namespace vaml

#endif
